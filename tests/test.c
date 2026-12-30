/* SPDX-License-Identifier: Apache-2.0 */
#include "corail.h"
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); \
} } while (0)

static cr_sample at(uint32_t k, int pos)
{
    return (cr_sample){k, pos, 0, true, false};
}

static void feedback_windows(void)
{
    cr_leg leg;
    cr_leg_init(&leg);
    CHECK(!cr_target(&leg, 10, 0));
    CHECK(cr_home(&leg, 0));
    CHECK(cr_observe(&leg, at(0, 0), 0));
    CHECK(!cr_settled(&leg, 0));
    CHECK(!cr_observe(&leg, at(1, 0), 0));
    CHECK(!cr_observe(&leg, at(1, 0), 1+CR_MAX_AGE+1));
    CHECK(cr_observe(&leg, at(1, 0), 1));
    CHECK(cr_settled(&leg, 1+CR_MAX_AGE));
    CHECK(!cr_settled(&leg, 2+CR_MAX_AGE));
    CHECK(!cr_target(&leg, -1, 2));
    CHECK(!cr_target(&leg, CR_TRAVEL+1, 2));
    CHECK(cr_target(&leg, 600, 2));
    CHECK(cr_target(&leg, 600, 3));
    CHECK(leg.issued == 2);
    CHECK(cr_target(&leg, 200, 4));
    CHECK(cr_observe(&leg, at(3, 200), 4));
    CHECK(!cr_settled(&leg, 4));
    CHECK(!cr_observe(&leg, at(3, 200), 4));
    CHECK(!cr_observe(&leg, at(5, -1), 5));
    CHECK(cr_observe(&leg, at(5, 600), 5));
    CHECK(!cr_settled(&leg, 5));
    cr_sample s = at(6, 200);
    s.at_target = false;
    CHECK(cr_observe(&leg, s, 6) && !cr_settled(&leg, 6));
    s = at(7, 200+CR_TOL+1);
    CHECK(cr_observe(&leg, s, 7) && !cr_settled(&leg, 7));
    s = at(8, 200);
    s.velocity = INT_MIN;
    CHECK(cr_observe(&leg, s, 8) && !cr_settled(&leg, 8));
    s = at(9, 200-CR_TOL);
    s.velocity = -CR_STILL;
    CHECK(cr_observe(&leg, s, 9) && cr_settled(&leg, 9));
    CHECK(cr_target(&leg, 0, 10) && leg.mode == CR_MOVE);
    cr_hold(&leg);
    CHECK(!cr_target(&leg, 20, 11) && !cr_settled(&leg, 11));
    CHECK(cr_home(&leg, 12));
    s = at(13, 0);
    s.fault = true;
    CHECK(cr_observe(&leg, s, 13));
    CHECK(leg.mode == CR_TRIP && !cr_home(&leg, 14));
    CHECK(!cr_observe(&leg, at(15, 0), 15));
    cr_leg_init(&leg);
    CHECK(cr_home(&leg, UINT32_MAX-1));
    CHECK(cr_observe(&leg, at(UINT32_MAX, 0), 0));
    CHECK(cr_settled(&leg, 1));
    CHECK(cr_target(&leg, 50, 1));
    CHECK(cr_observe(&leg, at(2, 50), 2) && cr_settled(&leg, 2));
}

static void interlocks(void)
{
    cr_train t;
    cr_init(&t);
    CHECK(!cr_start(&t, 0, 0) && !cr_start(&t, INT_MIN, 0));
    CHECK(cr_start(&t, 60, 0) && !cr_start(&t, -60, 0));
    CHECK(!cr_report(&t, 0, CR_LEFT, at(1,0), 1));
    CHECK(!cr_report(&t, 7, CR_RIGHT, at(1,0), 1));
    CHECK(!cr_report(&t, 1, (cr_side)2, at(1,0), 1));
    CHECK(cr_report(&t, 1, CR_LEFT, at(1,0), 1));
    cr_step(&t, 1);
    CHECK(t.pair[0].phase == CR_WAIT);
    CHECK(cr_report(&t, 1, CR_RIGHT, at(6,0), 6));
    cr_step(&t, 6);
    CHECK(t.pair[0].phase == CR_WAIT);
    CHECK(cr_report(&t, 1, CR_LEFT, at(6,0), 6));
    cr_step(&t, 6);
    CHECK(t.pair[0].phase == CR_RETRACT);
    CHECK(t.pair[1].phase == CR_WAIT);
    cr_stop(&t);
    CHECK(t.run == CR_HALTED && !t.speed && !t.active);
    CHECK(!cr_report(&t, 1, CR_RIGHT, at(7,0), 7));
    CHECK(cr_start(&t, -60, 8));
    CHECK(t.active == CR_PAIRS && t.pair[0].leg[0].target == 0);
    cr_sample bad = at(9, 0);
    bad.fault = true;
    CHECK(cr_report(&t, 2, CR_RIGHT, bad, 9));
    CHECK(t.run == CR_FAILED && t.reason == CR_BAD_FEEDBACK);
    CHECK(t.pair[1].phase == CR_FAULT && t.pair[5].phase == CR_STOP);
    cr_stop(&t);
    CHECK(!cr_start(&t, 60, 10));
    cr_init(&t);
    const uint32_t start = UINT32_MAX-4;
    CHECK(cr_start(&t, CR_SPEED_MAX, start));
    cr_step(&t, start+CR_TIMEOUT-1);
    CHECK(t.run == CR_RUNNING);
    cr_step(&t, start+CR_TIMEOUT);
    CHECK(t.run == CR_FAILED && t.speed == 0 && t.reason == CR_NO_PROGRESS);
}

static void cycle(int speed)
{
    cr_train t;
    cr_init(&t);
    CHECK(cr_start(&t, speed, 0));
    unsigned tick = 0;
    for (unsigned i = 0; i < CR_PAIRS; ++i) {
        unsigned expected = speed > 0 ? i+1 : CR_PAIRS-i;
        CHECK(t.active == expected);
        const cr_pair *p = &t.pair[expected-1];
        for (unsigned stage = 0; stage < 3; ++stage) {
            int pos = stage == 1 ? CR_TRAVEL : 0;
            CHECK(p->leg[0].target == pos && p->leg[1].target == pos);
            ++tick;
            CHECK(cr_report(&t, expected, CR_LEFT, at(tick,pos), tick));
            cr_step(&t, tick);
            CHECK(t.active == expected);
            CHECK(cr_report(&t, expected, CR_RIGHT, at(tick,pos), tick));
            cr_step(&t, tick);
            CHECK(p->phase == (stage == 0 ? CR_RETRACT :
                               stage == 1 ? CR_EXTEND : CR_DONE));
        }
    }
    CHECK(t.run == CR_COMPLETE && !t.speed && !t.active);
}

int main(void)
{
    feedback_windows();
    interlocks();
    cycle(60);
    cycle(-60);
    printf("PASS: %u checks\n", checks);
    return 0;
}
