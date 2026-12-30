/* SPDX-License-Identifier: Apache-2.0 */
#ifndef CORAIL_H
#define CORAIL_H

#include <stdbool.h>
#include <stdint.h>

#define CR_PAIRS 6u
#define CR_TRAVEL 1000
#define CR_SPEED_MAX 1000
#define CR_TOL 5
#define CR_STILL 2
#define CR_MAX_AGE 3u
#define CR_TIMEOUT 40u

/* Model units only. No packet format, hardware clocks or device identities. */
typedef enum { CR_LEFT, CR_RIGHT } cr_side;
typedef enum { CR_OFF, CR_HOME, CR_READY, CR_MOVE, CR_HOLD, CR_TRIP } cr_mode;
typedef enum { CR_WAIT, CR_RETRACT, CR_EXTEND, CR_DONE, CR_FAULT, CR_STOP } cr_phase;
typedef enum { CR_IDLE, CR_RUNNING, CR_COMPLETE, CR_HALTED, CR_FAILED } cr_run;
typedef enum { CR_OK, CR_BAD_FEEDBACK, CR_NO_PROGRESS } cr_reason;

typedef struct {
    uint32_t tick;
    int position, velocity;
    bool at_target, fault;
} cr_sample;

/* Public for diagnostics and static allocation. Mutate using the API only. */
typedef struct {
    cr_mode mode;
    int target;
    uint32_t issued;
    cr_sample last;
    bool sampled;
} cr_leg;

typedef struct {
    cr_leg leg[2];
    cr_phase phase;
} cr_pair;

typedef struct {
    cr_pair pair[CR_PAIRS];
    cr_run run;
    cr_reason reason;
    unsigned active;
    int direction, speed;
    uint32_t entered;
} cr_train;

/* WLC layer. A new leg starts at rest. A fault requires explicit reinit. */
void cr_leg_init(cr_leg *leg);
bool cr_home(cr_leg *leg, uint32_t now);
bool cr_target(cr_leg *leg, int position, uint32_t now);
void cr_hold(cr_leg *leg);
bool cr_observe(cr_leg *leg, cr_sample sample, uint32_t now);
bool cr_settled(const cr_leg *leg, uint32_t now);

/* MCB layer. Pair numbers in this API are 1..CR_PAIRS. */
void cr_init(cr_train *train);
bool cr_start(cr_train *train, int speed, uint32_t now);
bool cr_report(cr_train *train, unsigned pair, cr_side side,
               cr_sample sample, uint32_t now);
void cr_step(cr_train *train, uint32_t now);
void cr_stop(cr_train *train);
const char *cr_phase_name(cr_phase phase);
#endif
