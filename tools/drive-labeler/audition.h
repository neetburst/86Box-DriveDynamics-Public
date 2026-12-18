/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef AUDITION_H
#define AUDITION_H
#include "model.h"
#include "voice_profile.h"
#include <stddef.h>
#define AUDITION_RATE 48000
typedef struct {
    Project project;
    char base[96];
    char enclosure[64];
    int use_custom;
    VoiceProfile custom;
    double begin,end;
    float *pcm;
    int count,skipped;
    char error[256];
} Audition;
int audition_load(const wchar_t *absolute_path);
const char *audition_profile(int index);
int audition_profile_kind(const char *name);
int audition_inspect_profile(const char *name, VoiceProfile *out);
int audition_supports_custom_voice(void);
const char *audition_case(int index);
int audition_render(Audition *job,int (*cancelled)(void));
#endif
