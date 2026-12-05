/* The terminal of Braille Reader 2.6.0 build 5120 on the Mantis Q40: the build this library
 * works with, and where its pieces are. */
#ifndef QWERTY2PERKINS_TERMINAL_H
#define QWERTY2PERKINS_TERMINAL_H

#define TERMINAL_SIZE 223876
#define TERMINAL_SHA256 "d96b032b4b1fecdbd28ce067a08ba173a5d6bc1cfa4d20dd1574c0e04a132ada"

/* Container::onKey(Keys::Event const&) of libBaseApp. The terminal calls it for each key
 * that reaches one of its screens. */
#define SYMBOL_ON_KEY "_ZN9Container5onKeyERKN4Keys5EventE"
#define SYMBOL_COMBINATION "_ZN19KeyCombinationEventC1ERKN4Keys5EventE"
#define SYMBOL_COMBINATION_END "_ZN19KeyCombinationEventD1Ev"
#define SYMBOL_GET_COMMAND \
    "_ZN13KeyMapManager10getCommandENSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE19KeyCombinationEvent"
#define SYMBOL_DELETE "_ZdlPv"

/* The braille display mode screens (USB, Bluetooth and their base) share handleRawKey,
 * which sends the keys to the computer. */
#define VTABLE_HANDLE_RAW_KEY 32
#define COMM_HANDLE_RAW_KEY 0x2cb7du

/* The vtable of the screen that Fn+F3 opens over a braille display mode screen. */
#define LOCAL_COMMAND_VTABLE 0x403fcu

/* UsbHidProtocol's input thread waits up to 100 ms at a time for the computer's braille output,
 * holding the mutex that the braille key reports need too. These are the return addresses of its
 * poll() calls (Thumb): on /dev/hidg1 for standard HID braille, on /dev/hidg0 for HumanWare's
 * protocol. At both, r11 holds the address of that mutex. */
#define USB_INPUT_POLL_STANDARD 0x31981u
#define USB_INPUT_POLL_HUMANWARE 0x31abbu
#define USB_INPUT_POLL_TIMEOUT 100

/* Members of Container and BaseApp. */
#define CONTAINER_PARENT 0x40
#define CONTAINER_APP 0x44
#define APP_KEY_MAP 0x118
#define VTABLE_SHOW_MESSAGE 13

/* Functions of the terminal (Thumb). */
#define MAKE_LABEL 0x378bdu  /* std::make_shared<Label>(const char *) */
#define RELEASE_SHARED 0x1bae5u /* std::_Sp_counted_base::_M_release() */
#define LEAVE_BYPASS 0x29cc5u /* CommContainer: back from Fn+F3, saying so if asked */

/* The command of F12 in the key map of the Mantis apps, and its messages. */
#define KEY_MAP_CONTEXT "baker"
#define SWITCH_COMMAND "SwitchPerkinsEmulation"
#define MESSAGE_BRAILLE "Mess_BrailleKBD"
#define MESSAGE_QWERTY "Mess_QwertyKBD"

/* The Mantis keyboard. */
#define KEYPAD_NAME "stm32hw-keypad"

#endif
