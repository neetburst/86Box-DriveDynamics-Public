/* SPDX-License-Identifier: GPL-2.0-or-later
 * Offline drive audition. The worker only reads its private project snapshot.
 * No recording samples are used as excitation. */
#include "audition.h"
#include "motor_preview.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define IS(l,t) (!strcmp((l)->type,t))
#define STEP (AUDITION_RATE/1000)
static struct {
    uint32_t (*version)(void);
    const char *(*profile_name)(uint32_t);
    int (*profile_config)(ps_config *,const char *,uint32_t);
    ps_drive *(*create)(const ps_config *);
    void (*destroy)(ps_drive *);
    int (*command_set)(ps_drive *,const ps_command *);
    void (*render)(ps_drive *,float *,uint32_t);
    int (*get_state)(const ps_drive *,ps_state *);
} api;

int audition_load(const wchar_t *path)
{
    HMODULE h=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!h)return 0;
#define LOAD(f) do { FARPROC a=GetProcAddress(h,"ps_" #f); if(!a)goto fail; memcpy(&api.f,&a,sizeof(a)); }while(0)
    LOAD(version);LOAD(profile_name);LOAD(profile_config);LOAD(create);LOAD(destroy);
    LOAD(command_set);LOAD(render);LOAD(get_state);
#undef LOAD
    if(api.version()==PS_ABI_VERSION)return 1;
fail:
    FreeLibrary(h);memset(&api,0,sizeof(api));return 0;
}
const char *audition_profile(int index)
{
    if(!api.version)return NULL;
    for(unsigned i=1;i<4096;i++){
        const char *name=api.profile_name(i); if(!name)return NULL;
        ps_config c;
        if(api.profile_config(&c,name,AUDITION_RATE)&&(c.kind==PS_HDD||c.kind==PS_ST506))
            if(index--==0)return name;
    }
    return NULL;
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
    return c->outer_mm-(c->outer_mm-c->inner_mm)*cylinder/(cylinders-1);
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
    if(!api.profile_config(&c,job->base,AUDITION_RATE))FAIL("Select an available HDD profile.");
    c.fidelity=PS_DETAILED;c.nominal_rpm=p->rpm;
    if(p->pole_pairs)c.pole_pairs=p->pole_pairs;
    if(p->exposure)c.motor_exposure=p->exposure==2?.70:.06;
    if(p->inner_mm>0&&p->outer_mm>p->inner_mm){c.inner_mm=p->inner_mm;c.outer_mm=p->outer_mm;}
    int nr=0;
    double begin=job->begin,end=job->end,accel=0,position=c.outer_mm;
    for(int i=0;i<p->count;i++){
        const Label *a=p->labels+i;
        if(!IS(a,"spinup")&&!IS(a,"spindown"))continue;
        if(!(a->end>a->start)||(nr>0&&ramps[nr-1].end>a->start))FAIL("Separate overlapping ramps and check their lengths.");
        Segment *r=ramps+nr++;
        r->down=IS(a,"spindown");r->start=a->start;r->end=a->end;
        if(r->end<=begin||r->start>=end)continue;
        if(r->end-r->start>600)FAIL("Split long ramps into intervals of up to 600 seconds.");
        if(r->start<begin)begin=r->start;
        for(int j=0;j<p->count;j++){
            const Label *l=p->labels+j;
            if(l->start<r->start||l->start>r->end||(!IS(l,"point")&&!IS(l,"trace")))continue;
            double v=60*l->value/(p->rpm*(l->aux>0?l->aux:p->order));
            if(!(v>=0&&v<=2)||(r->n&&l->start<=r->t1))FAIL("Check curve frequencies, orders and duplicate point times.");
            if(!r->n){r->y0=v;r->t0=l->start;}
            r->t1=l->start;r->y1=v;r->n++;
        }
        if(r->n<2)FAIL("Add two or more points to each ramp in this interval, or select the ramp and use Trace ramp.");
        if(!r->down){
            double h=fmin(.15,r->end-r->start);
            for(double t=r->start;t+h<=r->end;t+=.01){
                if(cancelled())goto done;
                accel=fmax(accel,(speed(p,r,t+h)-speed(p,r,t))/h);
            }
        }
    }
    double minimum=(p->mass_g>0&&p->inner_mm>0&&p->outer_mm>0)?
        .5e-9*p->mass_g*(p->inner_mm*p->inner_mm+p->outer_mm*p->outer_mm):0;
    preview_inertia(&c,accel,minimum);
    d=api.create(&c);
    if(!d)FAIL("The current geometry, RPM or pole count is outside the engine limits.");
    job->count=(int)llround((end-job->begin)*AUDITION_RATE);
    if(job->count<1)FAIL("Select a longer interval.");
    job->pcm=malloc((size_t)job->count*sizeof(float));
    if(!job->pcm)FAIL("Select a shorter interval.");
    int segment=0,event=0,running=!nr||ramps[0].down;
    while(segment<nr&&ramps[segment].end<=begin)running=!ramps[segment++].down;
    for(int i=0;i<p->count;i++){
        Label *a=p->labels+i;
        if(IS(a,"seek")&&a->start<end&&known(a,p->cylinders)){
            position=radius(&c,p->cylinders,a->start<begin?a->aux:a->value);
            if(a->start>=begin)break;
        }
    }
    if(running){
        ps_command cmd={p->rpm,position,PS_IDLE,0};
        if(!api.command_set(d,&cmd))FAIL("Invalid initial drive state.");
        for(int i=0;i<800;i++){
            if(cancelled())goto done;
            ps_state state;api.render(d,NULL,AUDITION_RATE/40);api.get_state(d,&state);
            if(fabs(state.rpm-p->rpm)<.003*p->rpm&&!state.seek_busy)break;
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
            demand=preview_demand(speed(p,r,t),speed(p,r,t+tau),state.rpm/p->rpm);
        }
        while(event<p->count&&p->labels[event].start<=t){
            const Label *a=&p->labels[event++];
            if(a->start<begin||!IS(a,"seek"))continue;
            if(known(a,p->cylinders))position=radius(&c,p->cylinders,a->aux);
            else job->skipped++;
        }
        ps_command cmd={fmax(0,fmin(20000,p->rpm*demand)),position,PS_IDLE,0};
        if(!api.command_set(d,&cmd))FAIL("Drive rejected a speed or position request.");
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
