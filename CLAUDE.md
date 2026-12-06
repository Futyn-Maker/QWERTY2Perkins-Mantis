# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

QWERTY2Perkins is an LD_PRELOAD library for the terminal app of the APH Mantis Q40. In braille
display mode (the Mantis as a USB or Bluetooth braille display for a computer, phone or tablet),
Fn+F3 then F12 switches the Mantis keyboard between the standard keyboard and a braille keyboard
whose home row sends braille dots, like the braille keys of a Brailliant. It ships as a breadpkg
package for the Openbread feeds. There are no menus or settings: the key sequence and two firmware
messages are the whole interface.

## Commands

Build on Linux (Debian or Ubuntu, or WSL) with GNU Make, `gcc-arm-linux-gnueabihf` and a host C
compiler.

- `make` cross-compiles `build/qwerty2perkins.so` and runs the ABI guards (see below).
  `.DELETE_ON_ERROR` deletes a library that fails them.
- `make test` builds and runs the host tests, `build/test-keys` (key routing) and
  `build/test-sha256`. Each suite is one binary without a case filter; run one with
  `make build/test-keys && build/test-keys`. They include `<linux/input-event-codes.h>`, so they
  need a Linux host.
- `make package` runs `BREADPKG_TARGETS=package/targets.json breadpkg build package` and writes
  `package/dist/*.ipk`. Needs [breadpkg](https://github.com/LibreBraille/breadpkg).
- `make clean` removes `build/` and `package/dist/`.
- Overridable: `CROSS`, `CC`, `READELF`, `HOSTCC`, `BREADPKG`, `BUILD`.

There is no linter: warnings are errors (`-Wall -Wextra -Werror`) and the guards check the built
library. Openbread builds packages in a Debian trixie container (gcc 14, its
`deploy/build.Dockerfile`); bookworm's gcc 12 produces a different but equally valid library.

## Runtime architecture

### Boot path

Nothing on disk changes.

1. `/etc/init.d/S61qwerty2perkins`, only a dispatcher, runs `/opt/lib/qwerty2perkins/boot-hook start`.
2. The hook leaves the stock terminal alone, logging with `logger -t qwerty2perkins`, unless Bread's
   boot hooks are allowed (`bread_boot_allowed` from `/usr/lib/bread-boot/allowed.sh`), the
   library exists, `/usr/sbin/readEeprom -m` prints `_APHQT40`, `/usr/bin/terminal` has the pinned
   SHA-256, and `LD_BIND_NOW=1 LD_PRELOAD=<library> /bin/bash -c ':'` loads with empty stderr.
3. It copies the terminal to `/run/qwerty2perkins/terminal` (tmpfs), writes a `/bin/sh` wrapper
   that appends the library to `LD_PRELOAD` and execs the copy, and bind-mounts the wrapper over
   `/usr/bin/terminal`. The copy is needed because the mount hides the original.
4. `S62apps` starts baker, which launches the terminal with `system("DAEMONIZE_APPS=1 terminal ")`
   through `PATH`, so it runs with the library. `boot-hook stop` (the package's prerm) unmounts the
   wrapper.

### The library (`src/qwerty2perkins.c`)

It exports exactly `Container::onKey(Keys::Event const&)` (libBaseApp, called for every key that
reaches a screen) and `poll`. The constructor:

- removes the library from `LD_PRELOAD`, so programs the terminal starts don't load it;
- resolves the real `onKey` with `dlsym(RTLD_NEXT)`;
- turns itself on only if `/proc/self/exe` has the pinned size and SHA-256 and the C++ functions it
  calls resolve (`KeyCombinationEvent` constructor and destructor, `KeyMapManager::getCommand`,
  `operator delete`); otherwise every call passes through;
- opens the keypad's evdev device by name (`stm32hw-keypad`) for `EVIOCGKEY`;
- reads the mode from `/opt/var/lib/qwerty2perkins/perkins` (present means braille mode).

Warnings go to syslog with the prefix `qwerty2perkins:`.

`on_key` handles two kinds of event and passes everything else on:

- Raw events (type 0) to a braille display mode screen, recognized by vtable slot 32 being
  `CommContainer::handleRawKey` (shared by the USB and Bluetooth screens and their base class), go
  through `keyboard_route`. Only source 1, the Mantis keyboard (the firmware's "Main"), is routed;
  source 2, an external keyboard, passes.
- Combination events (type 2) to the Fn+F3 screen (`LocalCommandContainer`, recognized by its
  vtable) over a braille display mode screen: if the app's key map, context `baker`, maps the
  combination to `SwitchPerkinsEmulation` (F12 in the stock map, so a remap follows), it flips the
  mode, saves it, shows `Mess_BrailleKBD` or `Mess_QwertyKBD` through `BaseApp::showMessage` with a
  label from the terminal's own `make_shared<Label>`, and leaves Fn+F3 the way the firmware does
  after a command. The messages are gettext IDs (catalog `br`), so they appear in the device's
  language. The display refreshes once about 5 s later; stock Fn+F3 commands do the same.

This mode is separate from the firmware's own braille keyboard mode for its apps (F12 there).

### Key routing (`src/keys.c`, host-tested)

It follows the firmware's own braille keyboard layout (`KeyboardInterpreter::remapKeyToBraille`):

- F D S J K L A ; become `KEY_BRL_DOT1` to `KEY_BRL_DOT8`, and Space becomes `KEY_BRL_DOT9`, the
  braille space bar.
- The other character keys (number row, top and bottom rows, G, H, punctuation) are dropped.
- Every other key passes, and so does any press while Ctrl, Alt, Meta or Fn is down. That state
  comes from the keypad's key bitmap (`EVIOCGKEY`), not from the event.
- Each key remembers how its press went out, so its held and release events take the same route
  even if the mode changed in between.
- A release after hold (state 3) of a dot goes out as a plain release (state 0), the only release
  the terminal's HID protocol acts on for braille keys.

`Keys::Event` is 20 bytes: `type` (0 raw, 1 char, 2 combination), `state` (0 up, 1 down, 2 held,
3 release after hold), `modifier`, `code` (a Linux key code), `source`. Char events pass through
untouched; in braille display mode the terminal doesn't send them to the computer.

### How keys reach the computer, and the `poll` override

The USB gadget has three HID functions:

- `/dev/hidg0`: HumanWare's protocol, usage page 0x93, used by NVDA's Brailliant driver. Key
  report ID 4, 46 bytes.
- `/dev/hidg1`: standard HID braille, page 0x41, report 0x20.
- `/dev/hidg2`: a boot keyboard, report 0x10.

`HidProtocol::onKeyEvent` queues codes below 0x1f1 for the qwerty output thread and the rest for
the braille output thread. Both wait on one condition variable with a 150 ms timeout, and resend
the last state up to four times after an event. A braille report is written in 8-byte pieces
(`report_length` is 8) with a `select` of up to 10 ms before each, about 4 ms per report.

The braille sender opens `/dev/hidg0` or `/dev/hidg1` for each report under a mutex at
protocol+0x190. `UsbHidProtocol`'s input thread holds the same mutex while it `poll()`s up to
100 ms for the computer's braille output, so each dot report waited for that poll to end. From key
release to typed character took 95–170 ms (median) that way, and takes about 14 ms with the
override. Standard keys use hidg2 under another lock and take about 7 ms from press.

In braille mode, `poll` releases that mutex during the input thread's poll and takes it again
before returning:

- `poll` itself is a Thumb trampoline that passes the caller's r11 to `input_poll` as a fourth
  argument.
- It acts only at the two call sites, identified by return address (`USB_INPUT_POLL_STANDARD`,
  `USB_INPUT_POLL_HUMANWARE`), where r11 holds the mutex's address, and only for a plain glibc
  mutex that the calling thread owns.
- Releasing it there is safe because the terminal never cancels threads and the input thread uses
  its own file descriptor.

Bluetooth sends reports over D-Bus (`DBusBluetoothHidProxy::sendDataToBtHidDevice`) and has no
such lock.

### Firmware constants

`src/terminal.h` holds every address, offset, vtable, symbol and string the library relies on, all
for one terminal build, that of Braille Reader 2.6.0 build 5120; code addresses are Thumb (odd).
The boot hook repeats the terminal's SHA-256 (`terminal_sha`). With any other terminal the boot hook
and the library stay off, so the package is installable on every Mantis firmware, and a firmware
update that changes the terminal needs a new package version: re-derive everything in `terminal.h`
and update both pins. The terminal embeds its version in source paths (`BrailleReader_2_6_0`), so
every new firmware version changes it; a new build of the same version may not.

Firmware behavior to know when debugging:

- `DisablePerkinsInTerminal` in `/mnt/profile/userprofile/globalConfig.xml` (default false) makes
  `handleRawKey` drop braille keys, so braille mode would type nothing. It has a label
  (`Mess_DisablePerkinsInTerminal`) but is not known to be shown in the Mantis Settings.
- `handleRawKey` also has the firmware's one-handed mode for braille keys (`ToggleOneHandedMode`),
  untested with QWERTY2Perkins.

## ABI constraints

The reader has glibc 2.26 on ARM hard float (Cortex-A5, VFPv3-D16, no NEON); build machines have
newer glibc. The Makefile guards enforce, and should only be extended deliberately:

- `NEEDED` is exactly `libc.so.6 libdl.so.2 libgcc_s.so.1`;
- symbol versions are at most `GLIBC_2.26` and `GCC_3.5`;
- the exports are exactly `Container::onKey` and `poll` (`-fvisibility=hidden`; exports are
  explicit).

How the build stays inside them:

- `-D_TIME_BITS=32 -D_FILE_OFFSET_BITS=32` keeps the 32-bit `time_t` and `off_t` ABI where a
  toolchain defaults to 64-bit time; those symbols need glibc 2.34.
- `-fno-stack-protector -U_FORTIFY_SOURCE` avoid `__stack_chk_*` and `__*_chk` imports.
- `dlsym` is bound to `dlsym@GLIBC_2.4` with `.symver`, since newer glibc defines it in libc at
  2.34. `compat/libdl.c` builds a stub `libdl.so.2` to link against; it is never installed.
- `-funwind-tables` lets C++ exceptions pass through the hook. It needs `libgcc_s.so.1` (GCC_3.5),
  which the reader has.
- Functions that newer glibc versioned anew (`fstat` and friends at 2.33, and others) fail the
  guard: use older interfaces or `syscall`.

## Packaging and releases

- `package/package.yaml` is the breadpkg recipe for local builds. Its `runs:` steps run in
  `package/`, hence `make -C ..` and `../build/...`. breadpkg requires a quoted `version`; keep
  `mode` quoted too, and the YAML in block style.
- `prerm` and `postrm` contain only commands: breadpkg adds the shebang and wraps them, skips prerm
  on upgrade, and appends the reboot marking, so they must not `exit` early. `postrm` deletes
  `/opt/var/lib/qwerty2perkins` on remove or purge, so a forced reinstall resets the mode.
  `reboot-required: true`: installing and removing take effect after a restart.
- Targeting: `policy: mantis` with target `mantis` (`_APHQT40` running `Braille_Reader`, any
  version). The package doesn't pin a firmware build; the runtime pins do. Targets must lie within
  the policy, so Openbread's `all` and any-model `braille-reader-2.6.0` can't be used.
  `package/targets.json` is a copy of Openbread's `targets.json` for local builds; keep it in sync.
- On the reader, `bread-target` (package `bread-feeds`) picks the feeds from a target table built
  into it from `targets.json`. A new target reaches readers only with a new `bread-feeds` version.
- Versions follow Openbread: the repository tags `vX.Y.Z`, and the package version is `X.Y.Z-N`,
  with N raised for recipe-only changes. Openbread's own recipe fetches the tag's GitHub tarball
  pinned by sha256, so a tag is never moved or deleted once used.
- `package/boot-hook`, `S61qwerty2perkins`, `prerm` and `postrm` run on the reader: keep LF line
  endings.

## Working on the Mantis

The unit tests cover only `keys.c` and `sha256.c`; anything touching the firmware needs the device
(root over SSH).

- Logs: `/tmp/terminal.log` (its `refreshDisplay` lines show the display text) and
  `/var/log/messages`.
- SSH's `PATH` lacks the sbin directories: use `/sbin/reboot` and `/usr/sbin/readEeprom`. opkg is
  `/opt/bin/opkg`; `/opt` is `/mnt/user/privatedata/entware`.
- Baker doesn't relaunch a terminal that was killed. Reboot, or start the terminal again with the
  old process's environment, then focus it with
  `dbus-send --system --print-reply --dest=com.humanware.service.baker /activity_mngr hwcommon.activityMngr.requestFocusChange int32:6`
  (the terminal is activity 6; `isRegistered int32:6` tells when it has registered). In the
  terminal, Enter, then Enter again, connects over USB.
- Never overwrite a `.so` that the terminal has mapped; the terminal crashes. Write a new file and
  `mv` it into place.
- Writing `EV_KEY` and `SYN_REPORT` events to the keypad's evdev node (`/dev/input/event1`) injects
  keys that take the same path as real presses. Fn is `KEY_FN` (464).

## Conventions

- C (gnu11). Comments say what the code does and why; no notes about plans, phases or history.
- `README.md` is for users: installing (Package Manager or opkg), using, building and testing. The
  architecture belongs here, not there. There are no other docs.
- Commits are focused, and each builds and passes `make test`. Subjects are plain sentences;
  bodies say what changed and why.
