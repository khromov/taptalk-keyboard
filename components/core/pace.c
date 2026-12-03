#include "core/pace.h"

uint32_t pace_wait(const pace_t *p, uint32_t now, uint32_t gap)
{
    if (!p->sent) {
        return 0;
    }
    /* Not `(int32_t)(last + gap - now) > 0`: past 2^31 ticks (24.8 days) that
     * turns positive again and would wait for weeks. */
    const uint32_t since = now - p->last;
    return since < gap ? gap - since : 0;
}

void pace_sent(pace_t *p, uint32_t now)
{
    p->last = now;
    p->sent = true;
}
