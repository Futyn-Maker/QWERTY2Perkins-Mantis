# QWERTY2Perkins

QWERTY2Perkins turns the keyboard of the APH Mantis Q40 into a braille keyboard while the Mantis
works as a braille display for a computer, phone or tablet. The home row types braille dots, as
the braille keyboard of a display such as the Brailliant does. The computer gets them as braille
input from the display, so it works over USB and Bluetooth, with any screen reader that accepts
braille input from the display.

The Mantis already has a braille keyboard mode for its own apps, which F12 turns on and off.
QWERTY2Perkins adds one to the terminal with its own switch. Turning one on leaves the other as
it is.

QWERTY2Perkins works on the Mantis Q40 with Braille Reader 2.6.0 build 5120. The Mantis must be
able to install packages from the Openbread feeds.

## Install

Open Package Manager on the Mantis, find qwerty2perkins and install it. Then restart the Mantis.

You can also install it from a terminal on the Mantis, then restart:

```sh
opkg install qwerty2perkins
reboot
```

To install a package file you built or downloaded, give its path to opkg instead, such as
`opkg install /tmp/qwerty2perkins_1.0.0-1_armv7-3.2.ipk`.

QWERTY2Perkins changes no files of the firmware. To remove it, remove qwerty2perkins in Package
Manager or run `opkg remove qwerty2perkins`, and restart the Mantis. The terminal is then as it
was before.

## Switch the keyboard

Open the terminal and connect to the computer over USB or Bluetooth. Press Fn+F3, then F12. The
Mantis shows "braille keyboard". To go back, press Fn+F3, then F12 again. The Mantis shows
"standard keyboard". These are the messages of F12 in the Mantis apps, in the language of the
Mantis.

The Mantis remembers your choice. The terminal starts with the keyboard you chose last, also
after a restart.

## Type braille

In braille keyboard mode, the home row is a braille keyboard:

| Key           | Braille key           |
| ------------- | --------------------- |
| F, D, S       | dots 1, 2, 3          |
| J, K, L       | dots 4, 5, 6          |
| A             | dot 7                 |
| ; (semicolon) | dot 8                 |
| Space         | the braille space bar |

Press the keys of a braille cell together, as on a Perkins keyboard. The screen reader turns the
cells into text with its braille table.

The other keys that type characters do nothing: the number row, the top and bottom rows, G, H
and the punctuation keys. Enter, Backspace, Tab, Escape, the arrows, the function keys, Shift and
Caps Lock work as usual.

While you hold Ctrl, Alt, Windows or Fn, letters work as on the standard keyboard, so shortcuts
such as Ctrl+C, Ctrl+V and Alt+D keep working.

Braille keyboard mode changes only the keyboard of the Mantis. An external keyboard connected to
the Mantis types as usual.

## Build

You need GNU Make, the ARM cross compiler of Debian or Ubuntu (the package
gcc-arm-linux-gnueabihf) and a C compiler for the tests.

```sh
make
make test
```

`make` builds `build/qwerty2perkins.so` and checks that it needs nothing newer than the Mantis
has. `make test` runs the tests on your computer.

To build the package for opkg, install [breadpkg](https://github.com/LibreBraille/breadpkg) and
run:

```sh
make package
```

The package is written to `package/dist`.

## License

QWERTY2Perkins is released under the MIT License. See [LICENSE](LICENSE).
