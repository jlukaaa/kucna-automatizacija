#ifndef COMMON_MOTION_H
#define COMMON_MOTION_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { MOTION_WAIT, MOTION_IDLE, MOTION_ACTIVE } motion_state_t;
typedef struct {
    uint32_t started, changed, warmup_ms, debounce_ms;
    bool active_high, candidate, stable, ready;
} motion_t;

/* Input is the electrical GPIO level. Time is a wrapping millisecond counter. */
void motion_init(motion_t *m, uint32_t now, bool active_high,
                 uint32_t warmup_ms, uint32_t debounce_ms);
motion_state_t motion_update(motion_t *m, uint32_t now, bool level);
#endif
