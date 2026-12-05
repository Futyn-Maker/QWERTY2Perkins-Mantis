#include "keys.h"

#include <linux/input-event-codes.h>

/* The firmware's braille keys: dots 1 to 8, and the space bar of a braille keyboard. */
#define BRAILLE_SPACE KEY_BRL_DOT9
#define SILENT 1

/* The layout of the firmware's own braille keyboard mode, which F12 turns on in the
 * Mantis apps: the home row types dots 7 3 2 1 and 4 5 6 8, the space bar is the
 * braille space, and the other keys that type characters are silent. */
static const uint16_t perkins[KEYS_COUNT] = {
    [KEY_F] = KEY_BRL_DOT1,
    [KEY_D] = KEY_BRL_DOT2,
    [KEY_S] = KEY_BRL_DOT3,
    [KEY_J] = KEY_BRL_DOT4,
    [KEY_K] = KEY_BRL_DOT5,
    [KEY_L] = KEY_BRL_DOT6,
    [KEY_A] = KEY_BRL_DOT7,
    [KEY_SEMICOLON] = KEY_BRL_DOT8,
    [KEY_SPACE] = BRAILLE_SPACE,
    [KEY_GRAVE] = SILENT,
    [KEY_1 ... KEY_EQUAL] = SILENT,
    [KEY_Q ... KEY_RIGHTBRACE] = SILENT,
    [KEY_BACKSLASH] = SILENT,
    [KEY_G] = SILENT,
    [KEY_H] = SILENT,
    [KEY_APOSTROPHE] = SILENT,
    [KEY_Z ... KEY_SLASH] = SILENT,
};

/* How a key's press went out. */
enum {
    PRESS_UNKNOWN = 0,
    PRESS_PASSED = 1,
    PRESS_DROPPED = 2,
    /* Otherwise the braille key it went out as. */
};

static const uint16_t modifiers[] = {
    KEY_LEFTCTRL, KEY_RIGHTCTRL, KEY_LEFTALT, KEY_RIGHTALT, KEY_LEFTMETA, KEY_RIGHTMETA, KEY_FN,
};

int keys_is_perkins(uint32_t code)
{
    return code < KEYS_COUNT && perkins[code] != 0;
}

int keys_modifier_down(const unsigned char *bits, size_t size)
{
    for (size_t i = 0; i < sizeof modifiers / sizeof modifiers[0]; i++) {
        unsigned code = modifiers[i];
        if (code / 8 < size && (bits[code / 8] >> (code % 8)) & 1)
            return 1;
    }
    return 0;
}

static enum key_route replay(uint16_t press, uint32_t *code)
{
    if (press == PRESS_DROPPED)
        return KEY_ROUTE_DROP;
    if (press >= KEY_BRL_DOT1) {
        *code = press;
        return KEY_ROUTE_SEND;
    }
    return KEY_ROUTE_PASS;
}

enum key_route keyboard_route(struct keyboard *keyboard, int braille, int modifier,
                              uint32_t *code, uint32_t *state)
{
    if (*code >= KEYS_COUNT)
        return KEY_ROUTE_PASS;
    uint16_t *press = &keyboard->pressed[*code];
    /* A key pressed while another screen had the keyboard never went out. */
    enum key_route unseen = braille && perkins[*code] ? KEY_ROUTE_DROP : KEY_ROUTE_PASS;

    switch (*state) {
    case KEY_STATE_PRESSED:
        *press = PRESS_PASSED;
        if (braille && !modifier && perkins[*code])
            *press = perkins[*code] == SILENT ? PRESS_DROPPED : perkins[*code];
        return replay(*press, code);
    case KEY_STATE_HELD:
        return *press == PRESS_UNKNOWN ? unseen : replay(*press, code);
    case KEY_STATE_RELEASED:
    case KEY_STATE_RELEASED_AFTER_HOLD: {
        uint16_t was = *press;
        *press = PRESS_UNKNOWN;
        if (was == PRESS_UNKNOWN)
            return unseen;
        enum key_route route = replay(was, code);
        /* The terminal releases a braille key only on a plain release. */
        if (route == KEY_ROUTE_SEND)
            *state = KEY_STATE_RELEASED;
        return route;
    }
    default:
        return KEY_ROUTE_PASS;
    }
}
