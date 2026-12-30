/* SPDX-License-Identifier: Apache-2.0 */
#include "corail.h"

const char *cr_phase_name(cr_phase phase)
{
    switch (phase) {
        case CR_WAIT: return "wait";
        case CR_RETRACT: return "retract";
        case CR_EXTEND: return "extend";
        case CR_DONE: return "done";
        case CR_FAULT: return "fault";
        case CR_STOP: return "stop";
        default: return "unknown";
    }
}

void cr_init(cr_train *train)
{
    *train = (cr_train){0};
}

static void halt(cr_train *t, unsigned culprit, cr_reason reason)
{
    t->speed = 0;
    t->active = 0;
    t->reason = reason;
    t->run = reason == CR_OK ? CR_HALTED : CR_FAILED;
    for (unsigned i = 0; i < CR_PAIRS; ++i) {
        cr_pair *p = &t->pair[i];
        p->phase = i + 1 == culprit ? CR_FAULT : CR_STOP;
        cr_hold(&p->leg[CR_LEFT]);
        cr_hold(&p->leg[CR_RIGHT]);
    }
}

void cr_stop(cr_train *t)
{
    if (t->run != CR_FAILED) halt(t, 0, CR_OK);
}

bool cr_start(cr_train *t, int speed, uint32_t now)
{
    if (t->run == CR_FAILED || t->run == CR_RUNNING || speed == 0 ||
        speed < -CR_SPEED_MAX || speed > CR_SPEED_MAX) return false;
    t->direction = speed > 0 ? 1 : -1;
    t->active = speed > 0 ? 1u : CR_PAIRS;
    t->speed = speed;
    t->entered = now;
    t->run = CR_RUNNING;
    for (unsigned i = 0; i < CR_PAIRS; ++i) {
        cr_pair *p = &t->pair[i];
        p->phase = CR_WAIT;
        cr_home(&p->leg[CR_LEFT], now);
        cr_home(&p->leg[CR_RIGHT], now);
    }
    return true;
}

bool cr_report(cr_train *t, unsigned pair, cr_side side,
               cr_sample sample, uint32_t now)
{
    if (pair < 1 || pair > CR_PAIRS || (side != CR_LEFT && side != CR_RIGHT) ||
        t->run != CR_RUNNING) return false;
    cr_leg *leg = &t->pair[pair-1].leg[side];
    if (!cr_observe(leg, sample, now)) return false;
    if (leg->mode == CR_TRIP) halt(t, pair, CR_BAD_FEEDBACK);
    return true;
}

/* Only the active pair gates progress. Every transition needs fresh evidence. */
void cr_step(cr_train *t, uint32_t now)
{
    if (t->run != CR_RUNNING) return;
    cr_pair *p = &t->pair[t->active - 1];
    if ((uint32_t)(now - t->entered) >= CR_TIMEOUT) {
        halt(t, t->active, CR_NO_PROGRESS);
        return;
    }
    if (!cr_settled(&p->leg[CR_LEFT], now) ||
        !cr_settled(&p->leg[CR_RIGHT], now)) return;
    t->entered = now;
    if (p->phase == CR_EXTEND) {
        p->phase = CR_DONE;
        if ((t->direction > 0 && t->active == CR_PAIRS) ||
            (t->direction < 0 && t->active == 1)) {
            t->active = 0;
            t->speed = 0;
            t->run = CR_COMPLETE;
        } else if (t->direction > 0) {
            ++t->active;
        } else {
            --t->active;
        }
        return;
    }
    const int goal = p->phase == CR_WAIT ? CR_TRAVEL : 0;
    p->phase = goal == 0 ? CR_EXTEND : CR_RETRACT;
    cr_target(&p->leg[CR_LEFT], goal, now);
    cr_target(&p->leg[CR_RIGHT], goal, now);
}
