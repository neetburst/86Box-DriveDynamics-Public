/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DRIVE_MODEL_H
#define DRIVE_MODEL_H
#define LABEL_CAPACITY 2048
typedef struct { char type[24]; double start,end,value,aux,smooth; } Label;
typedef struct {
    char name[96];
    double rpm,order,diameter_mm,platters,heads,cylinders,inner_mm,outer_mm,mass_g;
    int count;
    Label labels[LABEL_CAPACITY];
    int actuator,transmission,pole_pairs,exposure;
    double form_factor;
} Project;
void model_init(Project *p);
int model_save(const char *file,const Project *p);
int model_load(const char *file,Project *p);
int model_export(const char *file,const Project *p,const float *mono,int rate,long long frames,char *message,int capacity);
double model_curve(const Project *p,double seconds);
/* Prepare once per edit for repeated sampling. Raw observations stay in src. */
void model_prepare(const Project *src,Project *prepared);
double model_sample(const Project *prepared,double seconds);
int model_trace_range(Project *p,int label_index,const float *mono,int rate,long long frames,char *message,int capacity);
#endif
