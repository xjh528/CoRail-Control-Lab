/* SPDX-License-Identifier: Apache-2.0 */
#include "corail.h"

/* Ticks must advance by less than half the uint32_t range between calls. */
static bool after(uint32_t a, uint32_t b)
{
    return a != b && (uint32_t)(a - b) < UINT32_C(0x80000000);
}

void cr_leg_init(cr_leg *leg)
{
    *leg = (cr_leg){0};
}

bool cr_home(cr_leg *leg, uint32_t now)
{
    if (leg->mode == CR_TRIP) return false;
    leg->mode = CR_HOME;
    leg->target = 0;
    leg->issued = now;
    return true;
}

bool cr_target(cr_leg *leg, int position, uint32_t now)
{
    if (position < 0 || position > CR_TRAVEL) return false;
    if (leg->mode != CR_MOVE && leg->mode != CR_READY) return false;
    if (position == leg->target) return true;
    leg->target = position;
    leg->issued = now;
    leg->mode = CR_MOVE;
    return true;
}

void cr_hold(cr_leg *leg)
{
    if (leg->mode == CR_TRIP) return;
    leg->mode = CR_HOLD;
    leg->target = leg->sampled ? leg->last.position : 0;
}

static bool within_window(const cr_leg *leg, uint32_t now)
{
    const cr_sample *s = &leg->last;
    return leg->sampled && after(s->tick, leg->issued)
        && (uint32_t)(now - s->tick) <= CR_MAX_AGE
        && s->at_target && !s->fault
        && s->position >= leg->target - CR_TOL
        && s->position <= leg->target + CR_TOL
        && s->velocity >= -CR_STILL && s->velocity <= CR_STILL;
}

bool cr_observe(cr_leg *leg, cr_sample sample, uint32_t now)
{
    if (leg->mode == CR_TRIP) return false;
    if ((uint32_t)(now - sample.tick) > CR_MAX_AGE ||
        (leg->sampled && !after(sample.tick, leg->last.tick))) return false;
    if (sample.fault) {
        leg->mode = CR_TRIP;
        return true;
    }
    if (sample.position < 0 || sample.position > CR_TRAVEL) return false;
    leg->last = sample;
    leg->sampled = true;
    if ((leg->mode == CR_HOME || leg->mode == CR_MOVE) &&
        within_window(leg, now)) leg->mode = CR_READY;
    return true;
}

bool cr_settled(const cr_leg *leg, uint32_t now)
{
    return leg->mode == CR_READY && within_window(leg, now);
}
