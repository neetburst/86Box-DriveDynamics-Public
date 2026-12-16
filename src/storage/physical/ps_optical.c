/* SPDX-License-Identifier: GPL-2.0-or-later
 * Moving objective above a geared sled. Coarse travel is in mm, lens
 * displacement in um, winding current in A, and the timebase in seconds.
 * See optical-servo.md for sources, approximations and test conditions. */
#include "ps_internal.h"

/* Moving coils react on a compliant magnetic yoke. Two bending axes
 * and a weaker torsional mode load both windings. Their displacements
 * feed back into the detector, while only their velocities radiate.
 * See US7379397B2. Frequencies, modal masses and damping are estimates.
 * Exact zero-order-hold update of x'' + 2*z*w*x' + w^2*x = w^2*u.
 * x is normalized to resonant current, v = x'/w. */
void ps_pickup_init(ps_drive *d)
{
    static const double modes[2][3]={{3680,5120,7370},{4250,5980,8260}};
    static const double q[3]={54,68,38};
    const int dvd=d->c.kind==PS_DVD;
    ps_pickup *p=&d->pickup;
    for (int i=0;i<3;i++) {
        ps_yoke *m=&p->yoke[i];
        const double w=PS_TAU*modes[dvd][i];
        const double wn=w*d->dt;
        const double z=(.80+.4*d->c.mounting)/(2*q[i]);
        const double r=exp(-wn*z), b=sqrt(1-z*z);
        m->c=r*cos(wn*b);
        m->s=r*sin(wn*b)/b;
        m->z=z;
        /* Reaction acceleration per amp, times modal participation,
         * converted to micrometres per resonant amp. */
        m->compliance=570e6*.023/(2*z*w*w);
    }
    p->detector_gain=sqrt(d->c.sample_rate/48000.0);
    p->detector_pole=1-exp(-PS_TAU*8500*d->dt);
}

static double yoke_tick(ps_yoke *m,double current)
{
    const double u=2*m->z*current, dx=m->x-u;
    m->x=u+m->c*dx+m->s*(m->v+m->z*dx);
    m->v=m->c*m->v-m->s*(dx+m->z*m->v);
    if (fabs(m->x)+fabs(m->v)<1e-22) m->x=m->v=0;
    return m->compliance*m->x;
}

/* Equivalent detector input noise, deterministic in emulated time.
 * This enters the two servo amplifiers, never the audio buffer. */
static double sense(uint32_t key)
{
    key^=key>>16; key*=UINT32_C(0x7feb352d);
    key^=key>>15; key*=UINT32_C(0x846ca68b);
    key^=key>>16;
    return (double)key*(1./2147483648.)-1.;
}

int ps_get_optical(const ps_drive *d, ps_optical_state *out)
{
    if (!d || d->c.kind < PS_CD || !out) return 0;
    *out = d->pickup.state;
    return 1;
}

int ps_optical_speed(ps_drive *d, double multiple)
{
    if (!d || d->c.kind < PS_CD || !(multiple >= .5 && multiple <= 64)) return 0;
    d->pickup.multiple = multiple;
    return 1;
}

double ps_optical_rpm(const ps_drive *d, double r)
{
    const ps_config *c = &d->c;
    const double n = d->pickup.multiple;
    /* High speed ratings describe the outer edge in CAV mode. */
    const double radius = n > (c->kind == PS_CD ? 16 : 6) ? c->outer_mm : r;
    const double rpm=c->nominal_rpm*n*c->inner_mm/radius;
    return rpm<10000 ? rpm : 10000;
}

/* A generic speed qualification policy, not firmware from one OEM.
 * Read the lead-in at base speed. Settle at intermediate plateaus only
 * when traversing them. Retain the completed checks across later seeks.
 * Qualification counts good turns, so an oscillating spindle or loss of
 * focus extends the plateau instead of expiring a wall-clock delay. */
static double speed_goal(ps_drive *d)
{
    ps_pickup *p=&d->pickup;
    ps_optical_state *o=&p->state;
    const double request=d->cmd.rpm;
    o->requested_rpm=request;
    if (!request) {
        p->qualified=0;
        p->turns=p->peak=0;
        o->speed_limit=10000;
        o->speed_stage=0;
        return 0;
    }
    const double base=d->c.nominal_rpm;
    const double goal=request<o->speed_limit ? request : o->speed_limit;
    if (!p->qualified) {
        o->speed_stage=1;
        return base;
    }
    if (p->qualified<2 && goal>2250 && base<2000) {
        o->speed_stage=2;
        return 2000;
    }
    if (p->qualified<3 && goal>4900 && base<4400) {
        o->speed_stage=3;
        return 4400;
    }
    o->speed_stage=4;
    return goal;
}

static void qualify_speed(ps_drive *d, int ready)
{
    ps_pickup *p=&d->pickup;
    ps_optical_state *o=&p->state;
    if (!o->speed_stage || o->speed_stage==4 || !ready) {
        p->turns=p->peak=0;
        return;
    }
    p->turns+=d->s.rpm*d->dt/60;
    if (fabs(d->s.vibration)>p->peak) p->peak=fabs(d->s.vibration);
    const double check_turns=o->speed_stage==1 ? 3 : o->speed_stage==2 ? 7 : 12;
    if (p->turns<check_turns) return;
    /* Imbalance force is proportional to squared speed. Estimate the
     * upper usable speed from the largest mount response on this plateau. */
    if (p->peak>.0001) {
        const double ceiling=d->s.rpm*sqrt(.55/p->peak);
        o->speed_limit=fmin(o->speed_limit,fmax(d->s.target_rpm,ceiling));
    }
    p->qualified=o->speed_stage;
    p->turns=p->peak=0;
}

/* Suspended moving coil. Finite voltage, back EMF and an equivalent
 * electrical pole precede the mass-spring-damper. Feedback supplies
 * spring compensation only while powered. The relative coordinate
 * also feels the reaction to acceleration of the sled. */
static void lens(double *x, double *v, double *i, double error, double speed,
                 double bandwidth, double sensitivity, double spring, double base,
                 double power, double h)
{
    const double drag = .29*spring;
    const double restoring = spring*spring*(*x) + drag*(*v);
    double demand = bandwidth*(bandwidth*error + 1.65*(speed-*v));
    const double volts = ps_clip((demand+restoring+base)/(sensitivity*1e6),-power,power);
    const double amps = (volts - .48e-6*(*v))/6.0;
    *i += (amps-*i)*h/(h+.000015);
    *v += h*(sensitivity*6e6*(*i)-restoring-base);
    *x += h*(*v);
    if (fabs(*x)>480) {
        *x = copysign(480,*x);
        *v *= -.12;
    }
}

static void carriage(ps_drive *d, double goal, double h)
{
    ps_state *s=&d->s;
    const ps_config *c=&d->c;
    ps_pickup *p=&d->pickup;
    const double diff=goal-s->radius;
    const double vmax=c->max_velocity;
    if (fabs(diff)>.062) p->carriage=1;
    if (fabs(diff)<.004 && fabs(s->velocity)<.7) p->carriage=0;
    if (!s->target_rpm) p->carriage=0;
    /* Brake at the remaining stopping distance. Near the track the
     * velocity loop hands over to a damped position loop. */
    /* The free screw length and flex cable load grow as the pickup
     * moves outwards. Approximate the series compliance of the drive. */
    const double reach=(s->radius-c->inner_mm)/(c->outer_mm-c->inner_mm);
    const double limit=135*vmax/(1+.15*reach);
    double aim=0;
    if (p->carriage) {
        const double brake=sqrt(1.43*limit*fabs(diff));
        const double speed=brake<vmax ? brake : vmax;
        aim=ps_clip(175*diff,-speed,speed);
    }
    const double demand=ps_clip(550*(aim-s->velocity)/limit,-1,1);
    s->actuator_current+=(.30*demand-s->actuator_current)*h/(h+.00036);
    p->old_sled_speed=s->velocity;
    s->velocity+=h*(limit*s->actuator_current/.30-4*s->velocity);
    s->velocity=ps_clip(s->velocity,-vmax,vmax);
    if (!p->carriage && fabs(s->velocity)<.005) s->velocity=0;
    s->radius+=s->velocity*h;
    if (s->radius<c->inner_mm || s->radius>c->outer_mm) {
        s->impact=fabs(s->velocity)/vmax;
        s->radius=ps_clip(s->radius,c->inner_mm,c->outer_mm);
        s->velocity=0;
    }
}

/* One turn of disc eccentricity and axial wobble, plus a two-lobed
 * warpage term. Both are synchronous with the integrated shaft angle.
 * The controller uses a reduced once-per-turn velocity estimate. */
void ps_optical_tick(ps_drive *d)
{
    ps_state *s=&d->s;
    const ps_config *c=&d->c;
    ps_pickup *p=&d->pickup;
    ps_optical_state *o=&p->state;
    const double h=d->dt, pitch=1000*c->track_pitch_mm;
    s->target_rpm=speed_goal(d);
    const int dvd=c->kind==PS_DVD, on=s->target_rpm>0;
    const double goal=d->cmd.radius_mm;
    s->impact=s->step_impulse=0;
    if (on && !p->active) {
        p->sweep=1;
        p->ramp=o->focus_um;
        ++o->focus_sweeps;
    }
    const double delta=fabs(goal-p->previous_goal);
    if (on && delta>.45*c->track_pitch_mm) {
        if (p->active && fabs(goal-s->radius)<=.062 && !p->jumping) ++o->jumps;
        p->jumping=1;
        d->settle=0;
        o->tracking_locked=0;
    }
    p->previous_goal=goal;
    p->active=on;
    carriage(d,goal,h);
    const double accel=1000*(s->velocity-p->old_sled_speed)/h;
    const double angle=PS_TAU*s->phase+d->rotor_offset;
    const double sn=sin(angle), cs=cos(angle), w=d->omega;
    const double eccentric=7+32*c->imbalance;
    const double warp=(16+54*c->imbalance)*s->radius/c->inner_mm;
    const double z=164+warp*(sn+.22*(cs*cs-sn*sn));
    const double vz=warp*w*(cs-.88*sn*cs);
    const double x=1000*(goal-s->radius)+eccentric*cs;
    const double vx=-1000*s->velocity-eccentric*w*sn;
    const double fe=z-o->focus_um;
    const double te=x-o->tracking_um;
    const double q=fe/(dvd ? 3.2 : 5.4);
    const double reflection=on && !(s->faults&PS_FAULT_FOCUS) ? 1/(1+q*q) : 0;
    o->reflected=reflection;
    /* Residual tracking-to-focus crosstalk (JP2541756Y2, US5768228A).
     * Actual transverse spot velocity divided by pitch is the crossing
     * rate. Remove ultrasonic crossings before sampling the leakage.
     * Raw contrast can remain during loss of the decoded tracking signal. */
    const double rate=fabs(vx-p->vx)/pitch;
    const double pass=ps_clip((.45-h*rate)/.13,0,1);
    const double crossing=reflection*pass*sin(PS_TAU*te/pitch);
    const uint32_t key=(uint32_t)s->frame^(c->seed*UINT32_C(0x9e3779b9));
    const double noise=p->detector_gain*reflection;
    const double raw_f=.105*crossing+.032*noise*sense(key);
    const double raw_t=.014*noise*sense(key^UINT32_C(0xa511e9b3));
    p->det_f+=p->detector_pole*(raw_f-p->det_f);
    p->det_t+=p->detector_pole*(raw_t-p->det_t);
    if (fabs(p->det_f)<1e-22) p->det_f=0;
    if (fabs(p->det_t)<1e-22) p->det_t=0;
    const double bias_f=p->det_f-p->flex_f;
    const double bias_t=p->det_t-p->flex_t;
    o->focus_signal=ps_clip(2*q*reflection+2*bias_f*reflection/(dvd ? 3.2 : 5.4),-1,1);
    o->tracking_signal=(s->faults&PS_FAULT_TRACKING) ? 0 :
        reflection*pass*sin(PS_TAU*(te+bias_t)/pitch);
    if (o->focus_locked && (!on || reflection<.10)) {
        o->focus_locked=0;
        p->sweep=-1;
        p->ramp=o->focus_um;
        if (on) ++o->recoveries;
    }
    if (on && !o->focus_locked) {
        p->ramp+=p->sweep*5600*h;
        if (p->ramp>350) p->sweep=-1;
        if (p->ramp< -45) { p->sweep=1; ++o->focus_sweeps; }
        /* Require both a usable sum signal and the central branch of
         * the S curve. Zero difference alone also occurs in the dark. */
        if (reflection>.84 && fabs(o->focus_signal)<.56) o->focus_locked=1;
    }
    const int signal=o->focus_locked && !(s->faults&PS_FAULT_TRACKING);
    if (!signal && o->tracking_locked && on) ++o->recoveries;
    if (!signal || p->carriage || !on) {
        o->tracking_locked=0;
    }
    const double available=s->bus_voltage*.27;
    const double power=on ? (available<1.45 ? available : 1.45) : 0;
    /* Controlled radial search when the differential signal is lost.
     * Reverse at a measured lens displacement. Recover on return of
     * contrast, even if the spindle never stopped. */
    if (!signal && o->focus_locked) {
        if (!p->signal_loss) p->signal_loss=1;
        if (fabs(p->reacquire)>15) p->signal_loss=-copysign(1,p->reacquire);
        p->reacquire+=h*3500*p->signal_loss;
    } else p->signal_loss=p->reacquire=0;
    const int catch_track=signal && !p->carriage;
    const double target=catch_track ? x : p->reacquire;
    const double target_v=catch_track ? vx : 0;
    const int n=(c->fidelity==PS_DETAILED ? 4 : c->sample_rate<40000 ? 2 : 1);
    const double dt=h/n;
    /* Reduce lens/disc closing speed on the approaching shoulder of
     * the reflection peak before handing over to the fine loop. The
     * relative-speed estimate represents the focus brake in US6633522B2.
     * Fade in radial bandwidth over several track crossings so a new
     * target cannot put a full voltage step into a stationary coil. */
    const double closing=(p->vz-vz)*fe;
    const int brake=!o->focus_locked && reflection>.16 && closing>0;
    const double fband=o->focus_locked ? (dvd ? 13200 : 10900) : brake ? 3800 : 1250;
    const double capture=catch_track ? 1/(1+fabs(te)/(2*pitch)) : 0;
    const double tband=1650+capture*((dvd ? 15800 : 12200)-1650);
    /* Pull-in depends on both spot position and relative velocity
     * (JP2576217B2). Estimate the excursion remaining in each damped
     * loop from its position and velocity error at this sample. A fast
     * pass through zero is not capture. Use the wider tracking window
     * only after acquisition, to tolerate normal detector noise. */
    const double radial_v=(vx-p->vx)/tband;
    const double axial_v=(vz-p->vz)/fband;
    const double radial_limit=pitch*(o->tracking_locked ? .24 : .10);
    const double axial_limit=(dvd ? .65 : 1.2)*(o->tracking_locked ? 1 : .5);
    o->tracking_locked=catch_track &&
        te*te+radial_v*radial_v < radial_limit*radial_limit &&
        fe*fe+axial_v*axial_v < axial_limit*axial_limit;
    if (o->tracking_locked) p->jumping=0;
    for (int j=0;j<n;++j) {
        const double t=j*dt;
        const double fgoal=o->focus_locked ? z+vz*t+bias_f : brake ? z+vz*t : p->ramp;
        lens(&o->focus_um,&p->vz,&o->focus_a,fgoal-o->focus_um,
             (o->focus_locked || brake) ? vz : 0,fband,97,PS_TAU*47,0,power,dt);
        double e=target+target_v*t-o->tracking_um+(catch_track ? bias_t : 0);
        /* Track counter supplies direction outside the local TE lobe.
         * Limit the approach velocity so the reverse drive can brake
         * before overshooting the destination. */
        if (catch_track && fabs(e)<.18*pitch)
            e=sin(PS_TAU*e/pitch)*pitch/PS_TAU;
        const double bound=1.65*sqrt(1.5*92e6*power*fabs(e))/tband;
        lens(&o->tracking_um,&p->vx,&o->tracking_a,ps_clip(e,-bound,bound),target_v,
             tband,92,PS_TAU*55,accel,power,dt);
    }
    s->focus_error=fe;
    s->radial_error=te*.001;
    /* First-order channel clock recovery and speed qualification. */
    p->clock+=(s->rpm-p->clock)*h/(.002+h);
    o->clock_error=on ? (p->clock-s->target_rpm)/s->target_rpm : 0;
    if (o->tracking_locked && fabs(o->clock_error)<.018 && fabs(s->rpm-s->target_rpm)<.02*s->target_rpm) d->settle+=h;
    else d->settle=0;
    qualify_speed(d,d->settle>.006);
    s->locked=o->speed_stage==4 && d->settle>.006;
    s->seek_busy=on && !o->tracking_locked;
    s->read_gate=s->locked && d->cmd.gate==PS_READ;
    s->write_gate=s->locked && d->cmd.gate==PS_WRITE;
    s->head_load+=(o->focus_locked-s->head_load)*h/(.003+h);
    /* Orthogonal reaction and twist, with reciprocal projection back
     * into the sensor axes. The observer never drives the mechanics. */
    const double f=o->focus_a, t=o->tracking_a;
    const double bend=yoke_tick(&p->yoke[0],f+.22*t);
    const double yaw=yoke_tick(&p->yoke[1],t-.19*f);
    const double twist=yoke_tick(&p->yoke[2],.54*f-.43*t);
    p->flex_f=bend-.19*yaw+.54*twist;
    p->flex_t=.22*bend+yaw-.43*twist;
    /* Two support reactions and rail bending change how each yoke
     * mode radiates as the pickup traverses the disc. */
    const double reach=(s->radius-c->inner_mm)/(c->outer_mm-c->inner_mm);
    const double bow=4*reach*(1-reach);
    d->audio.pickup_velocity=(1-.23*reach)*p->yoke[0].v
                           -(.83-.22*bow)*p->yoke[1].v
                           +(.46+.13*reach)*p->yoke[2].v;
    d->audio.mesh_load=fabs(s->actuator_current)/.30;
}
