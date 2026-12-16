/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef PS_INTERNAL_H
#define PS_INTERNAL_H
#include "physical_storage.h"
#include "ps_audio.h"
#include "drive_fw_io.h"
#include <math.h>

#define PS_TAU 6.2831853071795864769
/* A slowly moving support produces much less airborne sound than its
 * displacement suggests. Approximate this transition by s/(s+w).
 * 125 Hz is an effective listening cutoff, not a measured cabinet pole.
 * The trapezoidal one-pole has unity high-frequency gain at every rate.
 * Apply once per radiating path, never to the mechanical force bus. */
static inline double ps_radiation_k(double rate)
{
    const double h=tan(.5*PS_TAU*125./rate);
    return h/(1+h);
}
static inline double ps_radiate(double *lp,double k,double input)
{
    const double delta=input-*lp;
    const double step=k*delta;
    *lp+=2*step;
    if (fabs(*lp)<1e-22) *lp=0;
    return delta-step;
}

/* Reference vector magnitude for two energized head windings.
 * The spindle's winding parameters describe a different motor. */
static inline double ps_head_rated(uint32_t kind)
{
    return 1.4142135623730951*(kind==PS_FLOPPY_35 ? 5./10 : 11./55);
}
typedef struct ps_yoke {
    double x, v, c, s, z, compliance;
} ps_yoke;
typedef struct ps_pickup {
    ps_yoke yoke[3];
    double flex_f, flex_t, det_f, det_t, detector_gain, detector_pole;
    ps_optical_state state;
    double multiple, vz, vx, ramp, previous_goal, clock;
    double old_sled_speed, reacquire, signal_loss;
    double turns, peak;
    unsigned qualified;
    int sweep, carriage, jumping, active;
} ps_pickup;
void ps_pickup_init(ps_drive *d);
void ps_optical_tick(ps_drive *d);
double ps_optical_rpm(const ps_drive *d, double r);
struct mfm_profile;
/* One input tick per electromechanical update. Only the acoustic observer
 * needs fractional delays for output rates different from the solver. */
enum { PS_DRIVE_HZ=48000, PS_SRC_PHASES=128, PS_SRC_TAPS=32 };
typedef struct ps_converter {
    float coeff[PS_SRC_PHASES][PS_SRC_TAPS];
    float sound[PS_SRC_TAPS], load[PS_SRC_TAPS];
    unsigned next;
} ps_converter;
typedef struct ps_mfm {
    const struct mfm_profile *spec;
    struct mfm_fw *seagate;
    struct mini_fw *mini;
    struct drive_fw_io io;
    uint64_t last_turn, start_turn;
    uint32_t host_steps, rom_steps, phase, stage, remaining, total, target;
    int direction, ready, powered, fallback;
    double delay, since_phase, age, index_time, deadline, stride, winding_track;
} ps_mfm;
struct ps_drive {
    uint32_t output_rate;
    uint64_t phase_num; /* fraction of one solver tick, denominator output_rate * 1e9 */
    ps_converter *converter;
    ps_floppy_state head;
    double head_alpha;
    unsigned head_phase;
    ps_pickup pickup;
    ps_config c;
    ps_command cmd;
    ps_state s;
    ps_audio audio;
    ps_read_request request;
    double read_radius, detour;
    uint64_t deadline;
    double dt, omega, integral, step_clock, settle;
    double step_pos, winding_alpha, nominal_drag, drag_speed;
    double ripple, rotor_offset;
    double short_seek;
    double servo_rate, settle_hold, acceleration_limit;
    uint64_t index_base, previous_turn;
    int index_recal, homed, second_half, commutation_sector;
    double incoming_current, outgoing_current, sensed_speed;
    int single_hall, self_bias, parked_winding;
    double brake_ohms, brake_limit;
    double driver_bias;
    double cage_ratio, spin_ratio, previous_phase;
    double pressure[3], traction[3];
    double step_age, brake, brake_torque;
    unsigned substeps, step_limit;
    double step_interval, stop_pull;
    unsigned overrun, rest_frames;
    int32_t pulse_train;
    ps_mfm mfm;
};
static inline double ps_clip(double x, double lo, double hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}
/* Effective rotary arm arc, projected onto the radial stroke.
 * The arm's projected length is about 1.35 times the usable band.
 * sin(theta) is signed about midstroke. Geometry is an estimate. */
static inline double ps_arm_sine(const ps_config *c,double radius)
{
    return .74*((c->outer_mm-radius)/(c->outer_mm-c->inner_mm)-.5);
}
void ps_rolling_tick(ps_drive *d);
void ps_read_tick(ps_drive *d, double previous_phase);
void ps_read_cancel(ps_drive *d);
void ps_step_tick(ps_drive *d, double dest);
double ps_floppy_effort(ps_drive *d, double w, double follower);
void ps_st506_tick(ps_drive *d, double dest);
void ps_mfm_tick(ps_drive *d, double dest);
void ps_mfm_init(ps_drive *d);
void ps_mfm_close(ps_drive *d);
int ps_mfm_copy(ps_drive *dst,const ps_drive *src);
int ps_audio_copy_paths(ps_audio *dst, const ps_audio *src);
void ps_motor_tick(ps_drive *d);
void ps_servo_tick(ps_drive *d);
#endif
