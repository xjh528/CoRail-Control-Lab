/* SPDX-License-Identifier: Apache-2.0 */
#include "corail.h"
#include <stdio.h>
#include <string.h>

static int approach(int x, int target, int max_step)
{
    const int delta = target - x;
    if (delta > max_step) return x + max_step;
    if (delta < -max_step) return x - max_step;
    return target;
}

int main(int argc, char **argv)
{
    const char *scenario = argc == 1 ? "forward" : argv[1];
    const bool reverse = !strcmp(scenario, "reverse");
    const bool fault = !strcmp(scenario, "fault");
    const bool dropout = !strcmp(scenario, "dropout");
    if (argc > 2 || (!reverse && !fault && !dropout && strcmp(scenario, "forward"))) {
        fputs("usage: replay [forward|reverse|fault|dropout]\n", stderr);
        return 2;
    }
    cr_train t;
    int pos[CR_PAIRS][2] = {{0}};
    cr_init(&t);
    if (!cr_start(&t, reverse ? -60 : 60, 0)) return 1;
    puts("tick,pair,phase,left,right,target,speed");
    for (unsigned k = 0; k < 500; ++k) {
        for (unsigned i = 0; i < CR_PAIRS && t.run == CR_RUNNING; ++i) {
            for (unsigned j = 0; j < 2; ++j) {
                const cr_leg *leg = &t.pair[i].leg[j];
                int prev = pos[i][j];
                if (dropout && i == 1 && j == CR_RIGHT && k >= 25) continue;
                int next = approach(prev, leg->target, j == CR_LEFT ? 125 : 100);
                pos[i][j] = next;
                cr_sample s = {k, next, next-prev, next == leg->target,
                               fault && k == 31 && i == 1 && j == CR_RIGHT};
                if (!cr_report(&t, i+1, (cr_side)j, s, k)) return 1;
                if (t.run != CR_RUNNING) break;
            }
        }
        cr_step(&t, k);
        for (unsigned i = 0; i < CR_PAIRS; ++i) {
            const cr_pair *p = &t.pair[i];
            printf("%u,%u,%s,%d,%d,%d,%d\n", k, i+1, cr_phase_name(p->phase),
                   pos[i][0], pos[i][1], p->leg[CR_LEFT].target, t.speed);
        }
        if (t.run != CR_RUNNING) {
            if (fault) return t.reason == CR_BAD_FEEDBACK ? 0 : 1;
            if (dropout) return t.reason == CR_NO_PROGRESS ? 0 : 1;
            return t.run == CR_COMPLETE ? 0 : 1;
        }
    }
    return 1;
}
