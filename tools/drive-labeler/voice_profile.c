/* SPDX-License-Identifier: GPL-2.0-or-later
 * Human-readable persistence (.voice) and C snippet export for custom
 * DriveDynamics mechanical & acoustic voice profiles. */
#include "voice_profile.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

static FILE *open_utf8(const char *file, int write)
{
    if (!file || !file[0]) return NULL;
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, -1, NULL, 0);
    if (!n) return NULL;
    wchar_t *w = calloc((size_t)n, sizeof(wchar_t));
    if (!w) return NULL;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, file, -1, w, n);
    FILE *f = _wfopen(w, write ? L"wb" : L"rb");
    free(w);
    return f;
#else
    return fopen(file, write ? "wb" : "rb");
#endif
}

static int in_range(double v, double lo, double hi) { return isfinite(v) && v >= lo && v <= hi; }

int voice_profile_valid(const VoiceProfile *vp)
{
    if (!vp || !memchr(vp->id, 0, sizeof(vp->id)) || !vp->id[0] || strpbrk(vp->id, "\r\n\t"))
        return 0;
    const ps_config *c = &vp->config;
    const ps_voice_spec *v = &vp->voice;
    if (c->kind >= PS_KIND_COUNT || !in_range(c->nominal_rpm, 60, 18000) ||
        !in_range(c->voltage, 1, 48) || !in_range(c->inertia, 1e-7, .1) ||
        !in_range(c->wind_gain, 0, 4) || !in_range(c->motor_exposure, 0, 1) ||
        !in_range(c->mounting, 0, 1) || !in_range(c->wear, 0, 1) || !in_range(c->imbalance, 0, 1) ||
        !in_range(c->max_current, .01, 12) || !in_range(c->max_velocity, 1, 5000) ||
        !in_range(c->winding_r, .01, 150) || !in_range(c->winding_l, 1e-6, 1) ||
        !in_range(c->torque_constant, .0001, .25) || !in_range(c->supply_r, 0, 5) ||
        !in_range(c->inner_mm, 1, 120) || !in_range(c->outer_mm, c->inner_mm + .01, 200) ||
        !in_range(c->track_pitch_mm, .00001, 2) || !in_range(c->pole_pairs, 1, 32))
        return 0;
    if (c->balls && (c->balls < 3 || c->balls > 24 ||
        !in_range(c->ball_ratio, .02, sin(3.14159265358979323846 / c->balls)) ||
        !in_range(c->contact_angle, 0, 1.3)))
        return 0;
    if (v->mfm_controller >= PS_MFM_CONTROLLER_COUNT ||
        (v->self_bias != 0 && v->self_bias != 1))
        return 0;
    if (!in_range(v->finish_mm, .0005, 5) || !in_range(v->finish_gain, 0, 2) ||
        !in_range(v->motor, 0, 10) || !in_range(v->surface, 0, 10) ||
        !in_range(v->step, 0, 10) || !in_range(v->slide, 0, 10))
        return 0;
    for (int i = 0; i < 12; i++) {
        if (!in_range(v->hz[i], 20, 24000) || !in_range(v->weight[i], -10, 10) ||
            !in_range(v->decay_ms[i], .2, 500))
            return 0;
    }
    for (int i = 0; i < 6; i++) {
        if (!in_range(v->order[i], 0, 1000) || !in_range(v->level[i], -2, 2))
            return 0;
    }
    return 1;
}

int voice_profile_save(const char *path, const VoiceProfile *vp)
{
    if (!voice_profile_valid(vp)) return 0;
    FILE *f = open_utf8(path, 1);
    if (!f) return 0;
    const ps_config *c = &vp->config;
    const ps_voice_spec *v = &vp->voice;
    fprintf(f, "DRIVE_VOICE 2\n");
    fprintf(f, "id %s\n", vp->id);
    fprintf(f, "kind %u\n", c->kind);
    fprintf(f, "motor %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
            c->nominal_rpm, c->inertia, c->voltage, c->max_current,
            c->winding_r, c->winding_l, c->torque_constant, c->supply_r, c->pole_pairs);
    fprintf(f, "mechanics %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
            c->max_velocity, c->inner_mm, c->outer_mm, c->track_pitch_mm,
            c->mounting, c->wear, c->imbalance, c->motor_exposure, c->wind_gain);
    fprintf(f, "bearing %u %.17g %.17g\n", c->balls, c->ball_ratio, c->contact_angle);
    fprintf(f, "gains %.17g %.17g %.17g %.17g %.17g %.17g\n",
            v->motor, v->surface, v->step, v->slide, v->finish_mm, v->finish_gain);
    fprintf(f, "flags %d %d %d %d %d\n",
            v->soft_carriage ? 1 : 0, v->index_recal ? 1 : 0, v->single_hall ? 1 : 0,
            v->quick_tray ? 1 : 0, v->slim_start ? 1 : 0);
    fprintf(f, "mechanism %d %u\n", v->self_bias, v->mfm_controller);
    for (int i = 0; i < 12; i++)
        fprintf(f, "mode %d %.17g %.17g %.17g\n", i, v->hz[i], v->weight[i], v->decay_ms[i]);
    for (int i = 0; i < 6; i++)
        fprintf(f, "order %d %.17g %.17g\n", i, v->order[i], v->level[i]);
    int bad = ferror(f);
    return !fclose(f) && !bad;
}

int voice_profile_load(const char *path, VoiceProfile *vp)
{
    if (!vp) return 0;
    FILE *f = open_utf8(path, 0);
    if (!f) return 0;
    VoiceProfile tmp;
    memset(&tmp, 0, sizeof(tmp));
    char line[512];
    int ok = 0, got_motor = 0, got_mech = 0, got_gains = 0;
    if (!fgets(line, sizeof(line), f)) goto done;
    line[strcspn(line, "\r\n")] = 0;
    /* Version 1 custom drives used a generic controller and no self-bias. */
    const int legacy = !strcmp(line, "DRIVE_VOICE 1");
    if (!legacy && strcmp(line, "DRIVE_VOICE 2")) goto done;
    int got_mechanism = 0;
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        if (!strncmp(line, "id ", 3)) {
            if (strlen(line + 3) >= sizeof(tmp.id)) goto done;
            strcpy(tmp.id, line + 3);
        } else if (!strncmp(line, "kind ", 5)) {
            unsigned k = 0;
            if (sscanf(line + 5, "%u", &k) != 1) goto done;
            tmp.config.kind = k;
            tmp.voice.kind = k;
        } else if (!strncmp(line, "motor ", 6)) {
            ps_config *c = &tmp.config;
            if (sscanf(line + 6, "%lf %lf %lf %lf %lf %lf %lf %lf %lf",
                       &c->nominal_rpm, &c->inertia, &c->voltage, &c->max_current,
                       &c->winding_r, &c->winding_l, &c->torque_constant, &c->supply_r, &c->pole_pairs) != 9)
                goto done;
            tmp.voice.rpm = c->nominal_rpm;
            got_motor = 1;
        } else if (!strncmp(line, "mechanics ", 10)) {
            ps_config *c = &tmp.config;
            if (sscanf(line + 10, "%lf %lf %lf %lf %lf %lf %lf %lf %lf",
                       &c->max_velocity, &c->inner_mm, &c->outer_mm, &c->track_pitch_mm,
                       &c->mounting, &c->wear, &c->imbalance, &c->motor_exposure, &c->wind_gain) != 9)
                goto done;
            got_mech = 1;
        } else if (!strncmp(line, "bearing ", 8)) {
            ps_config *c = &tmp.config;
            if (sscanf(line + 8, "%u %lf %lf", &c->balls, &c->ball_ratio, &c->contact_angle) != 3)
                goto done;
        } else if (!strncmp(line, "gains ", 6)) {
            ps_voice_spec *v = &tmp.voice;
            if (sscanf(line + 6, "%lf %lf %lf %lf %lf %lf",
                       &v->motor, &v->surface, &v->step, &v->slide, &v->finish_mm, &v->finish_gain) != 6)
                goto done;
            got_gains = 1;
        } else if (!strncmp(line, "flags ", 6)) {
            ps_voice_spec *v = &tmp.voice;
            if (sscanf(line + 6, "%d %d %d %d %d",
                       &v->soft_carriage, &v->index_recal, &v->single_hall, &v->quick_tray, &v->slim_start) != 5)
                goto done;
        } else if (!strncmp(line, "mechanism ", 10)) {
            char extra;
            if (legacy || got_mechanism ||
                sscanf(line + 10, "%9d %9u %c", &tmp.voice.self_bias, &tmp.voice.mfm_controller, &extra) != 2)
                goto done;
            got_mechanism = 1;
        } else if (!strncmp(line, "mode ", 5)) {
            int idx = -1; double hz, w, d;
            if (sscanf(line + 5, "%d %lf %lf %lf", &idx, &hz, &w, &d) != 4 || idx < 0 || idx >= 12)
                goto done;
            tmp.voice.hz[idx] = hz; tmp.voice.weight[idx] = w; tmp.voice.decay_ms[idx] = d;
        } else if (!strncmp(line, "order ", 6)) {
            int idx = -1; double ord, lvl;
            if (sscanf(line + 6, "%d %lf %lf", &idx, &ord, &lvl) != 3 || idx < 0 || idx >= 6)
                goto done;
            tmp.voice.order[idx] = ord; tmp.voice.level[idx] = lvl;
        }
    }
    tmp.config.sample_rate = 48000;
    tmp.config.seed = 1;
    tmp.config.fidelity = PS_DETAILED;
    tmp.voice.kind = tmp.config.kind;
    tmp.voice.rpm = tmp.config.nominal_rpm;
    if (!ferror(f) && (legacy || got_mechanism) && got_motor && got_mech && got_gains && voice_profile_valid(&tmp)) {
        *vp = tmp;
        ok = 1;
    }
done:
    fclose(f);
    return ok;
}

int voice_profile_format_c(const VoiceProfile *vp, char *out, int cap)
{
    static const char *const kind_names[PS_KIND_COUNT] = {
        "PS_FLOPPY_35","PS_FLOPPY_525","PS_HDD","PS_ST506","PS_ZIP","PS_MO","PS_CD","PS_DVD"
    };
    if (!vp || !out || cap <= 0 || !voice_profile_valid(vp)) return 0;
    const ps_config *c = &vp->config;
    const ps_voice_spec *v = &vp->voice;
    int n = snprintf(out, (size_t)cap,
        "/* ps_profiles.c voice entry */\n"
        "{ \"%s\", %s, %.17g, %.17g, %.17g,\n"
        "  {%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g},\n"
        "  {%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g},\n"
        "  {%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g},\n"
        "  {%.17g,%.17g,%.17g,%.17g,%.17g,%.17g}, {%.17g,%.17g,%.17g,%.17g,%.17g,%.17g},\n"
        "  %.17g, %.17g, %.17g, %.17g, %d, %d,\n"
        "  .single_hall = %d, .quick_tray = %d, .slim_start = %d,\n"
        "  .self_bias = %d, .mfm_controller = %u },\n\n"
        "/* ps_profile_config() overrides */\n"
        "c->inertia=%.17g; c->voltage=%.17g; c->max_current=%.17g; c->max_velocity=%.17g;\n"
        "c->winding_r=%.17g; c->winding_l=%.17g; c->torque_constant=%.17g; c->supply_r=%.17g;\n"
        "c->inner_mm=%.17g; c->outer_mm=%.17g; c->track_pitch_mm=%.17g; c->pole_pairs=%.17g;\n"
        "c->mounting=%.17g; c->wear=%.17g; c->imbalance=%.17g; c->motor_exposure=%.17g; c->wind_gain=%.17g;\n"
        "c->balls=%u; c->ball_ratio=%.17g; c->contact_angle=%.17g;\n",
        vp->id, kind_names[c->kind], c->nominal_rpm, v->finish_mm, v->finish_gain,
        v->hz[0],v->hz[1],v->hz[2],v->hz[3],v->hz[4],v->hz[5],v->hz[6],v->hz[7],v->hz[8],v->hz[9],v->hz[10],v->hz[11],
        v->weight[0],v->weight[1],v->weight[2],v->weight[3],v->weight[4],v->weight[5],v->weight[6],v->weight[7],v->weight[8],v->weight[9],v->weight[10],v->weight[11],
        v->decay_ms[0],v->decay_ms[1],v->decay_ms[2],v->decay_ms[3],v->decay_ms[4],v->decay_ms[5],v->decay_ms[6],v->decay_ms[7],v->decay_ms[8],v->decay_ms[9],v->decay_ms[10],v->decay_ms[11],
        v->order[0],v->order[1],v->order[2],v->order[3],v->order[4],v->order[5],
        v->level[0],v->level[1],v->level[2],v->level[3],v->level[4],v->level[5],
        v->motor, v->surface, v->step, v->slide, v->soft_carriage ? 1 : 0, v->index_recal ? 1 : 0,
        !!v->single_hall, !!v->quick_tray, !!v->slim_start, v->self_bias, v->mfm_controller,
        c->inertia, c->voltage, c->max_current, c->max_velocity,
        c->winding_r, c->winding_l, c->torque_constant, c->supply_r,
        c->inner_mm, c->outer_mm, c->track_pitch_mm, c->pole_pairs,
        c->mounting, c->wear, c->imbalance, c->motor_exposure, c->wind_gain,
        c->balls, c->ball_ratio, c->contact_angle);
    return n > 0 && n < cap;
}
