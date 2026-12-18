/* SPDX-License-Identifier: GPL-2.0-or-later
 * Offline drive audition for all DriveDynamics storage families (HDD, ST-506,
 * 3.5"/5.25" floppy, CD/DVD optical, Iomega Zip/Jaz, MO and removable disks).
 * The worker only reads its private project snapshot.
 * No recording samples are used as excitation. */
#include "audition.h"
#include "motor_preview.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IS(l,t) (!strcmp((l)->type,t))
#define STEP (AUDITION_RATE/1000)

typedef struct { const char *name; uint32_t ps_kind; int model_kind; } GenericVoice;
static const GenericVoice generics[]={
    {"generic-hdd",PS_HDD,DL_HDD},
    {"generic-st506",PS_ST506,DL_ST506},
    {"generic-floppy-35",PS_FLOPPY_35,DL_FLOPPY_35},
    {"generic-floppy-525",PS_FLOPPY_525,DL_FLOPPY_525},
    {"generic-zip",PS_ZIP,DL_ZIP},
    {"generic-mo",PS_MO,DL_MO},
    {"generic-cd",PS_CD,DL_CD},
    {"generic-dvd",PS_DVD,DL_DVD},
};
enum { GENERIC_COUNT = (int)(sizeof(generics)/sizeof(*generics)) };

static struct {
    uint32_t (*version)(void);
    const char *(*case_name)(uint32_t);
    int (*set_case)(ps_drive *,const char *);
    int (*defaults)(ps_config *,uint32_t,uint32_t);
    const char *(*profile_name)(uint32_t);
    int (*profile_config)(ps_config *,const char *,uint32_t);
    ps_drive *(*create)(const ps_config *);
    void (*destroy)(ps_drive *);
    int (*command_set)(ps_drive *,const ps_command *);
    void (*render)(ps_drive *,float *,uint32_t);
    int (*get_state)(const ps_drive *,ps_state *);
    int (*load_initial)(ps_drive *,int,int);
    int (*load_command)(ps_drive *,unsigned);
    int (*floppy_seek)(ps_drive *,uint32_t,double,uint32_t);
    int (*floppy_pulses)(ps_drive *,int32_t,double);
    int (*optical_speed)(ps_drive *,double);
} api;

static int ps_to_model_kind(uint32_t kind)
{
    switch(kind){
        case PS_FLOPPY_35: return DL_FLOPPY_35;
        case PS_FLOPPY_525: return DL_FLOPPY_525;
        case PS_HDD: return DL_HDD;
        case PS_ST506: return DL_ST506;
        case PS_ZIP: return DL_ZIP;
        case PS_MO: return DL_MO;
        case PS_CD: return DL_CD;
        case PS_DVD: return DL_DVD;
        default: return DL_OTHER;
    }
}

static int resolve_config(ps_config *c,const char *name)
{
    if(!api.version||!name||!name[0])return 0;
    for(int i=0;i<GENERIC_COUNT;i++)
        if(!strcmp(name,generics[i].name))
            return api.defaults(c,generics[i].ps_kind,AUDITION_RATE);
    return api.profile_config(c,name,AUDITION_RATE);
}

int audition_load(const wchar_t *path)
{
    HMODULE h=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!h)return 0;
#define LOAD(f) do { FARPROC a=GetProcAddress(h,"ps_" #f); if(!a)goto fail; memcpy(&api.f,&a,sizeof(a)); }while(0)
#define OPT(f) do { FARPROC a=GetProcAddress(h,"ps_" #f); if(a)memcpy(&api.f,&a,sizeof(a)); }while(0)
    LOAD(version);LOAD(defaults);LOAD(profile_name);LOAD(profile_config);LOAD(create);LOAD(destroy);
    LOAD(command_set);LOAD(render);LOAD(get_state);
    OPT(case_name);OPT(set_case);OPT(load_initial);OPT(load_command);
    OPT(floppy_seek);OPT(floppy_pulses);OPT(optical_speed);
#undef LOAD
#undef OPT
    if(api.version()==PS_ABI_VERSION)return 1;
fail:
    FreeLibrary(h);memset(&api,0,sizeof(api));return 0;
}

const char *audition_profile(int index)
{
    if(!api.version||index<0)return NULL;
    for(unsigned i=1;i<4096;i++){
        const char *name=api.profile_name(i);
        if(!name)break;
        ps_config c;
        if(api.profile_config(&c,name,AUDITION_RATE))
            if(index--==0)return name;
    }
    if(index>=0&&index<GENERIC_COUNT)return generics[index].name;
    return NULL;
}

int audition_profile_kind(const char *name)
{
    ps_config c;
    if(!resolve_config(&c,name))return -1;
    return ps_to_model_kind(c.kind);
}

const char *audition_case(int index)
{
    if(!api.version||!api.case_name||index<0)return NULL;
    return api.case_name((uint32_t)index);
}

typedef struct {double start,end,t0,t1,y0,y1;int down,n;} Segment;
static double speed(const Project *p,const Segment *r,double t)
{
    if(t<=r->start)return r->down;
    if(t>=r->end)return !r->down;
    if(t<r->t0)return r->down+(r->y0-r->down)*(t-r->start)/(r->t0-r->start);
    if(t>r->t1)return r->y1+(!r->down-r->y1)*(t-r->t1)/(r->end-r->t1);
    return model_sample(p,t)*60/(p->rpm*p->order);
}
static int known(const Label *a,double cylinders)
{
    return cylinders>1 && a->value>=0 && a->value<cylinders && a->aux>=0 && a->aux<cylinders;
}
static double radius(const ps_config *c,double cylinders,double cylinder)
{
    double frac=fmax(0,fmin(1,cylinder/(cylinders-1)));
    if(c->kind>=PS_MO)return c->inner_mm+(c->outer_mm-c->inner_mm)*frac;
    return c->outer_mm-(c->outer_mm-c->inner_mm)*frac;
}
static double clamp_period_us(double us)
{
    return fmax(250.0,fmin(100000.0,us));
}
static int supports_loader(uint32_t kind)
{
    return kind<=PS_FLOPPY_525 || kind>=PS_CD;
}

int audition_render(Audition *job,int (*cancelled)(void))
{
    ps_drive *d=NULL;
    Project *p=calloc(1,sizeof(*p));
    Segment *ramps=calloc(LABEL_CAPACITY,sizeof(*ramps));
    int ok=0;
    job->error[0]=0;job->pcm=NULL;job->skipped=0;
#define FAIL(m) do {snprintf(job->error,sizeof(job->error),"%s",m);goto done;}while(0)
    if(!p||!ramps)FAIL("Out of memory.");
    if(!api.version)FAIL("Place a matching drivedynamics.dll beside Drive Labeler.");
    if(!(job->end>job->begin&&job->begin>=0&&job->end-job->begin<=600))
        FAIL("Select a preview interval of up to 600 seconds.");
    model_prepare(&job->project,p);
    ps_config c;
    if(!resolve_config(&c,job->base))FAIL("Select an available drive profile.");
    const int is_optical=c.kind>=PS_CD;
    const int is_floppy=c.kind<=PS_FLOPPY_525;
    const double base_optical_rpm=c.nominal_rpm;
    c.fidelity=PS_DETAILED;
    if(!is_optical&&p->rpm>=60&&p->rpm<=18000)c.nominal_rpm=p->rpm;
    if(p->pole_pairs>=1&&p->pole_pairs<=32)c.pole_pairs=p->pole_pairs;
    if(p->exposure==1)c.motor_exposure=.06;
    else if(p->exposure==2)c.motor_exposure=.70;
    else if(p->exposure==3)c.motor_exposure=.45;
    else if(p->exposure==4)c.motor_exposure=.35;
    if(p->inner_mm>=1&&p->inner_mm<=120&&p->outer_mm>p->inner_mm+.01&&p->outer_mm<=200){
        c.inner_mm=p->inner_mm;c.outer_mm=p->outer_mm;
    }
    if(is_floppy&&p->cylinders>1){
        double pitch=(c.outer_mm-c.inner_mm)/(p->cylinders-1);
        if(pitch>=.00001&&pitch<=2)c.track_pitch_mm=pitch;
    }
    double ref_rpm=p->rpm>0?p->rpm:c.nominal_rpm;
    int nr=0;
    double begin=job->begin,end=job->end,accel=0;
    double position=c.kind>=PS_MO?c.inner_mm:c.outer_mm;
    int first_load_kind=0;
    for(int i=0;i<p->count;i++){
        const Label *a=p->labels+i;
        if(a->start>=begin&&a->start<end&&!first_load_kind){
            if(IS(a,"insert")||IS(a,"tray_close"))first_load_kind=1;
            else if(IS(a,"eject")||IS(a,"tray_open"))first_load_kind=2;
        }
        if(!IS(a,"spinup")&&!IS(a,"spindown"))continue;
        if(!(a->end>a->start)||(nr>0&&ramps[nr-1].end>a->start))FAIL("Separate overlapping ramps and check their lengths.");
        Segment *r=ramps+nr++;
        r->down=IS(a,"spindown");r->start=a->start;r->end=a->end;
        if(r->end<=begin||r->start>=end)continue;
        if(r->end-r->start>600)FAIL("Split long ramps into intervals of up to 600 seconds.");
        if(r->start<begin)begin=r->start;
        if(!(p->rpm>0&&p->order>0))FAIL("Set rated RPM and frequency order to audition speed ramps.");
        for(int j=0;j<p->count;j++){
            const Label *l=p->labels+j;
            if(l->start<r->start||l->start>r->end||(!IS(l,"point")&&!IS(l,"trace")))continue;
            double v=60*l->value/(p->rpm*(l->aux>0?l->aux:p->order));
            if(!(v>=0&&v<=2)||(r->n&&l->start<=r->t1))FAIL("Check curve frequencies, orders and duplicate point times.");
            if(!r->n){r->y0=v;r->t0=l->start;}
            r->t1=l->start;r->y1=v;r->n++;
        }
        if(r->n<2)FAIL("Add two or more points to each ramp in this interval, or select the ramp and use Trace ramp.");
        if(!r->down&&!is_optical){
            double h=fmin(.15,r->end-r->start);
            for(double t=r->start;t+h<=r->end;t+=.01){
                if(cancelled())goto done;
                accel=fmax(accel,(speed(p,r,t+h)-speed(p,r,t))/h);
            }
        }
    }
    if(!is_optical){
        double minimum=(p->mass_g>0&&p->inner_mm>0&&p->outer_mm>0)?
            .5e-9*p->mass_g*(p->inner_mm*p->inner_mm+p->outer_mm*p->outer_mm):0;
        preview_inertia(&c,accel,minimum);
    }
    d=api.create(&c);
    if(!d)FAIL("The current geometry, RPM or pole count is outside the engine limits.");
    if(api.set_case&&job->enclosure[0])api.set_case(d,job->enclosure);
    double opt_mult=is_optical?fmax(.5,fmin(64.,ref_rpm/base_optical_rpm)):1.;
    if(is_optical&&api.optical_speed)api.optical_speed(d,opt_mult);
    if(supports_loader(c.kind)&&api.load_initial&&first_load_kind==1)
        api.load_initial(d,0,0);
    job->count=(int)llround((end-job->begin)*AUDITION_RATE);
    if(job->count<1)FAIL("Select a longer interval.");
    job->pcm=malloc((size_t)job->count*sizeof(float));
    if(!job->pcm)FAIL("Select a shorter interval.");
    int segment=0,event=0;
    int running=(first_load_kind==1)?0:(!nr||ramps[0].down);
    while(segment<nr&&ramps[segment].end<=begin)running=!ramps[segment++].down;
    for(int i=0;i<p->count;i++){
        Label *a=p->labels+i;
        if(IS(a,"seek")&&a->start<end&&known(a,p->cylinders)){
            position=radius(&c,p->cylinders,a->start<begin?a->aux:a->value);
            if(a->start>=begin)break;
        }
    }
    if(running){
        double init_rpm=is_optical?base_optical_rpm:c.nominal_rpm;
        ps_command cmd={init_rpm,position,PS_IDLE,0};
        if(!api.command_set(d,&cmd))FAIL("Invalid initial drive state.");
        for(int i=0;i<800;i++){
            if(cancelled())goto done;
            ps_state state;api.render(d,NULL,AUDITION_RATE/40);api.get_state(d,&state);
            if(state.rpm>.5*init_rpm&&fabs(state.rpm-state.target_rpm)<.01*fmax(60.,state.target_rpm)&&!state.seek_busy)break;
        }
    }
    const double tau=preview_tau(&c);
    int offset=(int)llround((job->begin-begin)*AUDITION_RATE);
    for(int frame=-offset;frame<job->count;frame+=STEP){
        if(cancelled())goto done;
        double t=job->begin+(double)frame/AUDITION_RATE;
        while(segment<nr&&ramps[segment].end<=t)running=!ramps[segment++].down;
        double demand=running;
        if(segment<nr&&ramps[segment].start<=t&&ramps[segment].n){
            const Segment *r=ramps+segment;
            ps_state state;api.get_state(d,&state);
            if(is_optical){
                double sp=speed(p,r,t);
                demand=sp>.02?1.:0.;
                if(api.optical_speed&&sp>.02)
                    api.optical_speed(d,fmax(.5,fmin(64.,sp*ref_rpm/base_optical_rpm)));
            } else {
                demand=preview_demand(speed(p,r,t),speed(p,r,t+tau),state.rpm/ref_rpm);
            }
        }
        int floppy_stepped=0;
        while(event<p->count&&p->labels[event].start<=t){
            const Label *a=&p->labels[event++];
            if(a->start<begin)continue;
            if(IS(a,"seek")){
                if(known(a,p->cylinders)){
                    position=radius(&c,p->cylinders,a->aux);
                    if(is_floppy&&api.floppy_seek){
                        double dist=fabs(a->aux-a->value);
                        double per=dist>0&&a->end>a->start?clamp_period_us(1e6*(a->end-a->start)/dist):3000.;
                        if(api.floppy_seek(d,(uint32_t)llround(a->aux),per,0))floppy_stepped=1;
                    }
                } else job->skipped++;
            } else if(IS(a,"step")&&is_floppy&&api.floppy_pulses){
                int cnt=(int)llround(a->value);
                if(cnt!=0){
                    if(cnt>255)cnt=255; else if(cnt<-255)cnt=-255;
                    double per=a->aux>0?clamp_period_us(a->aux*1000.):
                               (a->end>a->start?clamp_period_us(1e6*(a->end-a->start)/fabs((double)cnt)):3000.);
                    if(api.floppy_pulses(d,cnt,per))floppy_stepped=1;
                }
            } else if(IS(a,"track0")&&is_floppy&&api.floppy_seek){
                position=c.outer_mm;
                uint32_t lim=p->cylinders>0&&p->cylinders<=255?(uint32_t)llround(p->cylinders):80;
                if(api.floppy_seek(d,0,3000.,lim))floppy_stepped=1;
            } else if(IS(a,"speedstep")&&is_optical&&api.optical_speed){
                double tgt=a->aux>0?a->aux:a->value;
                if(tgt>0){
                    double mult=tgt>64.?tgt/base_optical_rpm:tgt;
                    opt_mult=fmax(.5,fmin(64.,mult));
                    api.optical_speed(d,opt_mult);
                    running=1;
                }
            } else if(supports_loader(c.kind)&&api.load_command){
                if(IS(a,"eject")||IS(a,"tray_open")){
                    api.load_command(d,PS_EJECT);
                    if(is_optical)running=0;
                } else if(IS(a,"insert")){
                    api.load_command(d,PS_INSERT);
                    if(is_optical)running=1;
                } else if(IS(a,"tray_close")){
                    int loaded=a->value>0;
                    api.load_command(d,loaded||!is_optical?PS_INSERT:PS_CLOSE_EMPTY);
                    if(is_optical)running=loaded;
                }
            }
        }
        uint32_t gate=PS_IDLE;
        for(int j=0;j<p->count;j++){
            const Label *a=p->labels+j;
            if(t>=a->start&&t<=a->end){
                if(IS(a,"write")){gate=PS_WRITE;break;}
                if(IS(a,"read"))gate=PS_READ;
            }
        }
        if(!floppy_stepped){
            double cmd_rpm=is_optical?(demand>0?base_optical_rpm:0.):fmax(0,fmin(20000,ref_rpm*demand));
            ps_command cmd={cmd_rpm,position,gate,0};
            if(!api.command_set(d,&cmd))FAIL("Drive rejected a speed or position request.");
        }
        float y[STEP];api.render(d,y,STEP);
        for(int j=0;j<STEP;j++){
            int k=frame+j;if(k<0||k>=job->count)continue;
            double fade=fmin(1,fmin(k,job->count-1-k)/240.);
            job->pcm[k]=(float)(fade*y[j]);
        }
    }
    ok=1;
done:
    if(!ok){free(job->pcm);job->pcm=NULL;}
    if(d)api.destroy(d);
    free(p);free(ramps);return ok;
}
