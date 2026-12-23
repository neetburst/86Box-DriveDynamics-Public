/* SPDX-License-Identifier: GPL-2.0-or-later
 * Exercise the same detached (profile=0) drives as Voice Designer. */
#include "voice_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

enum { RATE = 48000, POWER_OFF = 15 * RATE, END = POWER_OFF + 3 * RATE };

static void compare(const ps_state *a, const ps_state *b, const char *which)
{
    /* Compare fields rather than padding, which is not part of ps_state. */
#define SAME(field) do { if (a->field != b->field) { \
    fprintf(stderr, "%s frame %llu: %s differs\n", which, \
            (unsigned long long)a->frame, #field); exit(1); \
} } while (0)
    SAME(frame); SAME(phase); SAME(rpm); SAME(target_rpm);
    SAME(current); SAME(bus_voltage); SAME(duty); SAME(torque);
    SAME(load_torque); SAME(acceleration); SAME(radius); SAME(velocity);
    SAME(actuator_current); SAME(step_impulse); SAME(impact); SAME(head_load);
    SAME(read_gate); SAME(write_gate); SAME(contact); SAME(pole_pairs);
    SAME(faults); SAME(locked); SAME(winding_c); SAME(radial_error);
    SAME(focus_error); SAME(vibration); SAME(revolutions); SAME(steps);
    SAME(track_zero); SAME(seek_busy); SAME(equipment_check);
    SAME(commutation_torque); SAME(breakaway_torque); SAME(cage_turn);
    SAME(ball_turn); SAME(bearing_force); SAME(rolling_drag);
    SAME(read_status); SAME(read_attempts); SAME(read_failures);
#undef SAME
}

static void cycle(ps_config stock, VoiceProfile clone, VoiceProfile saved, unsigned fidelity)
{
    ps_drive *drives[3];
    ps_state state[3];
    ps_config *configs[] = { &stock, &clone.config, &saved.config };
    for (unsigned j = 0; j < 3; j++) {
        configs[j]->seed = 1;
        configs[j]->fidelity = fidelity;
        drives[j] = ps_create(configs[j]);
        CHECK(drives[j]);
    }
    CHECK(ps_set_voice(drives[1], &clone.voice));
    CHECK(ps_set_voice(drives[2], &saved.voice));
    for (unsigned i = 0; i < END; i++) {
        for (unsigned j = 0; j < 3; j++) {
            if (i == 0 || i == POWER_OFF)
                CHECK(ps_access(drives[j], 0, PS_IDLE, i == 0));
            ps_render(drives[j], NULL, 1);
            CHECK(ps_get_state(drives[j], &state[j]));
        }
        compare(&state[0], &state[1], "clone");
        compare(&state[0], &state[2], "reloaded");
    }
    CHECK(state[0].rpm > 3100 && state[0].rpm < 3300);
    printf("Fidelity %u, %u frames matched, %.6f RPM after 3 s\n", fidelity, END, state[0].rpm);
    for (unsigned j = 0; j < 3; j++) ps_destroy(drives[j]);
}

int main(void)
{
    const char *path = "st225-roundtrip.voice";
    VoiceProfile clone = {0}, loaded;
    ps_config stock;
    char snippet[4096];
    CHECK(ps_version() == PS_ABI_VERSION);
    CHECK(ps_profile_config(&stock, "seagate-st225", RATE));
    CHECK(ps_profile_voice("seagate-st225", &clone.voice));
    CHECK(clone.voice.single_hall && clone.voice.self_bias);
    CHECK(clone.voice.mfm_controller == PS_MFM_ST225);
    clone.config = stock;
    clone.config.profile = 0;
    strcpy(clone.id, "renamed-drive");
    CHECK(voice_profile_save(path, &clone));
    CHECK(voice_profile_load(path, &loaded));
    CHECK(!strcmp(loaded.id, clone.id) && !loaded.config.profile);
    CHECK(voice_profile_format_c(&loaded, snippet, sizeof(snippet)));
    CHECK(strstr(snippet, ".self_bias = 1") && strstr(snippet, ".single_hall = 1"));
    cycle(stock, clone, loaded, PS_REALTIME);
    cycle(stock, clone, loaded, PS_DETAILED);

    /* A v1 voice has the old five flags and no mechanism record. */
    FILE *src = fopen(path, "r");
    FILE *dst = fopen("st225-legacy.voice", "w");
    char line[512];
    CHECK(src && dst && fgets(line, sizeof(line), src));
    fputs("DRIVE_VOICE 1\n", dst);
    while (fgets(line, sizeof(line), src))
        if (strncmp(line, "mechanism ", 10)) fputs(line, dst);
    CHECK(!ferror(src) && !fclose(src) && !fclose(dst));
    CHECK(voice_profile_load("st225-legacy.voice", &loaded));
    CHECK(loaded.voice.single_hall && !loaded.voice.self_bias);
    CHECK(loaded.voice.mfm_controller == PS_MFM_GENERIC);
    remove("st225-legacy.voice");
    remove(path);
    return 0;
}
