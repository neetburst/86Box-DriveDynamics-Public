/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MOTOR_PREVIEW_H
#define MOTOR_PREVIEW_H
#include "physical_storage.h"
#include <math.h>

/* Keep the console and live player on the same effective torque budget.
 * A recording identifies acceleration, not inertia or torque separately. */
static inline void preview_inertia(ps_config *c,double accel,double minimum)
{
    if(accel>0) {
        double budget=.75*c->torque_constant*c->max_current/(.104719755*c->nominal_rpm*accel);
        c->inertia=fmax(.5*c->inertia,fmin(c->inertia,budget));
    }
    c->inertia=fmax(c->inertia,minimum);
}
static inline double preview_tau(const ps_config *c)
{
    return fmin(.205,fmax(.035,.075*c->nominal_rpm*.104719755*c->inertia/(c->torque_constant*c->max_current)));
}
static inline double preview_demand(double ref,double ahead,double measured)
{
    return ref+1.45*(ahead-ref)+3*(ref-measured);
}
#endif
