/* How the keys of the Mantis keyboard reach the computer in braille keyboard mode. */
#ifndef QWERTY2PERKINS_KEYS_H
#define QWERTY2PERKINS_KEYS_H

#include <stddef.h>
#include <stdint.h>

/* Key codes are those of linux/input-event-codes.h, up to KEY_MAX. */
#define KEYS_COUNT 0x300

/* Key states of the firmware's raw key events. */
enum {
    KEY_STATE_RELEASED = 0,
    KEY_STATE_PRESSED = 1,
    KEY_STATE_HELD = 2,
    KEY_STATE_RELEASED_AFTER_HOLD = 3,
};

enum key_route {
    KEY_ROUTE_PASS, /* the event goes on as it is */
    KEY_ROUTE_DROP, /* nothing goes to the computer */
    KEY_ROUTE_SEND, /* the event goes on with the code and state it was given */
};

/* Remembers how each pressed key went out, so that its release goes out the same way. */
struct keyboard {
    uint16_t pressed[KEYS_COUNT];
};

/* Whether the key types a braille dot or is silenced in braille keyboard mode. */
int keys_is_perkins(uint32_t code);

/* Whether Ctrl, Alt, Windows or Fn is down in an EVIOCGKEY bitmap of SIZE bytes. */
int keys_modifier_down(const unsigned char *bits, size_t size);

/* Routes one raw key event. BRAILLE is whether braille keyboard mode applies to the key,
 * MODIFIER whether a modifier key is down. A key typed with a modifier goes out as usual,
 * so shortcuts such as Ctrl+S keep working. */
enum key_route keyboard_route(struct keyboard *keyboard, int braille, int modifier,
                              uint32_t *code, uint32_t *state);

#endif
