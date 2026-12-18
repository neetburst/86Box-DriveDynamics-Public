/* SPDX-License-Identifier: GPL-2.0-or-later
 * Offline drive audition for all DriveDynamics storage families (HDD, ST-506,
 * 3.5"/5.25" floppy, CD/DVD optical, Iomega Zip/Jaz, MO and removable disks),
 * including user-designed custom acoustic voices via ps_set_voice() and
 * full event-driven synthesis for seeks, modes, tones, track0, headbang,
 * startup tests, steps, clicks/retries, focus lock, clamp/headload, speed
 * changes, media loading and read/write transfers.
 * The worker only reads its private project snapshot.
 * No recording samples are used as excitation. */
#include "audition.h"
#include "motor_preview.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IS(l,t) (!strcmp((l)->type,t))
#define STEP (AUDITION_RATE/1000)
#define AUD_TAU 6.28318530717958647692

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
    int (*profile_voice)(const char *,ps_voice_spec *);
    int (*set_voice)(ps_drive *,const ps_voice_spec *);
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
    OPT(profile_voice);OPT(set_voice);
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

int audition_supports_custom_voice(void)
{
    return api.version && api.profile_voice && api.set_voice;
}

int audition_inspect_profile(const char *name, VoiceProfile *out)
{
    if(!out||!api.version)return 0;
    VoiceProfile vp;
    memset(&vp,0,sizeof(vp));
    if(!resolve_config(&vp.config,name))return 0;
    if(api.profile_voice){
        if(!api.profile_voice(name,&vp.voice))return 0;
    } else {
        vp.voice.kind=vp.config.kind;
        vp.voice.rpm=vp.config.nominal_rpm;
        vp.voice.finish_mm=.02;vp.voice.finish_gain=.01;
        for(int i=0;i<12;i++){vp.voice.hz[i]=150*(i+1);vp.voice.weight[i]=1;vp.voice.decay_ms[i]=12;}
        vp.voice.motor=vp.voice.surface=vp.voice.step=vp.voice.slide=1;
    }
    vp.config.profile=0;
    snprintf(vp.id,sizeof(vp.id),"%s-custom",name);
    *out=vp;
    return 1;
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
static double effective_cylinders(const Project *p,const ps_config *c)
{
    if(p->cylinders>1)return p->cylinders;
    if(c->kind<=PS_FLOPPY_525)return 80.;
    double est=floor((c->outer_mm-c->inner_mm)/fmax(1e-4,c->track_pitch_mm));
    return fmax(80.,fmin(4096.,est));
}
static double radius_for_track(const ps_config *c,double cylinders,double cyl)
{
    double denom=fmax(1.,cylinders-1.);
    double frac=fmax(0.,fmin(1.,cyl/denom));
    if(c->kind>=PS_MO)return c->inner_mm+(c->outer_mm-c->inner_mm)*frac;
    return c->outer_mm-(c->outer_mm-c->inner_mm)*frac;
}
static double home_radius(const ps_config *c)
{
    return c->kind>=PS_MO?c->inner_mm:c->outer_mm;
}
static double park_radius(const ps_config *c)
{
    return c->kind>=PS_MO?c->outer_mm:c->inner_mm;
}
static double clamp_radius(const ps_config *c,double r)
{
    return fmax(c->inner_mm,fmin(c->outer_mm,r));
}
static double clamp_period_us(double us)
{
    return fmax(1500.0,fmin(40000.0,us));
}
static int supports_loader(uint32_t kind)
{
    return kind<=PS_FLOPPY_525 || kind>=PS_CD;
}

/* Stateful resonant/tonal overlay slots so `mode`, `tone`, `clamp`, and
 * `headload` labels synthesize smooth, phase-continuous acoustic response
 * coupled to the live drive output. */
enum { MAX_OVERLAYS = 16 };
typedef struct {
    int label_idx;
    int is_mode;      /* 1 = modal resonator, 0 = narrowband tone */
    double phase;
    double rx, ry;    /* complex pole state */
    double env;
    double last_hz;
} OverlaySlot;

typedef struct {
    double x1, y1, x2, y2; /* two-mode damped latch/clamp resonator */
    double c1, s1, c2, s2;
    double amp1, amp2;
} LatchResonator;

static void latch_init(LatchResonator *lr)
{
    memset(lr,0,sizeof(*lr));
    double dt=1.0/AUDITION_RATE;
    double r1=exp(-dt/0.018), w1=AUD_TAU*420.0*dt;
    double r2=exp(-dt/0.010), w2=AUD_TAU*1680.0*dt;
    lr->c1=r1*cos(w1); lr->s1=r1*sin(w1);
    lr->c2=r2*cos(w2); lr->s2=r2*sin(w2);
}

static void latch_kick(LatchResonator *lr,double strength,int high_pitch)
{
    double dt=1.0/AUDITION_RATE;
    double hz1=high_pitch?640.0:360.0, hz2=high_pitch?2050.0:1280.0;
    double tau1=high_pitch?0.013:0.022, tau2=high_pitch?0.008:0.012;
    double r1=exp(-dt/tau1), w1=AUD_TAU*hz1*dt;
    double r2=exp(-dt/tau2), w2=AUD_TAU*hz2*dt;
    lr->c1=r1*cos(w1); lr->s1=r1*sin(w1);
    lr->c2=r2*cos(w2); lr->s2=r2*sin(w2);
    lr->x1+=strength*0.65;
    lr->x2+=strength*0.50;
}

static double latch_tick(LatchResonator *lr)
{
    double nx1=lr->c1*lr->x1-lr->s1*lr->y1;
    lr->y1=lr->s1*lr->x1+lr->c1*lr->y1;
    lr->x1=nx1;
    double nx2=lr->c2*lr->x2-lr->s2*lr->y2;
    lr->y2=lr->s2*lr->x2+lr->c2*lr->y2;
    lr->x2=nx2;
    if(fabs(lr->x1)+fabs(lr->y1)<1e-20)lr->x1=lr->y1=0;
    if(fabs(lr->x2)+fabs(lr->y2)<1e-20)lr->x2=lr->y2=0;
    return lr->x1+lr->x2;
}

static OverlaySlot *find_or_alloc_overlay(OverlaySlot *slots,int label_idx,int is_mode)
{
    for(int i=0;i<MAX_OVERLAYS;i++)
        if(slots[i].label_idx==label_idx)return &slots[i];
    for(int i=0;i<MAX_OVERLAYS;i++){
        if(slots[i].label_idx<0){
            memset(&slots[i],0,sizeof(slots[i]));
            slots[i].label_idx=label_idx;
            slots[i].is_mode=is_mode;
            return &slots[i];
        }
    }
    return NULL;
}

/* Deterministic pseudo-random helper for multi-seek / retry patterns */
static double hash_unit(unsigned n)
{
    n^=n>>16; n*=0x7feb352du; n^=n>>15; n*=0x846ca68bu; n^=n>>16;
    return (double)(n&0xffffu)/65535.0;
}

/* Pick an audible target radius opposite the current position */
static double next_auto_seek_radius(const ps_config *c,double cur,unsigned seq)
{
    double span=c->outer_mm-c->inner_mm;
    double mid=0.5*(c->inner_mm+c->outer_mm);
    double u=0.35+0.55*hash_unit(seq+17u);
    double target=(cur>=mid)?(c->inner_mm+(1.0-u)*0.55*span):(c->outer_mm-(1.0-u)*0.55*span);
    if(fabs(target-cur)<0.25*span)
        target=(cur>=mid)?(c->inner_mm+0.12*span):(c->outer_mm-0.12*span);
    return clamp_radius(c,target);
}

int audition_render(Audition *job,int (*cancelled)(void))
{
    ps_drive *d=NULL;
    Project *p=calloc(1,sizeof(*p));
    Segment *ramps=calloc(LABEL_CAPACITY,sizeof(*ramps));
    int *last_substep=calloc(LABEL_CAPACITY,sizeof(int));
    int ok=0;
    job->error[0]=0;job->pcm=NULL;job->skipped=0;
#define FAIL(m) do {snprintf(job->error,sizeof(job->error),"%s",m);goto done;}while(0)
    if(!p||!ramps||!last_substep)FAIL("Out of memory.");
    if(!api.version)FAIL("Place a matching drivedynamics.dll beside Drive Labeler.");
    if(!(job->end>job->begin&&job->begin>=0&&job->end-job->begin<=600))
        FAIL("Select a preview interval of up to 600 seconds.");
    model_prepare(&job->project,p);
    for(int i=0;i<p->count;i++)last_substep[i]=-1;
    ps_config c;
    if(job->use_custom){
        if(!voice_profile_valid(&job->custom))FAIL("Check custom voice parameters (out of engine bounds).");
        c=job->custom.config;
        c.sample_rate=AUDITION_RATE;
        c.profile=0;
        if(!c.seed)c.seed=1;
    } else {
        if(!resolve_config(&c,job->base))FAIL("Select an available drive profile.");
    }
    const int is_optical=c.kind>=PS_CD;
    const int is_floppy=c.kind<=PS_FLOPPY_525;
    const double base_optical_rpm=c.nominal_rpm;
    c.fidelity=PS_DETAILED;
    if(!job->use_custom){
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
    }
    const double eff_cyl=effective_cylinders(p,&c);
    const double stroke=c.outer_mm-c.inner_mm;
    double ref_rpm=job->use_custom?c.nominal_rpm:(p->rpm>0?p->rpm:c.nominal_rpm);
    int nr=0;
    double begin=job->begin,end=job->end,accel=0;
    double position=home_radius(&c);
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
        if(p->rpm>0&&p->order>0){
            for(int j=0;j<p->count;j++){
                const Label *l=p->labels+j;
                if(l->start<r->start||l->start>r->end||(!IS(l,"point")&&!IS(l,"trace")))continue;
                double v=60*l->value/(p->rpm*(l->aux>0?l->aux:p->order));
                if(!(v>=0&&v<=2)||(r->n&&l->start<=r->t1))FAIL("Check curve frequencies, orders and duplicate point times.");
                if(!r->n){r->y0=v;r->t0=l->start;}
                r->t1=l->start;r->y1=v;r->n++;
            }
        }
        if(r->n>=2&&!r->down&&!is_optical){
            double h=fmin(.15,r->end-r->start);
            for(double t=r->start;t+h<=r->end;t+=.01){
                if(cancelled())goto done;
                accel=fmax(accel,(speed(p,r,t+h)-speed(p,r,t))/h);
            }
        }
    }
    if(!is_optical&&!job->use_custom&&accel>0){
        double minimum=(p->mass_g>0&&p->inner_mm>0&&p->outer_mm>0)?
            .5e-9*p->mass_g*(p->inner_mm*p->inner_mm+p->outer_mm*p->outer_mm):0;
        preview_inertia(&c,accel,minimum);
    }
    d=api.create(&c);
    if(!d)FAIL("The current geometry, RPM, bearing or pole count is outside the engine limits.");
    if(job->use_custom){
        if(!api.set_voice)FAIL("Update drivedynamics.dll to support custom acoustic voices.");
        ps_voice_spec sv=job->custom.voice;
        sv.kind=c.kind;
        sv.rpm=c.nominal_rpm;
        if(!api.set_voice(d,&sv))FAIL("Custom voice parameters were rejected by the engine.");
    }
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
        if(IS(a,"seek")&&a->start<end&&a->value>=0&&a->aux>=0){
            double cyls=fmax(eff_cyl,fmax(a->value,a->aux)+1.);
            position=radius_for_track(&c,cyls,a->start<begin?a->aux:a->value);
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
    OverlaySlot overlays[MAX_OVERLAYS];
    for(int i=0;i<MAX_OVERLAYS;i++)overlays[i].label_idx=-1;
    LatchResonator latch;
    latch_init(&latch);

    const double tau=preview_tau(&c);
    double target_rpm_override=0; /* >0 when a speedstep label changed non-optical RPM */
    double rms_est=0.04;          /* running RMS tracker for natural overlay scaling */
    unsigned seek_seq=0;
    int offset=(int)llround((job->begin-begin)*AUDITION_RATE);
    for(int frame=-offset;frame<job->count;frame+=STEP){
        if(cancelled())goto done;
        double t=job->begin+(double)frame/AUDITION_RATE;
        while(segment<nr&&ramps[segment].end<=t)running=!ramps[segment++].down;
        ps_state cur_state;
        api.get_state(d,&cur_state);

        double demand=running;
        if(segment<nr&&ramps[segment].start<=t){
            const Segment *r=ramps+segment;
            if(r->n>=2){
                if(is_optical){
                    double sp=speed(p,r,t);
                    demand=sp>.02?1.:0.;
                    if(api.optical_speed&&sp>.02)
                        api.optical_speed(d,fmax(.5,fmin(64.,sp*ref_rpm/base_optical_rpm)));
                } else {
                    demand=preview_demand(speed(p,r,t),speed(p,r,t+tau),cur_state.rpm/ref_rpm);
                }
            } else {
                /* Natural physical motor spin-up / spin-down when no curve points are drawn */
                demand=r->down?0.:1.;
            }
        }
        int floppy_stepped=0;
        uint32_t faults=0;
        uint32_t gate=PS_IDLE;

        /* One-shot event triggers on label start */
        while(event<p->count&&p->labels[event].start<=t){
            int ev_idx=event++;
            const Label *a=&p->labels[ev_idx];
            if(a->start<begin)continue;
            double dur=fmax(0.005,a->end-a->start);
            if(IS(a,"steady")){
                running=1;
            } else if(IS(a,"seek")){
                if(a->value>=0&&a->aux>=0){
                    double cyls=fmax(eff_cyl,fmax(a->value,a->aux)+1.);
                    double r_to=radius_for_track(&c,cyls,a->aux);
                    if(fabs(r_to-position)<0.02*stroke){
                        double r_from=radius_for_track(&c,cyls,a->value);
                        r_to=(fabs(r_from-position)>=0.04*stroke)?r_from:next_auto_seek_radius(&c,position,seek_seq++);
                    }
                    position=r_to;
                    if(is_floppy&&api.floppy_seek){
                        double dist=fabs(a->aux-a->value);
                        double per=dist>0&&dur>0?clamp_period_us(1e6*dur/dist):3000.;
                        uint32_t tgt=(uint32_t)llround(fmax(0.,fmin(255.,a->aux)));
                        if(api.floppy_seek(d,tgt,per,0))floppy_stepped=1;
                    }
                } else {
                    /* Unknown cylinders (-1/-1): synthesize a realistic audible seek */
                    position=next_auto_seek_radius(&c,position,seek_seq++);
                    if(is_floppy&&api.floppy_pulses){
                        int dir=(seek_seq&1)?1:-1;
                        int cnt=dir*(6+(int)(seek_seq%18));
                        double per=clamp_period_us(1e6*fmin(dur,0.12)/fabs((double)cnt));
                        if(api.floppy_pulses(d,cnt,per))floppy_stepped=1;
                    }
                }
            } else if(IS(a,"step")){
                int cnt=(int)llround(a->value);
                if(!cnt)cnt=4;
                if(cnt>255)cnt=255; else if(cnt<-255)cnt=-255;
                if(is_floppy&&api.floppy_pulses){
                    double per=a->aux>0?clamp_period_us(a->aux*1000.):
                               clamp_period_us(1e6*dur/fabs((double)cnt));
                    if(api.floppy_pulses(d,cnt,per))floppy_stepped=1;
                }
            } else if(IS(a,"track0")){
                double home=home_radius(&c);
                if(is_floppy&&api.floppy_seek){
                    position=home;
                    uint32_t lim=eff_cyl>0&&eff_cyl<=255?(uint32_t)llround(eff_cyl):80;
                    if(api.floppy_seek(d,0,3000.,lim))floppy_stepped=1;
                } else {
                    if(fabs(position-home)<0.10*stroke)
                        position=clamp_radius(&c,home+(home>0.5*(c.inner_mm+c.outer_mm)?-0.28:0.28)*stroke);
                    else
                        position=home;
                }
            } else if(IS(a,"headload")){
                double pk=park_radius(&c), hm=home_radius(&c);
                position=(fabs(position-pk)<0.15*stroke)?hm:pk;
                latch_kick(&latch,fmax(0.08,rms_est*3.5),1);
            } else if(IS(a,"clamp")){
                if(supports_loader(c.kind)&&api.load_command)api.load_command(d,PS_INSERT);
                latch_kick(&latch,fmax(0.10,rms_est*4.0),0);
            } else if(IS(a,"insert")){
                running=1;
                if(supports_loader(c.kind)&&api.load_command){
                    api.load_command(d,PS_INSERT);
                } else {
                    position=home_radius(&c);
                    latch_kick(&latch,fmax(0.10,rms_est*4.0),0);
                }
            } else if(IS(a,"eject")||IS(a,"tray_open")){
                if(supports_loader(c.kind)&&api.load_command){
                    api.load_command(d,PS_EJECT);
                    if(is_optical)running=0;
                } else {
                    running=0;
                    position=park_radius(&c);
                    latch_kick(&latch,fmax(0.09,rms_est*3.8),1);
                }
            } else if(IS(a,"tray_close")){
                int loaded=a->value>0;
                if(supports_loader(c.kind)&&api.load_command){
                    api.load_command(d,loaded||!is_optical?PS_INSERT:PS_CLOSE_EMPTY);
                    if(is_optical)running=loaded;
                } else {
                    running=loaded;
                    latch_kick(&latch,fmax(0.10,rms_est*4.0),0);
                }
            } else if(IS(a,"speedstep")){
                double tgt=a->aux>0?a->aux:a->value;
                if(tgt>0){
                    if(is_optical&&api.optical_speed){
                        double mult=tgt>64.?tgt/base_optical_rpm:tgt;
                        opt_mult=fmax(.5,fmin(64.,mult));
                        api.optical_speed(d,opt_mult);
                        running=1;
                    } else {
                        double new_rpm=tgt<=32.?ref_rpm*tgt:tgt;
                        target_rpm_override=fmax(60.,fmin(18000.,new_rpm));
                        running=1;
                    }
                }
            } else if(IS(a,"read")||IS(a,"write")){
                if(is_optical&&api.optical_speed&&a->value>0&&a->value<=64.){
                    opt_mult=fmax(.5,fmin(64.,a->value));
                    api.optical_speed(d,opt_mult);
                } else if(a->value>0){
                    double cyls=fmax(eff_cyl,fmax(a->value,a->aux)+1.);
                    position=radius_for_track(&c,cyls,a->value);
                }
            }
        }

        /* Continuous / multi-step active intervals */
        for(int j=0;j<p->count;j++){
            const Label *a=p->labels+j;
            if(t<a->start||t>a->end)continue;
            double dur=fmax(0.005,a->end-a->start);
            double u=fmax(0.,fmin(1.,(t-a->start)/dur));
            if(IS(a,"write"))gate=PS_WRITE;
            else if(IS(a,"read")&&gate!=PS_WRITE)gate=PS_READ;

            if(IS(a,"steady")){
                running=1;
            } else if(IS(a,"seek")&&(a->value<0||a->aux<0)&&dur>0.09){
                /* Multi-seek burst over a long unlabeled seek region */
                int sub=(int)((t-a->start)/0.065);
                if(sub>0&&sub!=last_substep[j]&&!cur_state.seek_busy){
                    last_substep[j]=sub;
                    position=next_auto_seek_radius(&c,position,seek_seq++);
                    if(is_floppy&&api.floppy_pulses){
                        int dir=(sub&1)?-1:1;
                        if(api.floppy_pulses(d,dir*(4+(sub%10)),3500.))floppy_stepped=1;
                    }
                }
            } else if(IS(a,"track0")&&!is_floppy){
                /* Finish homing to track 0 on second half if we initially stepped out */
                if(u>=0.4&&last_substep[j]<1){
                    last_substep[j]=1;
                    position=home_radius(&c);
                }
            } else if(IS(a,"headbang")){
                faults|=PS_FAULT_TRK0;
                int sub=(int)((t-a->start)/(is_floppy?0.045:0.032));
                if(sub!=last_substep[j]){
                    last_substep[j]=sub;
                    if(is_floppy&&api.floppy_pulses){
                        if(api.floppy_pulses(d,-8,3200.))floppy_stepped=1;
                    } else {
                        double hm=home_radius(&c);
                        double away=clamp_radius(&c,hm+(hm>0.5*(c.inner_mm+c.outer_mm)?-0.16:0.16)*stroke);
                        position=(sub&1)?away:hm;
                    }
                }
            } else if(IS(a,"selftest")){
                static const double post_frac[5]={0.0,0.75,0.22,0.92,0.0};
                int stage=(int)(u*5.0);
                if(stage>4)stage=4;
                if(stage!=last_substep[j]){
                    last_substep[j]=stage;
                    double trk=post_frac[stage]*(eff_cyl-1.);
                    position=radius_for_track(&c,eff_cyl,trk);
                    if(is_floppy&&api.floppy_seek){
                        uint32_t tgt=(uint32_t)llround(fmax(0.,fmin(255.,trk)));
                        if(api.floppy_seek(d,tgt,3000.,0))floppy_stepped=1;
                    }
                }
            } else if(IS(a,"step")&&!is_floppy){
                int cnt=(int)llround(a->value);
                if(!cnt)cnt=4;
                int nsteps=abs(cnt);
                if(nsteps>64)nsteps=64;
                double step_dt=a->aux>0?fmax(0.004,a->aux*0.001):fmax(0.008,dur/nsteps);
                int sub=(int)((t-a->start)/step_dt);
                if(sub<nsteps&&sub!=last_substep[j]){
                    last_substep[j]=sub;
                    double dir=cnt>0?-1.:1.;
                    if(c.kind>=PS_MO)dir=-dir;
                    double dr=fmax(c.track_pitch_mm,0.045*stroke);
                    position+=dir*dr;
                    if(position<c.inner_mm||position>c.outer_mm)
                        position=clamp_radius(&c,position-2.0*dir*dr);
                }
            } else if(IS(a,"click")){
                faults|=PS_FAULT_TRACKING;
                double cyc=fmin(0.14,fmax(0.04,dur*0.5));
                int half=(int)((t-a->start)/(cyc*0.5));
                if(half!=last_substep[j]){
                    last_substep[j]=half;
                    if(is_floppy&&api.floppy_pulses){
                        if(api.floppy_pulses(d,(half&1)?-4:4,3000.))floppy_stepped=1;
                    } else {
                        double hm=home_radius(&c);
                        double kick=clamp_radius(&c,hm+(hm>0.5*(c.inner_mm+c.outer_mm)?-0.30:0.30)*stroke);
                        position=(half&1)?hm:kick;
                    }
                }
            } else if(IS(a,"focus")){
                if(is_optical){
                    if(u<0.35&&(t-a->start)<0.08)faults|=PS_FAULT_FOCUS;
                } else {
                    int sub=(int)((t-a->start)/0.025);
                    if(sub<4&&sub!=last_substep[j]){
                        last_substep[j]=sub;
                        double dmm=((sub&1)?1.:-1.)*0.04*stroke;
                        position=clamp_radius(&c,position+dmm);
                    }
                }
            } else if(IS(a,"speedstep")&&a->value>0&&a->aux>0&&a->value!=a->aux){
                double cur_val=a->value+(a->aux-a->value)*u;
                if(is_optical&&api.optical_speed){
                    double mult=cur_val>64.?cur_val/base_optical_rpm:cur_val;
                    opt_mult=fmax(.5,fmin(64.,mult));
                    api.optical_speed(d,opt_mult);
                    running=1;
                } else {
                    double new_rpm=cur_val<=32.?ref_rpm*cur_val:cur_val;
                    target_rpm_override=fmax(60.,fmin(18000.,new_rpm));
                    running=1;
                }
            } else if((IS(a,"read")||IS(a,"write"))&&!is_optical&&a->value>=0&&a->aux>0&&a->aux!=a->value){
                int sub=(int)((t-a->start)/0.040);
                if(sub!=last_substep[j]&&!cur_state.seek_busy){
                    last_substep[j]=sub;
                    double cyls=fmax(eff_cyl,fmax(a->value,a->aux)+1.);
                    double trk=a->value+(a->aux-a->value)*u;
                    position=radius_for_track(&c,cyls,trk);
                }
            }
        }

        if(!floppy_stepped){
            double eff_ref=target_rpm_override>0?target_rpm_override:ref_rpm;
            double cmd_rpm=is_optical?(demand>0?base_optical_rpm:0.):fmax(0,fmin(20000,eff_ref*demand));
            ps_command cmd={cmd_rpm,clamp_radius(&c,position),gate,faults};
            if(!api.command_set(d,&cmd))FAIL("Drive rejected a speed or position request.");
        }
        float y[STEP];api.render(d,y,STEP);

        /* Prepare active `mode` and `tone` overlays for this 1 ms block */
        double active_hz[MAX_OVERLAYS];
        double active_env[MAX_OVERLAYS];
        int active_mask[MAX_OVERLAYS];
        memset(active_mask,0,sizeof(active_mask));
        for(int j=0;j<p->count;j++){
            const Label *a=p->labels+j;
            int is_mode=IS(a,"mode");
            int is_tone=IS(a,"tone");
            if(!is_mode&&!is_tone)continue;
            if(t<a->start-0.02||t>a->end+0.05)continue;
            double hz=0;
            if(is_mode){
                hz=a->value>0?a->value:(a->aux>0&&cur_state.rpm>1.?cur_state.rpm*a->aux/60.0:0.);
            } else {
                if(a->value>0&&a->aux>0&&ref_rpm>0&&cur_state.rpm>1.)
                    hz=a->value*(cur_state.rpm/ref_rpm);
                else if(a->value>0)
                    hz=a->value;
                else if(a->aux>0&&cur_state.rpm>1.)
                    hz=cur_state.rpm*a->aux/60.0;
            }
            if(hz<20.||hz>20000.)continue;
            OverlaySlot *sl=find_or_alloc_overlay(overlays,j,is_mode);
            if(!sl)continue;
            int si=(int)(sl-overlays);
            double edge=fmin(0.015,0.25*fmax(0.005,a->end-a->start));
            double env=0.;
            if(t>=a->start&&t<=a->end){
                env=1.;
                if(edge>1e-5){
                    if(t-a->start<edge)env=fmin(env,(t-a->start)/edge);
                    if(a->end-t<edge)env=fmin(env,(a->end-t)/edge);
                }
            }
            active_mask[si]=1;
            active_hz[si]=hz;
            active_env[si]=env;
            sl->last_hz=hz;
        }

        double block_sq=0;
        for(int j=0;j<STEP;j++)block_sq+=(double)y[j]*(double)y[j];
        double block_rms=sqrt(block_sq/STEP);
        rms_est=0.92*rms_est+0.08*fmax(0.008,block_rms);
        double dt=1.0/AUDITION_RATE;
        double slot_cr[MAX_OVERLAYS],slot_sr[MAX_OVERLAYS],slot_w[MAX_OVERLAYS],slot_norm[MAX_OVERLAYS];
        for(int si=0;si<MAX_OVERLAYS;si++){
            if(!active_mask[si])continue;
            double hz=active_hz[si];
            slot_w[si]=AUD_TAU*hz*dt;
            if(overlays[si].is_mode){
                double tau_m=fmax(0.015,fmin(0.055,14.0/fmax(20.,hz)));
                double r=exp(-dt/tau_m);
                slot_cr[si]=r*cos(slot_w[si]);
                slot_sr[si]=r*sin(slot_w[si]);
                slot_norm[si]=1.0-r;
            }
        }

        double spin_scale=fmax(0.35,fmin(1.25,cur_state.rpm/fmax(60.,ref_rpm)));
        for(int j=0;j<STEP;j++){
            double sample=(double)y[j];
            sample+=latch_tick(&latch);
            for(int si=0;si<MAX_OVERLAYS;si++){
                if(!active_mask[si])continue;
                OverlaySlot *sl=&overlays[si];
                sl->env+=0.005*(active_env[si]-sl->env);
                sl->phase+=slot_w[si];
                if(sl->phase>=AUD_TAU)sl->phase-=AUD_TAU;
                if(sl->is_mode){
                    /* Normalized 2nd-order modal resonator excited by live drive audio + shaft vibration */
                    double excite=slot_norm[si]*(sample*3.2 + 1.25*rms_est*spin_scale*sin(sl->phase));
                    double nx=slot_cr[si]*sl->rx-slot_sr[si]*sl->ry+excite;
                    sl->ry=slot_sr[si]*sl->rx+slot_cr[si]*sl->ry;
                    sl->rx=nx;
                    sample+=sl->env*sl->rx;
                } else {
                    /* Narrowband tonal component (fundamental + subtle 2nd harmonic) */
                    double tone_sig=sin(sl->phase)+0.12*sin(2.0*sl->phase);
                    sample+=sl->env*fmax(0.020,rms_est*0.55)*spin_scale*tone_sig;
                }
            }
            int k=frame+j;if(k<0||k>=job->count)continue;
            double fade=fmin(1,fmin(k,job->count-1-k)/240.);
            job->pcm[k]=(float)(fade*sample);
        }
    }
    ok=1;
done:
    if(!ok){free(job->pcm);job->pcm=NULL;}
    if(d)api.destroy(d);
    free(last_substep);free(p);free(ramps);return ok;
}
