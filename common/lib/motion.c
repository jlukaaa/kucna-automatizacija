#include "motion.h"

void motion_init(motion_t *m, uint32_t now, bool active_high,
                 uint32_t warmup_ms, uint32_t debounce_ms)
{
    *m = (motion_t){.started=now, .changed=now, .active_high=active_high,
                    .warmup_ms=warmup_ms, .debounce_ms=debounce_ms};
}

motion_state_t motion_update(motion_t *m, uint32_t now, bool level)
{
    bool active = level == m->active_high;
    if ((uint32_t)(now - m->started) < m->warmup_ms && !m->ready)
        return MOTION_WAIT;
    if (!m->ready) {
        m->ready = true;
        m->candidate = m->stable = active;
        m->changed = now;
    }
    if (active != m->candidate) {
        m->candidate = active;
        m->changed = now;
    }
    if ((uint32_t)(now - m->changed) >= m->debounce_ms)
        m->stable = m->candidate;
    return m->stable ? MOTION_ACTIVE : MOTION_IDLE;
}
