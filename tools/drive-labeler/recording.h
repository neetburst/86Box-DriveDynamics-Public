/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef RECORDING_H
#define RECORDING_H
#include <stddef.h>
typedef struct {float *mono; int rate; long long frames;} Wave;
extern Wave wav;
int recording_open(const wchar_t *path);
void recording_close(void);
const float *recording_spectrum(double t,int bins);
double recording_peak(double t,double hz);
void recording_stop(void);
int recording_play(double start,double end);
int recording_play_mono(const float *samples,int rate,long long count,double start);
double recording_position(int loop);
#endif
