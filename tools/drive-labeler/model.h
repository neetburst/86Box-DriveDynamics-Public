/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DL_MODEL_H
#define DL_MODEL_H
#define LABEL_CAPACITY 2048
enum DriveKind {
    DL_HDD = 0,
    DL_ST506 = 1,
    DL_FLOPPY_35 = 2,
    DL_FLOPPY_525 = 3,
    DL_CD = 4,
    DL_DVD = 5,
    DL_ZIP = 6,
    DL_JAZ = 7,
    DL_MO = 8,
    DL_REMOVABLE = 9,
    DL_TAPE = 10,
    DL_OTHER = 11,
    DL_KIND_COUNT = 12
};
enum SpeedMode {
    SPEED_UNSPECIFIED = 0,
    SPEED_CAV = 1,
    SPEED_CLV = 2,
    SPEED_ZCLV = 3,
    SPEED_PCAV = 4,
    SPEED_LINEAR = 5,
    SPEED_MODE_COUNT = 6
};
typedef struct { char type[24]; double start,end,value,aux,smooth; } Label;
typedef struct {
    char name[96];
    int kind,speed_mode;
    double rpm,order,diameter_mm,platters,heads,cylinders,inner_mm,outer_mm,mass_g;
    int count;
    Label labels[LABEL_CAPACITY];
    int actuator,transmission,pole_pairs,exposure;
    double form_factor;
} Project;
void model_init(Project *p);
void model_apply_kind(Project *p,int kind);
const char *model_kind_id(int kind);
const char *model_kind_title(int kind);
const char *model_kind_default_voice(int kind);
int model_kind_from_id(const char *id);
const char *model_speed_id(int mode);
int model_speed_from_id(const char *id);
int model_save(const char *file,const Project *p);
int model_load(const char *file,Project *p);
int model_export(const char *file,const Project *p,const float *mono,int rate,long long frames,char *message,int capacity);
double model_curve(const Project *p,double seconds);
/* Prepare once per edit for repeated sampling. Raw observations stay in src. */
void model_prepare(const Project *src,Project *prepared);
double model_sample(const Project *prepared,double seconds);
int model_trace_range(Project *p,int label_index,const float *mono,int rate,long long frames,char *message,int capacity);
#endif
