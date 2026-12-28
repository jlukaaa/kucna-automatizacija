#ifndef COMMON_KEYPAD_H
#define COMMON_KEYPAD_H
#include <stdbool.h>
#include <stdint.h>

#define KEYPAD_NONE (-1)
#define KEYPAD_MULTI (-2)

typedef struct {
    void *ctx;
    /* Drive an open-drain row low (true), or release it (false). */
    void (*drive)(void *ctx, unsigned row, bool low);
    /* True when the input column is electrically low. */
    bool (*read)(void *ctx, unsigned column);
} keypad_io_t;

typedef struct {
    keypad_io_t io;
    uint32_t driven_at, changed, settle_ms, debounce_ms;
    unsigned row;
    int sample, candidate, stable;
    bool armed;
} keypad_t;

/* Returns false on invalid callbacks. Scan rows individually, with no delays. */
bool keypad_init(keypad_t *k, keypad_io_t io, uint32_t now,
                 uint32_t settle_ms, uint32_t debounce_ms);
/* Return key index 0..15 once per press; -2 on stable multi-key, -1 otherwise. */
int keypad_poll(keypad_t *k, uint32_t now);
char keypad_character(int index);
#endif
