#include <linux/input-event-codes.h>
#include <stdio.h>
#include <string.h>

#include "keys.h"

static int failures;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);     \
            failures++;                                                         \
        }                                                                       \
    } while (0)

struct sent {
    enum key_route route;
    uint32_t code;
    uint32_t state;
};

static struct sent route(struct keyboard *keyboard, int braille, int modifier, uint32_t code, uint32_t state)
{
    struct sent sent = {.code = code, .state = state};
    sent.route = keyboard_route(keyboard, braille, modifier, &sent.code, &sent.state);
    return sent;
}

static int sends(struct sent sent, uint32_t code, uint32_t state)
{
    return sent.route == KEY_ROUTE_SEND && sent.code == code && sent.state == state;
}

static int passes(struct sent sent, uint32_t code, uint32_t state)
{
    return sent.route == KEY_ROUTE_PASS && sent.code == code && sent.state == state;
}

static void test_home_row_types_dots(void)
{
    static const struct {
        uint32_t key, dot;
    } layout[] = {
        {KEY_F, KEY_BRL_DOT1}, {KEY_D, KEY_BRL_DOT2}, {KEY_S, KEY_BRL_DOT3},
        {KEY_J, KEY_BRL_DOT4}, {KEY_K, KEY_BRL_DOT5}, {KEY_L, KEY_BRL_DOT6},
        {KEY_A, KEY_BRL_DOT7}, {KEY_SEMICOLON, KEY_BRL_DOT8}, {KEY_SPACE, KEY_BRL_DOT9},
    };
    struct keyboard keyboard = {0};
    for (size_t i = 0; i < sizeof layout / sizeof layout[0]; i++) {
        CHECK(keys_is_perkins(layout[i].key));
        CHECK(sends(route(&keyboard, 1, 0, layout[i].key, KEY_STATE_PRESSED), layout[i].dot, KEY_STATE_PRESSED));
        CHECK(sends(route(&keyboard, 1, 0, layout[i].key, KEY_STATE_HELD), layout[i].dot, KEY_STATE_HELD));
        CHECK(sends(route(&keyboard, 1, 0, layout[i].key, KEY_STATE_RELEASED), layout[i].dot, KEY_STATE_RELEASED));
    }
}

static void test_chord(void)
{
    struct keyboard keyboard = {0};
    CHECK(sends(route(&keyboard, 1, 0, KEY_F, KEY_STATE_PRESSED), KEY_BRL_DOT1, KEY_STATE_PRESSED));
    CHECK(sends(route(&keyboard, 1, 0, KEY_K, KEY_STATE_PRESSED), KEY_BRL_DOT5, KEY_STATE_PRESSED));
    CHECK(sends(route(&keyboard, 1, 0, KEY_F, KEY_STATE_RELEASED), KEY_BRL_DOT1, KEY_STATE_RELEASED));
    CHECK(sends(route(&keyboard, 1, 0, KEY_K, KEY_STATE_RELEASED), KEY_BRL_DOT5, KEY_STATE_RELEASED));
}

static void test_other_typing_keys_are_silent(void)
{
    static const uint32_t silent[] = {
        KEY_GRAVE, KEY_1, KEY_0, KEY_MINUS, KEY_EQUAL, KEY_Q, KEY_P, KEY_LEFTBRACE, KEY_RIGHTBRACE,
        KEY_BACKSLASH, KEY_G, KEY_H, KEY_APOSTROPHE, KEY_Z, KEY_M, KEY_COMMA, KEY_DOT, KEY_SLASH,
    };
    struct keyboard keyboard = {0};
    for (size_t i = 0; i < sizeof silent / sizeof silent[0]; i++) {
        CHECK(keys_is_perkins(silent[i]));
        CHECK(route(&keyboard, 1, 0, silent[i], KEY_STATE_PRESSED).route == KEY_ROUTE_DROP);
        CHECK(route(&keyboard, 1, 0, silent[i], KEY_STATE_HELD).route == KEY_ROUTE_DROP);
        CHECK(route(&keyboard, 1, 0, silent[i], KEY_STATE_RELEASED_AFTER_HOLD).route == KEY_ROUTE_DROP);
    }
}

static void test_control_keys_pass(void)
{
    static const uint32_t control[] = {
        KEY_ESC, KEY_TAB, KEY_ENTER, KEY_BACKSPACE, KEY_LEFTSHIFT, KEY_RIGHTSHIFT, KEY_LEFTCTRL,
        KEY_LEFTALT, KEY_LEFTMETA, KEY_CAPSLOCK, KEY_F1, KEY_F12, KEY_UP, KEY_DOWN, KEY_LEFT,
        KEY_RIGHT, KEY_HOME, KEY_END, KEY_PAGEUP, KEY_PAGEDOWN, KEY_DELETE, KEY_INSERT, KEY_FN,
    };
    struct keyboard keyboard = {0};
    for (size_t i = 0; i < sizeof control / sizeof control[0]; i++) {
        CHECK(!keys_is_perkins(control[i]));
        CHECK(passes(route(&keyboard, 1, 0, control[i], KEY_STATE_PRESSED), control[i], KEY_STATE_PRESSED));
        CHECK(passes(route(&keyboard, 1, 0, control[i], KEY_STATE_RELEASED), control[i], KEY_STATE_RELEASED));
    }
    CHECK(passes(route(&keyboard, 1, 0, 0x2c0, KEY_STATE_PRESSED), 0x2c0, KEY_STATE_PRESSED));
    CHECK(passes(route(&keyboard, 1, 0, KEYS_COUNT, KEY_STATE_PRESSED), KEYS_COUNT, KEY_STATE_PRESSED));
}

static void test_standard_keyboard_passes_everything(void)
{
    struct keyboard keyboard = {0};
    CHECK(passes(route(&keyboard, 0, 0, KEY_F, KEY_STATE_PRESSED), KEY_F, KEY_STATE_PRESSED));
    CHECK(passes(route(&keyboard, 0, 0, KEY_F, KEY_STATE_RELEASED), KEY_F, KEY_STATE_RELEASED));
    CHECK(passes(route(&keyboard, 0, 0, KEY_Q, KEY_STATE_PRESSED), KEY_Q, KEY_STATE_PRESSED));
    CHECK(passes(route(&keyboard, 0, 0, KEY_Q, KEY_STATE_RELEASED_AFTER_HOLD), KEY_Q, KEY_STATE_RELEASED_AFTER_HOLD));
}

static void test_shortcuts_type_letters(void)
{
    struct keyboard keyboard = {0};
    CHECK(passes(route(&keyboard, 1, 1, KEY_S, KEY_STATE_PRESSED), KEY_S, KEY_STATE_PRESSED));
    CHECK(passes(route(&keyboard, 1, 0, KEY_S, KEY_STATE_RELEASED), KEY_S, KEY_STATE_RELEASED));
    CHECK(passes(route(&keyboard, 1, 1, KEY_Q, KEY_STATE_PRESSED), KEY_Q, KEY_STATE_PRESSED));
    CHECK(passes(route(&keyboard, 1, 0, KEY_Q, KEY_STATE_HELD), KEY_Q, KEY_STATE_HELD));
    CHECK(passes(route(&keyboard, 1, 0, KEY_Q, KEY_STATE_RELEASED), KEY_Q, KEY_STATE_RELEASED));
}

static void test_release_after_hold(void)
{
    struct keyboard keyboard = {0};
    route(&keyboard, 1, 0, KEY_J, KEY_STATE_PRESSED);
    CHECK(sends(route(&keyboard, 1, 0, KEY_J, KEY_STATE_RELEASED_AFTER_HOLD), KEY_BRL_DOT4, KEY_STATE_RELEASED));
    route(&keyboard, 0, 0, KEY_J, KEY_STATE_PRESSED);
    CHECK(passes(route(&keyboard, 0, 0, KEY_J, KEY_STATE_RELEASED_AFTER_HOLD), KEY_J, KEY_STATE_RELEASED_AFTER_HOLD));
}

static void test_key_goes_up_as_it_went_down(void)
{
    struct keyboard keyboard = {0};
    route(&keyboard, 1, 0, KEY_F, KEY_STATE_PRESSED);
    CHECK(sends(route(&keyboard, 0, 0, KEY_F, KEY_STATE_HELD), KEY_BRL_DOT1, KEY_STATE_HELD));
    CHECK(sends(route(&keyboard, 0, 0, KEY_F, KEY_STATE_RELEASED), KEY_BRL_DOT1, KEY_STATE_RELEASED));

    route(&keyboard, 0, 0, KEY_F, KEY_STATE_PRESSED);
    CHECK(passes(route(&keyboard, 1, 0, KEY_F, KEY_STATE_RELEASED), KEY_F, KEY_STATE_RELEASED));

    route(&keyboard, 1, 0, KEY_G, KEY_STATE_PRESSED);
    CHECK(route(&keyboard, 0, 0, KEY_G, KEY_STATE_RELEASED).route == KEY_ROUTE_DROP);
}

static void test_keys_pressed_elsewhere(void)
{
    struct keyboard keyboard = {0};
    CHECK(route(&keyboard, 1, 0, KEY_F, KEY_STATE_RELEASED).route == KEY_ROUTE_DROP);
    CHECK(route(&keyboard, 1, 0, KEY_F, KEY_STATE_HELD).route == KEY_ROUTE_DROP);
    CHECK(passes(route(&keyboard, 1, 0, KEY_F12, KEY_STATE_RELEASED), KEY_F12, KEY_STATE_RELEASED));
    CHECK(passes(route(&keyboard, 0, 0, KEY_F, KEY_STATE_RELEASED), KEY_F, KEY_STATE_RELEASED));
}

static void test_modifier_bitmap(void)
{
    static const uint32_t modifiers[] = {
        KEY_LEFTCTRL, KEY_RIGHTCTRL, KEY_LEFTALT, KEY_RIGHTALT, KEY_LEFTMETA, KEY_RIGHTMETA, KEY_FN,
    };
    unsigned char bits[KEY_MAX / 8 + 1];
    memset(bits, 0, sizeof bits);
    CHECK(!keys_modifier_down(bits, sizeof bits));
    bits[KEY_LEFTSHIFT / 8] |= 1 << (KEY_LEFTSHIFT % 8);
    bits[KEY_F / 8] |= 1 << (KEY_F % 8);
    CHECK(!keys_modifier_down(bits, sizeof bits));
    for (size_t i = 0; i < sizeof modifiers / sizeof modifiers[0]; i++) {
        memset(bits, 0, sizeof bits);
        bits[modifiers[i] / 8] |= 1 << (modifiers[i] % 8);
        CHECK(keys_modifier_down(bits, sizeof bits));
    }
    memset(bits, 0, sizeof bits);
    bits[KEY_FN / 8] |= 1 << (KEY_FN % 8);
    CHECK(!keys_modifier_down(bits, KEY_FN / 8));
}

int main(void)
{
    test_home_row_types_dots();
    test_chord();
    test_other_typing_keys_are_silent();
    test_control_keys_pass();
    test_standard_keyboard_passes_everything();
    test_shortcuts_type_letters();
    test_release_after_hold();
    test_key_goes_up_as_it_went_down();
    test_keys_pressed_elsewhere();
    test_modifier_bitmap();
    if (failures) {
        fprintf(stderr, "test-keys: %d failed\n", failures);
        return 1;
    }
    puts("test-keys: ok");
    return 0;
}
