/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef VOICE_PROFILE_H
#define VOICE_PROFILE_H
#include "physical_storage.h"

typedef struct VoiceProfile {
    char id[64];
    ps_config config;
    ps_voice_spec voice;
} VoiceProfile;

int voice_profile_valid(const VoiceProfile *vp);
int voice_profile_save(const char *path, const VoiceProfile *vp);
int voice_profile_load(const char *path, VoiceProfile *vp);
int voice_profile_format_c(const VoiceProfile *vp, char *out, int capacity);
#endif
