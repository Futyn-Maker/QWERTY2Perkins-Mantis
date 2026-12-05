/* Preloaded into the terminal: in braille display mode, Fn+F3 then F12 turns the home row
 * of the Mantis keyboard into a braille keyboard, and back. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <syslog.h>
#include <unistd.h>

#include "keys.h"
#include "sha256.h"
#include "terminal.h"

#define LIBRARY_NAME "qwerty2perkins.so"
#define STATE_DIRECTORY "/opt/var/lib/qwerty2perkins"
#define STATE_FILE STATE_DIRECTORY "/perkins"

/* The reader's glibc keeps dlsym in libdl at the ARM base version. */
extern void *old_dlsym(void *handle, const char *name);
__asm__(".symver old_dlsym,dlsym@GLIBC_2.4");

/* Keys::Event */
struct key_event {
    int32_t type;
    uint32_t state;
    uint32_t modifier;
    uint32_t code;
    int32_t source;
};

enum { KEY_EVENT_RAW = 0, KEY_EVENT_COMBINATION = 2 };

/* Keys::KeyboardSource of the Mantis keyboard, which the firmware calls Main. Keys of an
 * external keyboard come with 2. */
#define KEYBOARD_BUILT_IN 1

/* std::__cxx11::string */
struct cxx_string {
    char *data;
    size_t size;
    union {
        char local[16];
        size_t capacity;
    };
};

/* std::shared_ptr */
struct shared_ptr {
    void *object;
    void *control;
};

/* Room for a KeyCombinationEvent, which takes 24 bytes. */
struct combination {
    _Alignas(8) unsigned char bytes[64];
};

/* The start of glibc's pthread_mutex_t. */
struct glibc_mutex {
    int lock;
    unsigned count;
    int owner;
    int kind;
};

typedef int (*on_key_fn)(void *container, const struct key_event *event);
typedef void (*combination_fn)(struct combination *combination, const struct key_event *event);
typedef void (*combination_end_fn)(struct combination *combination);
typedef void (*get_command_fn)(struct cxx_string *command, void *key_map, struct cxx_string *context,
                               struct combination *combination);
typedef void (*delete_fn)(void *pointer);
typedef void (*make_label_fn)(struct shared_ptr *label, void *allocator, const char *text);
typedef void (*release_fn)(void *control);
/* BaseApp::showMessage(std::shared_ptr<Label>, FeedbackType, MessageRefresh, bool, bool) */
typedef void (*show_message_fn)(void *app, struct shared_ptr *label, int feedback, int refresh, int, int);
typedef void (*leave_bypass_fn)(void *container, int announce);
typedef int (*poll_fn)(struct pollfd *fds, nfds_t count, int timeout);

static on_key_fn real_on_key;
static combination_fn make_combination;
static combination_end_fn end_combination;
static get_command_fn get_command;
static delete_fn cxx_delete;

static int active;
static int braille;
static int keypad = -1;
static struct keyboard keyboard;

static void *member(void *object, size_t offset)
{
    return *(void **)((char *)object + offset);
}

static void **vtable(void *object)
{
    return *(void ***)object;
}

static int pinned_terminal(void)
{
    int fd = open("/proc/self/exe", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return 0;
    int pinned = 0;
    if (lseek(fd, 0, SEEK_END) == TERMINAL_SIZE && lseek(fd, 0, SEEK_SET) == 0) {
        struct sha256 hash;
        unsigned char buffer[4096], digest[32];
        char hex[65];
        ssize_t got;
        sha256_init(&hash);
        while ((got = read(fd, buffer, sizeof buffer)) > 0)
            sha256_update(&hash, buffer, (size_t)got);
        sha256_final(&hash, digest);
        sha256_hex(digest, hex);
        pinned = got == 0 && strcmp(hex, TERMINAL_SHA256) == 0;
    }
    close(fd);
    return pinned;
}

/* Programs that the terminal starts should not load the library. */
static void forget_preload(void)
{
    const char *preload = getenv("LD_PRELOAD");
    if (!preload)
        return;
    size_t size = strlen(preload) + 1;
    char *kept = malloc(size), *copy = malloc(size);
    if (!kept || !copy) {
        free(kept);
        free(copy);
        return;
    }
    memcpy(copy, preload, size);
    kept[0] = '\0';
    for (char *save, *entry = strtok_r(copy, ": ", &save); entry; entry = strtok_r(NULL, ": ", &save)) {
        const char *base = strrchr(entry, '/');
        if (strcmp(base ? base + 1 : entry, LIBRARY_NAME) == 0)
            continue;
        if (kept[0])
            strcat(kept, ":");
        strcat(kept, entry);
    }
    if (kept[0])
        setenv("LD_PRELOAD", kept, 1);
    else
        unsetenv("LD_PRELOAD");
    free(kept);
    free(copy);
}

static int open_keypad(void)
{
    for (int i = 0; i < 32; i++) {
        char path[32], name[64] = "";
        snprintf(path, sizeof path, "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (ioctl(fd, EVIOCGNAME(sizeof name - 1), name) >= 0 && strcmp(name, KEYPAD_NAME) == 0)
            return fd;
        close(fd);
    }
    return -1;
}

static int modifier_down(void)
{
    unsigned char bits[KEY_MAX / 8 + 1] = {0};
    if (keypad < 0 || ioctl(keypad, EVIOCGKEY(sizeof bits), bits) < 0)
        return 0;
    return keys_modifier_down(bits, sizeof bits);
}

static void save_mode(void)
{
    if (!braille) {
        if (unlink(STATE_FILE) < 0 && errno != ENOENT)
            syslog(LOG_WARNING, "qwerty2perkins: cannot forget braille keyboard mode: %m");
        return;
    }
    if (mkdir(STATE_DIRECTORY, 0755) < 0 && errno != EEXIST) {
        syslog(LOG_WARNING, "qwerty2perkins: cannot remember braille keyboard mode: %m");
        return;
    }
    int fd = open(STATE_FILE, O_WRONLY | O_CREAT | O_CLOEXEC, 0644);
    if (fd < 0)
        syslog(LOG_WARNING, "qwerty2perkins: cannot remember braille keyboard mode: %m");
    else
        close(fd);
}

static void cxx_string_free(struct cxx_string *string)
{
    if (string->data != string->local)
        cxx_delete(string->data);
}

/* Whether the key combination is the one that switches the keyboard in the Mantis apps. */
static int switches_keyboard(void *app, const struct key_event *event)
{
    struct combination combination;
    struct cxx_string context = {.size = strlen(KEY_MAP_CONTEXT)};
    struct cxx_string command;

    context.data = context.local;
    memcpy(context.local, KEY_MAP_CONTEXT, sizeof KEY_MAP_CONTEXT);
    make_combination(&combination, event);
    get_command(&command, (char *)app + APP_KEY_MAP, &context, &combination);
    end_combination(&combination);
    cxx_string_free(&context);

    int match = command.size == strlen(SWITCH_COMMAND) && memcmp(command.data, SWITCH_COMMAND, command.size) == 0;
    cxx_string_free(&command);
    return match;
}

static void show_message(void *app, const char *message)
{
    struct shared_ptr label = {0};
    unsigned char allocator[8];
    ((make_label_fn)MAKE_LABEL)(&label, allocator, message);
    ((show_message_fn)vtable(app)[VTABLE_SHOW_MESSAGE])(app, &label, 0, 0, 0, 0);
    if (label.control)
        ((release_fn)RELEASE_SHARED)(label.control);
}

static int is_braille_display_mode(void *container)
{
    return container && vtable(container)[VTABLE_HANDLE_RAW_KEY] == (void *)COMM_HANDLE_RAW_KEY;
}

/* Fn+F3 opens a screen over braille display mode that takes one command. */
static int on_command(void *container, const struct key_event *event)
{
    void *app = member(container, CONTAINER_APP);
    void *display = member(container, CONTAINER_PARENT);
    if (!app || !is_braille_display_mode(display) || !switches_keyboard(app, event))
        return real_on_key(container, event);

    __atomic_store_n(&braille, !braille, __ATOMIC_RELAXED);
    save_mode();
    show_message(app, braille ? MESSAGE_BRAILLE : MESSAGE_QWERTY);
    ((leave_bypass_fn)LEAVE_BYPASS)(display, 0);
    return 1;
}

static int on_raw_key(void *container, const struct key_event *event)
{
    if (event->source != KEYBOARD_BUILT_IN)
        return real_on_key(container, event);

    struct key_event sent = *event;
    int modifier = braille && sent.state == KEY_STATE_PRESSED && keys_is_perkins(sent.code) && modifier_down();
    switch (keyboard_route(&keyboard, braille, modifier, &sent.code, &sent.state)) {
    case KEY_ROUTE_DROP:
        return 1;
    case KEY_ROUTE_SEND:
        return real_on_key(container, &sent);
    default:
        return real_on_key(container, event);
    }
}

__attribute__((visibility("default"))) int on_key(void *container, const struct key_event *event)
    __asm__(SYMBOL_ON_KEY);

int on_key(void *container, const struct key_event *event)
{
    if (!real_on_key) {
        real_on_key = (on_key_fn)old_dlsym(RTLD_NEXT, SYMBOL_ON_KEY);
        if (!real_on_key)
            return 0;
    }
    if (active && container) {
        if (event->type == KEY_EVENT_RAW && is_braille_display_mode(container))
            return on_raw_key(container, event);
        if (event->type == KEY_EVENT_COMBINATION && vtable(container) == (void **)LOCAL_COMMAND_VTABLE)
            return on_command(container, event);
    }
    return real_on_key(container, event);
}

/* poll() in the terminal. In braille keyboard mode, the USB input thread waits for the computer
 * without holding the mutex that the braille key reports need, so the dots go out at once instead
 * of when its wait ends. It holds the mutex again before it reads what came. */
__attribute__((used, target("thumb"))) int input_poll(struct pollfd *fds, nfds_t count, int timeout,
                                                       struct glibc_mutex *mutex)
{
    static poll_fn real_poll;
    void *caller = __builtin_return_address(0);
    if (!real_poll)
        real_poll = (poll_fn)old_dlsym(RTLD_NEXT, "poll");
    if (!__atomic_load_n(&braille, __ATOMIC_RELAXED) ||
        (caller != (void *)USB_INPUT_POLL_STANDARD && caller != (void *)USB_INPUT_POLL_HUMANWARE) || count != 1 ||
        timeout != USB_INPUT_POLL_TIMEOUT || fds[0].events != (POLLIN | POLLERR | POLLHUP) || !mutex ||
        mutex->kind != 0 || mutex->count != 0 || mutex->owner != (int)syscall(SYS_gettid))
        return real_poll(fds, count, timeout);
    pthread_mutex_unlock((pthread_mutex_t *)mutex);
    int ready = real_poll(fds, count, timeout);
    pthread_mutex_lock((pthread_mutex_t *)mutex);
    return ready;
}

/* The poll() that the terminal calls: hands r11 on to input_poll(). */
__asm__(".syntax unified\n"
        ".text\n"
        ".p2align 2\n"
        ".global poll\n"
        ".type poll, %function\n"
        ".thumb\n"
        ".thumb_func\n"
        "poll:\n"
        "    mov r3, r11\n"
        "    b.w input_poll\n"
        ".size poll, .-poll\n");

__attribute__((constructor)) static void start(void)
{
    forget_preload();
    real_on_key = (on_key_fn)old_dlsym(RTLD_NEXT, SYMBOL_ON_KEY);
    if (!pinned_terminal())
        return;

    make_combination = (combination_fn)old_dlsym(RTLD_DEFAULT, SYMBOL_COMBINATION);
    end_combination = (combination_end_fn)old_dlsym(RTLD_DEFAULT, SYMBOL_COMBINATION_END);
    get_command = (get_command_fn)old_dlsym(RTLD_DEFAULT, SYMBOL_GET_COMMAND);
    cxx_delete = (delete_fn)old_dlsym(RTLD_DEFAULT, SYMBOL_DELETE);
    if (!real_on_key || !make_combination || !end_combination || !get_command || !cxx_delete) {
        syslog(LOG_WARNING, "qwerty2perkins: the terminal lacks a function it needs; staying off");
        return;
    }
    keypad = open_keypad();
    if (keypad < 0)
        syslog(LOG_WARNING, "qwerty2perkins: no %s; Ctrl, Alt, Windows and Fn shortcuts type dots", KEYPAD_NAME);
    braille = access(STATE_FILE, F_OK) == 0;
    active = 1;
}
