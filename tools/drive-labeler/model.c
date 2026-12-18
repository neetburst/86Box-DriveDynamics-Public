/* SPDX-License-Identifier: GPL-2.0-or-later
 * Offline drive identification. No fitted value is read from wall time,
 * filenames, the UI selection or a random generator. */
#include "model.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define TAU 6.2831853071795864769
#define MAXFFT 16384
#define IS(a,s) (!strcmp((a)->type,(s)))
#define EACH(i,p) for(int i=0;i<(p)->count;i++)
typedef long long Frame;
static int msg(char *out,int cap,const char *s,...)
{
    va_list ap; va_start(ap,s);
    if(out && cap>0) vsnprintf(out,cap,s,ap);
    va_end(ap);
    return 0;
}
static FILE *open_file(const char *file,int write)
{
    if(!file || !file[0]) return NULL;
#ifdef _WIN32
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,file,-1,NULL,0);
    if(!n) return NULL;
    wchar_t *path=calloc(n,sizeof(wchar_t));
    if(!path) return NULL;
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,file,-1,path,n);
    FILE *f=_wfopen(path,write?L"wb":L"rb");
    free(path);
    return f;
#else
    return fopen(file,write?"wb":"rb");
#endif
}
static const char *const kind_ids[DL_KIND_COUNT]={
    "hdd","st506","floppy35","floppy525","cd","dvd","zip","jaz","mo","removable","tape","other"
};
static const char *const kind_titles[DL_KIND_COUNT]={
    "Hard disk (IDE / SCSI)","Hard disk (ST-506 / MFM)","3.5\" Floppy","5.25\" Floppy",
    "CD-ROM / CD-RW","DVD-ROM / DVD-RW","Iomega Zip","Iomega Jaz",
    "Magneto-Optical (MO)","Removable disk (SyQuest / LS-120 / PD)","Tape / QIC / Cassette","Other mechanism"
};
static const char *const kind_voices[DL_KIND_COUNT]={
    "seagate-st3120a","seagate-st225","epson-sd800","epson-sd700",
    "generic-cd","generic-dvd","generic-zip","generic-zip",
    "generic-mo","generic-hdd","generic-floppy-525","generic-hdd"
};
static const char *const speed_ids[SPEED_MODE_COUNT]={
    "unspecified","cav","clv","zclv","pcav","linear"
};
const char *model_kind_id(int kind)
{
    return kind>=0 && kind<DL_KIND_COUNT ? kind_ids[kind] : kind_ids[DL_HDD];
}
const char *model_kind_title(int kind)
{
    return kind>=0 && kind<DL_KIND_COUNT ? kind_titles[kind] : kind_titles[DL_HDD];
}
const char *model_kind_default_voice(int kind)
{
    return kind>=0 && kind<DL_KIND_COUNT ? kind_voices[kind] : kind_voices[DL_HDD];
}
int model_kind_from_id(const char *id)
{
    if(!id) return -1;
    for(int i=0;i<DL_KIND_COUNT;i++) if(!strcmp(id,kind_ids[i])) return i;
    return -1;
}
const char *model_speed_id(int mode)
{
    return mode>=0 && mode<SPEED_MODE_COUNT ? speed_ids[mode] : speed_ids[SPEED_UNSPECIFIED];
}
int model_speed_from_id(const char *id)
{
    if(!id) return -1;
    for(int i=0;i<SPEED_MODE_COUNT;i++) if(!strcmp(id,speed_ids[i])) return i;
    return -1;
}
void model_apply_kind(Project *p,int kind)
{
    if(!p || kind<0 || kind>=DL_KIND_COUNT) return;
    p->kind=kind;
    switch(kind) {
        case DL_HDD:
            p->speed_mode=SPEED_CAV; p->rpm=3600; p->order=12; p->diameter_mm=95; p->platters=2; p->heads=4; p->cylinders=1024;
            p->inner_mm=19; p->outer_mm=46; p->mass_g=0; p->form_factor=3.5;
            p->actuator=2; p->transmission=1; p->pole_pairs=4; p->exposure=1; break;
        case DL_ST506:
            p->speed_mode=SPEED_CAV; p->rpm=3600; p->order=20; p->diameter_mm=130; p->platters=2; p->heads=4; p->cylinders=615;
            p->inner_mm=39; p->outer_mm=58; p->mass_g=0; p->form_factor=5.25;
            p->actuator=1; p->transmission=1; p->pole_pairs=4; p->exposure=1; break;
        case DL_FLOPPY_35:
            p->speed_mode=SPEED_CAV; p->rpm=300; p->order=12; p->diameter_mm=86; p->platters=1; p->heads=2; p->cylinders=80;
            p->inner_mm=24.6875; p->outer_mm=39.5; p->mass_g=0; p->form_factor=3.5;
            p->actuator=1; p->transmission=1; p->pole_pairs=6; p->exposure=3; break;
        case DL_FLOPPY_525:
            p->speed_mode=SPEED_CAV; p->rpm=300; p->order=6; p->diameter_mm=130; p->platters=1; p->heads=2; p->cylinders=80;
            p->inner_mm=36.5125; p->outer_mm=57.15; p->mass_g=0; p->form_factor=5.25;
            p->actuator=1; p->transmission=2; p->pole_pairs=3; p->exposure=2; break;
        case DL_CD:
            p->speed_mode=SPEED_CLV; p->rpm=480; p->order=12; p->diameter_mm=120; p->platters=1; p->heads=1; p->cylinders=0;
            p->inner_mm=24; p->outer_mm=58; p->mass_g=16; p->form_factor=5.25;
            p->actuator=3; p->transmission=1; p->pole_pairs=6; p->exposure=4; break;
        case DL_DVD:
            p->speed_mode=SPEED_CLV; p->rpm=1389; p->order=12; p->diameter_mm=120; p->platters=1; p->heads=1; p->cylinders=0;
            p->inner_mm=24; p->outer_mm=58; p->mass_g=16; p->form_factor=5.25;
            p->actuator=3; p->transmission=1; p->pole_pairs=6; p->exposure=4; break;
        case DL_ZIP:
            p->speed_mode=SPEED_CAV; p->rpm=2941; p->order=8; p->diameter_mm=95; p->platters=1; p->heads=2; p->cylinders=2891;
            p->inner_mm=23; p->outer_mm=40.5; p->mass_g=0; p->form_factor=3.5;
            p->actuator=2; p->transmission=1; p->pole_pairs=4; p->exposure=3; break;
        case DL_JAZ:
            p->speed_mode=SPEED_CAV; p->rpm=5400; p->order=8; p->diameter_mm=95; p->platters=2; p->heads=4; p->cylinders=0;
            p->inner_mm=23; p->outer_mm=44.5; p->mass_g=0; p->form_factor=3.5;
            p->actuator=2; p->transmission=1; p->pole_pairs=4; p->exposure=3; break;
        case DL_MO:
            p->speed_mode=SPEED_CAV; p->rpm=3600; p->order=8; p->diameter_mm=86; p->platters=1; p->heads=1; p->cylinders=0;
            p->inner_mm=22; p->outer_mm=40; p->mass_g=0; p->form_factor=3.5;
            p->actuator=2; p->transmission=1; p->pole_pairs=4; p->exposure=3; break;
        case DL_REMOVABLE:
            p->speed_mode=SPEED_CAV; p->rpm=3600; p->order=8; p->diameter_mm=95; p->platters=1; p->heads=2; p->cylinders=0;
            p->inner_mm=22; p->outer_mm=44; p->mass_g=0; p->form_factor=3.5;
            p->actuator=2; p->transmission=1; p->pole_pairs=4; p->exposure=3; break;
        case DL_TAPE:
            p->speed_mode=SPEED_LINEAR; p->rpm=180; p->order=1; p->diameter_mm=0; p->platters=0; p->heads=1; p->cylinders=0;
            p->inner_mm=0; p->outer_mm=0; p->mass_g=0; p->form_factor=5.25;
            p->actuator=4; p->transmission=2; p->pole_pairs=0; p->exposure=3; break;
        default:
            p->speed_mode=SPEED_UNSPECIFIED; p->rpm=1800; p->order=1; p->diameter_mm=0; p->platters=0; p->heads=0; p->cylinders=0;
            p->inner_mm=0; p->outer_mm=0; p->mass_g=0; p->form_factor=0;
            p->actuator=0; p->transmission=0; p->pole_pairs=0; p->exposure=0; break;
    }
}
void model_init(Project *p)
{
    memset(p,0,sizeof(*p));
    strcpy(p->name,"Untitled"); p->rpm=3600; p->order=12;
}
static int valid(const Project *p)
{
    if(!p || p->kind<0 || p->kind>=DL_KIND_COUNT || p->speed_mode<0 || p->speed_mode>=SPEED_MODE_COUNT ||
       p->actuator<0 || p->actuator>4 || p->transmission<0 || p->transmission>4 ||
       p->pole_pairs<0 || p->pole_pairs>2048 || p->exposure<0 || p->exposure>4 ||
       !(p->form_factor>=0 && p->form_factor<1000) || p->count<0 || p->count>LABEL_CAPACITY || !memchr(p->name,0,sizeof(p->name))
       || strpbrk(p->name,"\r\n\t") || !(p->rpm>=0 && p->rpm<=100000)
       || !(p->order>=0 && p->order<=100000)) return 0;
    double geom[]={p->diameter_mm,p->platters,p->heads,p->cylinders,p->inner_mm,p->outer_mm,p->mass_g};
    for(int i=0;i<7;i++) if(!(geom[i]>=0 && geom[i]<=1e9)) return 0;
    for(int i=1;i<=3;i++) if(floor(geom[i])!=geom[i]) return 0;
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(!memchr(a->type,0,sizeof(a->type)) || !a->type[0] ||
           strspn(a->type,"abcdefghijklmnopqrstuvwxyz0123456789_-")!=strlen(a->type) ||
           !(a->start>=0 && a->end>=a->start && a->end<1e10) ||
           !(fabs(a->value)<=1e10 && fabs(a->aux)<=1e10) ||
           !(a->smooth>=0 && a->smooth<=100 && floor(a->smooth)==a->smooth)) return 0;
    }
    return 1;
}
static void fields(FILE *f,const Project *p,int force_device)
{
    fprintf(f,"name %s\ngeometry %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g %.17g\n",
            p->name,p->rpm,p->order,p->diameter_mm,p->platters,p->heads,p->cylinders,p->inner_mm,p->outer_mm,p->mass_g);
    fprintf(f,"design %d %d %d %d %.17g\n",p->actuator,p->transmission,p->pole_pairs,p->exposure,p->form_factor);
    if(force_device || p->kind!=DL_HDD || p->speed_mode!=SPEED_UNSPECIFIED)
        fprintf(f,"device %s %s\n",model_kind_id(p->kind),model_speed_id(p->speed_mode));
}
static int finish(FILE *f)
{
    int bad=ferror(f); return !fclose(f) && !bad;
}
int model_save(const char *file,const Project *p)
{
    if(!valid(p)) return 0;
    FILE *f=open_file(file,1); if(!f) return 0;
    int version=1;
    EACH(i,p) if(p->labels[i].smooth) version=2;
    fprintf(f,"DRIVE_LABELS %d\n",version); fields(f,p,0);
    EACH(i,p) {
        const Label *a=p->labels+i;
        fprintf(f,"%s %.17g %.17g %.17g %.17g",a->type,a->start,a->end,a->value,a->aux);
        if(version==2) fprintf(f," %.0f",a->smooth);
        fputc('\n',f);
    }
    return finish(f);
}
static int line(FILE *f,char *s)
{
    if(!fgets(s,512,f)) return 0;
    s[strcspn(s,"\r\n")]=0;
    return 1;
}
int model_load(const char *file,Project *p)
{
    if(!p) return 0;
    FILE *f=open_file(file,0); if(!f) return 0;
    Project *q=calloc(1,sizeof(*q)); int ok=0;
    char s[512],extra;
    if(!q || !line(f,s)) goto done;
    int v2=!strcmp(s,"DRIVE_LABELS 2");
    if((!v2 && strcmp(s,"DRIVE_LABELS 1")) || !line(f,s) ||
       strncmp(s,"name ",5) || strlen(s+5)>=sizeof(q->name)) goto done;
    strcpy(q->name,s+5);
    if(!line(f,s) || sscanf(s,"geometry %lf %lf %lf %lf %lf %lf %lf %lf %lf %c",
       &q->rpm,&q->order,&q->diameter_mm,&q->platters,&q->heads,&q->cylinders,
       &q->inner_mm,&q->outer_mm,&q->mass_g,&extra)!=9) goto done;
    while(line(f,s)) {
        if(!s[0]) continue;
        if(!strncmp(s,"design ",7)) {
            if(sscanf(s,"design %d %d %d %d %lf %c",&q->actuator,&q->transmission,
               &q->pole_pairs,&q->exposure,&q->form_factor,&extra)!=5) goto done;
            continue;
        }
        if(!strncmp(s,"device ",7)) {
            char kind_buf[32]="",speed_buf[32]="";
            int n=sscanf(s,"device %31s %31s %c",kind_buf,speed_buf,&extra);
            if(n<1 || n>2) goto done;
            int k=model_kind_from_id(kind_buf);
            int sm=n==2 ? model_speed_from_id(speed_buf) : SPEED_UNSPECIFIED;
            if(k<0 || sm<0) goto done;
            q->kind=k; q->speed_mode=sm;
            continue;
        }
        if(q->count>=LABEL_CAPACITY) goto done;
        Label *a=q->labels+q->count++;
        if(v2) {
            if(sscanf(s,"%23s %lf %lf %lf %lf %lf %c",a->type,&a->start,&a->end,
                      &a->value,&a->aux,&a->smooth,&extra)!=6) goto done;
        } else if(sscanf(s,"%23s %lf %lf %lf %lf %c",a->type,&a->start,&a->end,&a->value,&a->aux,&extra)!=5) goto done;
    }
    if(!ferror(f) && valid(q)) { *p=*q; ok=1; }
done:
    free(q); fclose(f); return ok;
}
typedef struct {
    double re[MAXFFT],im[MAXFFT],power[MAXFFT/2+1];
    double hz;
    int n;
} Spectrum;
static int excluded(const Project *p,double t)
{
    EACH(j,p) {
        const Label *a=p->labels+j;
        if(IS(a,"ignore") && t>=a->start && t<a->end) return 1;
    }
    return 0;
}
/* Hann window and zero-padded radix-2 transform. Reject ignored samples
 * before windowing, including a partial overlap with the analysis frame. */
static void spectrum(Spectrum *s,const Project *p,const float *x,int rate,Frame count,Frame lo,Frame hi)
{
    if(lo<0) lo=0;
    if(hi>count) hi=count;
    int len=(int)fmin(MAXFFT,hi-lo),n=512;
    while(n<2*len && n<MAXFFT) n*=2;
    s->n=n; s->hz=(double)rate/n;
    memset(s->re,0,n*sizeof(double)); memset(s->im,0,n*sizeof(double));
    for(int i=0;i<len;i++) s->re[i]=x[lo+i]*(.5-.5*cos(TAU*(i+.5)/len));
    EACH(j,p) {
        const Label *a=p->labels+j;
        if(!IS(a,"ignore")) continue;
        Frame a0=llround(a->start*rate),a1=llround(a->end*rate);
        for(Frame i=a0<lo?lo:a0;i<a1 && i<lo+len;i++) s->re[i-lo]=0;
    }
    for(int i=1,j=0;i<n;++i) {
        int b=n>>1; for(;j&b;b>>=1) j^=b;
        j^=b;
        if(i<j) { double t=s->re[i]; s->re[i]=s->re[j]; s->re[j]=t; }
    }
    for(int stride=1;stride<n;stride*=2) {
        double cr=cos(TAU/(2*stride)),ci=-sin(TAU/(2*stride));
        for(int base=0;base<n;base+=2*stride) {
            double wr=1,wi=0;
            for(int i=base;i<base+stride;++i) {
                int j=i+stride;
                double r=wr*s->re[j]-wi*s->im[j], m=wr*s->im[j]+wi*s->re[j];
                s->re[j]=s->re[i]-r; s->im[j]=s->im[i]-m;
                s->re[i]+=r; s->im[i]+=m;
                double old=wr; wr=cr*wr-ci*wi; wi=ci*old+cr*wi;
            }
        }
    }
    for(int i=0;i<=n/2;i++) s->power[i]=s->re[i]*s->re[i]+s->im[i]*s->im[i];
}
static double peak(const Spectrum *s,int i)
{
    double a=log(s->power[i-1]+1e-25), b=log(s->power[i]+1e-25), c=log(s->power[i+1]+1e-25);
    double d=a-2*b+c;
    return (i+(d<0 ? fmax(-.5,fmin(.5,.5*(a-c)/d)) : 0))*s->hz;
}
static int by_time(const void *va,const void *vb)
{
    const Label *a=va,*b=vb;
    if(a->start!=b->start) return a->start<b->start?-1:1;
    return strcmp(a->type,b->type);
}
static int check(const Project *p,const float *x,int rate,Frame n,char *out,int cap)
{
    (void)x;
    if(!valid(p) || n<=0 || rate<1000 || rate>768000)
        return msg(out,cap,"Check the timeline, labels and numeric fields.");
    if(p->outer_mm && p->inner_mm>=p->outer_mm) return msg(out,cap,"Inner radius must be below outer radius.");
    if(p->outer_mm && p->diameter_mm && 2*p->outer_mm>p->diameter_mm)
        return msg(out,cap,"Outer radius exceeds media radius.");
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(llround(a->end*rate)>n) return msg(out,cap,"Label %d extends beyond the timeline length.",i+1);
        if((IS(a,"point") || IS(a,"trace")) && (a->value<0 || a->value>rate*.5 || a->aux<0))
            return msg(out,cap,"Check Hz and order for point %d.",i+1);
    }
    return 1;
}
static double hz_at(const Project *p,const Label *range,double t)
{
    int down=IS(range,"spindown");
    double t0=range->start,t1=range->end,limit=p->rpm*p->order/60;
    double f0=down?limit:0, f1=down?0:limit;
    EACH(j,p) {
        const Label *a=p->labels+j;
        if(!IS(a,"point") || a->start<range->start || a->start>range->end ) continue;
        double v=a->value*(a->aux>0?p->order/a->aux:1);
        if(a->start==t) return v;
        if(a->start<t && a->start>=t0) { t0=a->start; f0=v; }
        if(a->start>t && a->start<=t1) { t1=a->start; f1=v; }
    }
    return f0+(f1-f0)*(t-t0)/(t1-t0);
}
/* Viterbi ridge tracker. The search corridor follows the operator's
 * interpolated shaft-order anchors. Penalize rapid jumps across lines.
 * A missing ridge is not an observation and never creates a label. */
enum { NODES=49, CENTER=24, STEPS=160 };
typedef struct { double hz,quality,cost; int prev; } Node;
static int follow(Project *p,const Label *range,const float *x,int rate,Frame count,Spectrum *s)
{
    double length=range->end-range->start, nominal=p->rpm*p->order/60;
    if(length<.025) return 0;

    int steps=(int)fmin(STEPS,fmax(4,ceil(length/.055)));
    int width=(int)fmin(MAXFFT/2,fmin(length*.7,fmin(.2,fmax(.045,sqrt(7*length/nominal))))*rate);
    Node (*g)[NODES]=calloc(steps,sizeof(*g));
    if(!g) return -1;
    double spacing=fmax(1.0,nominal*.005);
    for(int i=0;i<steps;i++) {
        double t=range->start+length*(i+.5)/steps, prior=hz_at(p,range,t);
        Frame mid=llround(t*rate);
        Frame lower=llround(range->start*rate),upper=llround(range->end*rate);
        spectrum(s,p,x,rate,count,mid-width/2<lower ? lower : mid-width/2,
                 mid+width/2>upper ? upper : mid+width/2);
        int masked=excluded(p,t);
        double total=0;
        for(int k=1;k<s->n/2;k++) total+=s->power[k];
        for(int j=0;j<NODES;j++) {
            Node *n=&g[i][j]; double dv=(j-CENTER)*spacing;
            n->hz=prior+dv;
            int k=(int)fmax(0,fmin(s->n/2,round(n->hz/s->hz)));
            if(!masked && k>1 && k<s->n/2-1 && total>1.e-10 && n->hz>25) {
                int band=(int)fmax(6,ceil(spacing*16/s->hz));
                double local=0; int bins=0;
                for(int l=k-band;l<=k+band;l++) if(l>0 && l<s->n/2) {local+=s->power[l]; bins++;}
                double ratio=s->power[k]*bins/(local+1.e-20);
                if(ratio>1.8 && s->power[k]>total*.00012) {
                    n->quality=log(ratio);
                    if(s->power[k]>=s->power[k-1] && s->power[k]>=s->power[k+1]) n->hz=peak(s,k);
                }
            }
            double best=1.e30;
            if(i) for(int h=0;h<NODES;h++) {
                double d=j-h,cost=g[i-1][h].cost+.09*d*d;
                if(cost<best) { best=cost; n->prev=h; }
            }
            n->cost=(i?best:0)+.004*(j-CENTER)*(j-CENTER)-n->quality;
        }
    }
    int best=CENTER;
    for(int h=0;h<NODES;h++) if(g[steps-1][h].cost<g[steps-1][best].cost) best=h;
    int added=0;
    for(int i=steps-1;i>=0;i--) {
        Node n=g[i][best]; best=n.prev;
        if(!n.quality) continue;
        double t=range->start+length*(i+.5)/steps;
        int skip=0;
        EACH(j,p) if(IS(p->labels+j,"point") && fabs(p->labels[j].start-t)<.35*length/steps) skip=1;
        if(skip) continue;
        if(p->count==LABEL_CAPACITY) { free(g); return -1; }
        p->labels[p->count++]=(Label){"trace",t,t,n.hz,p->order,65};
        added++;
    }
    free(g); return added;
}
int model_trace_range(Project *p,int label_index,const float *x,int rate,Frame count,char *out,int cap)
{
    if(!x) return msg(out,cap,"Open a WAV recording to trace a ramp.");
    if(!check(p,x,rate,count,out,cap)) return 0;
    if(label_index<0 || label_index>=p->count ||
       !(IS(p->labels+label_index,"spinup") || IS(p->labels+label_index,"spindown")))
        return msg(out,cap,"Select one spinup or spindown range to trace.");
    if(!(p->rpm>0 && p->order>0 && p->rpm*p->order/60<rate*.5))
        return msg(out,cap,"Set RPM and a shaft order below Nyquist.");
    Project *q=malloc(sizeof(*q)); Spectrum *s=malloc(sizeof(*s));
    if(!q || !s) { free(q); free(s); return msg(out,cap,"Out of memory."); }
    const Label *a=p->labels+label_index;
    *q=*p; q->count=0;
    EACH(i,p) {
        const Label *b=p->labels+i;
        if(i!=label_index && (IS(b,"spinup") || IS(b,"spindown")) &&
           a->start<b->end && b->start<a->end) {
            free(q); free(s);
            return msg(out,cap,"Separate the overlapping ramps before tracing.");
        }
        if(!IS(b,"trace") || b->start<a->start || b->start>a->end)
            q->labels[q->count++]=*b;
    }
    int added=follow(q,a,x,rate,count,s);
    if(added>0) {
        /* Preserve tuning when retracing an unchanged sampling grid. */
        for(int i=q->count-added;i<q->count;i++) EACH(j,p) {
            const Label *old=p->labels+j;
            if(IS(old,"trace") && fabs(old->start-q->labels[i].start)<.5/rate)
                q->labels[i].smooth=old->smooth;
        }
        qsort(q->labels,q->count,sizeof(Label),by_time);
        *p=*q;
        msg(out,cap,"Traced %d observations. Review against the spectrum.",added);
    } else msg(out,cap,added<0?"Too many curve points.":"No ridge found in the selected ramp. Check order and anchors.");
    free(s); free(q); return added>0;
}
static double hz(const Project *p,const Label *a)
{
    return a->aux>0 ? a->value*p->order/a->aux : a->value;
}
/* Shape-preserving Hermite slope. A turning point has zero slope so a
 * user-defined plateau or overshoot cannot acquire additional extrema. */
static double slope(double h0,double h1,double d0,double d1)
{
    if(d0*d1<=0) return 0;
    return 3*(h0+h1)/((2*h1+h0)/d0+(h1+2*h0)/d1);
}
static double tangent(const Project *p,const Label *a,const Label *b,const Label *c)
{
    if(!a && !c) return 0;
    if(!a) return (hz(p,c)-hz(p,b))/(c->start-b->start);
    if(!c) return (hz(p,b)-hz(p,a))/(b->start-a->start);
    double h0=b->start-a->start,h1=c->start-b->start;
    return slope(h0,h1,(hz(p,b)-hz(p,a))/h0,(hz(p,c)-hz(p,b))/h1);
}
static int ramp(const Label *a) { return IS(a,"spinup") || IS(a,"spindown"); }
static int point(const Label *a) { return IS(a,"point") || IS(a,"trace"); }
/* Each fitted frequency is a blend of its measured value and the
 * time-weighted line between its fitted neighbours. Solve all points
 * together, so alternating errors decay instead of swapping sign.
 * A zero-strength point is an exact constraint. At 100% the intervening
 * points lie on the secant between constraints, even with uneven times.
 * Solve in project order so a change of tracked harmonic is harmless. */
void model_prepare(const Project *src,Project *p)
{
    *p=*src;
    qsort(p->labels,p->count,sizeof(Label),by_time);
    Label *v[LABEL_CAPACITY];
    double upper[LABEL_CAPACITY],rhs[LABEL_CAPACITY];
    int n=0,used=0;
    EACH(i,p) {
        Label *a=p->labels+i;
        if(point(a) && excluded(src,a->start)) continue;
        p->labels[used]=*a;
        if(point(a)) v[n++]=p->labels+used;
        used++;
    }
    p->count=used;
    /* A ramp boundary pins the last point before it and the first
     * after it. An explicit point exactly at a boundary is shared. */
    for(int i=0;i<n;++i) {
        Label *a=v[i];
        double weight=a->smooth*.01;
        if(!i || i==n-1) weight=0;
        if(weight) {
            double l=v[i-1]->start,r=v[i+1]->start;
            if(l>=a->start || a->start>=r) weight=0;
            EACH(j,p) {
                const Label *b=p->labels+j;
                if(ramp(b) && ((l<b->start && b->start<r) ||
                               (l<b->end && b->end<r))) weight=0;
            }
        }
        rhs[i]=hz(p,a); upper[i]=0;
        if(!weight) continue;
        double left=weight*(v[i+1]->start-a->start)/(v[i+1]->start-v[i-1]->start);
        double denom=1-left*upper[i-1];
        upper[i]=(weight-left)/denom;
        rhs[i]=((1-weight)*rhs[i]+left*rhs[i-1])/denom;
    }
    for(int i=n-1;i>=0;i--) {
        if(i+1<n) rhs[i]+=upper[i]*rhs[i+1];
        if(v[i]->smooth>0) {
            v[i]->value=rhs[i];
            v[i]->aux=0;
        }
    }
}
double model_sample(const Project *p,double t)
{
    double lo=0,hi=1.e10;
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(ramp(a)) {
            if(t>=a->start && t<=a->end) {lo=a->start;hi=a->end; break;}
            if(a->start>t) hi=fmin(nextafter(a->start,-INFINITY),hi);
            if(a->end<t) lo=fmax(nextafter(a->end,INFINITY),lo);
        }
    }
    const Label *a=NULL,*b=NULL,*c=NULL,*d=NULL;
    EACH(i,p) {
        const Label *v=p->labels+i;
        if(!point(v) || v->start<lo || v->start>hi) continue;
        if(v->start==t) return hz(p,v);
        if(v->start<t) {
            if(!b || v->start>b->start) { a=b; b=v; }
            else if(v->start<b->start && (!a || v->start>a->start)) a=v;
        } else {
            if(!c || v->start<c->start) { d=c; c=v; }
            else if(v->start>c->start && (!d || v->start<d->start)) d=v;
        }
    }
    if(!b || !c) return -1;
    double h=c->start-b->start,u=(t-b->start)/h,w=1-u;
    return w*w*((1+2*u)*hz(p,b)+u*h*tangent(p,a,b,c))
          +u*u*((1+2*w)*hz(p,c)-w*h*tangent(p,b,c,d));
}

double model_curve(const Project *p,double t)
{
    Project prepared;
    model_prepare(p,&prepared);
    return model_sample(&prepared,t);
}

static double db(double power) { return 10*log10(fmax(power,1.e-16)); }
static int earlier(const Label *a,const Label *b) { return a->start<b->start; }
/* Inspect only an explicitly labeled interval. These are measurements of
 * the microphone signal, never a classification of a mechanical event. */
static void event(FILE *f,const Project *p,const Label *a,const float *x,int rate,Frame count,Spectrum *s)
{
    Frame begin=llround(a->start*rate),end=llround(a->end*rate),used=0;
    double sum=0,pk=0,band[5]={0},dominant=0,best=0;
    if(x && !IS(a,"ignore") && end>begin) {
        Frame cursor=begin;
        /* Sorted masks may overlap. Walk their union at sample precision. */
        for(int j=0;j<=p->count && cursor<end;j++) {
            const Label *mask=j<p->count?p->labels+j:NULL;
            if(mask && !IS(mask,"ignore")) continue;
            Frame stop=mask?llround(mask->start*rate):end;
            if(stop>end) stop=end;
            while(cursor<stop) {
                double v=x[cursor++];
                sum+=v*v; pk=fmax(pk,fabs(v)); used++;
            }
            if(mask && cursor<llround(mask->end*rate)) cursor=llround(mask->end*rate);
        }
        int windows=(int)fmin(80,1+(end-begin)/(rate*.075));
        int width=(int)fmin(MAXFFT/2,fmin(rate*.12,end-begin));
        for(int j=0;j<windows;j++) {
            Frame l=begin+llround((end-begin-width)*(windows==1?.5:(double)j/(windows-1)));
            spectrum(s,p,x,rate,count,l,l+width);
            for(int k=1;k<s->n/2;k++) {
                double freq=k*s->hz,v=s->power[k];
                if(freq<20) continue;
                int b=freq<120?0:freq<500?1:freq<1500?2:freq<4000?3:4;
                band[b]+=v;
                if(v>best) { best=v; dominant=peak(s,k); }
            }
        }
    }
    double energy=0;
    for(int k=0;k<5;k++) energy+=band[k];
    fprintf(f,"event %s %.9f %.9f %.9g %.9g %.9f %.3f %.3f %.4f",
            a->type,a->start,a->end,a->value,a->aux,(double)used/rate,
            db(used?sum/used:0),db(pk*pk),dominant);
    for(int k=0;k<5;k++) fprintf(f," %.7f",energy?band[k]/energy:0);
    fputc('\n',f);
}
static void emit_curve(FILE *f,const Project *p,const Label *range,int index)
{
    const Label *v[LABEL_CAPACITY]; int n=0;
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(!point(a) || earlier(a,range) || a->start>range->end) continue;
        v[n++]=a;
    }
    double scale=60/(p->order*p->rpm);
    double duration=range->end-range->start;
    fprintf(f,"curve %d %s %.9f %.9f %d\n",index,range->type,range->start,duration,n);
    double peak_dev=0,area=0,prev=0;
    for(int i=0;i<n;i++) {
        const Label *a=v[i];
        double sec=a->start-range->start;
        double dy=tangent(p,i?v[i-1]:NULL,a,i+1<n?v[i+1]:NULL)*scale;
        double y=hz(p,a)*scale;
        double deviation=y-(IS(range,"spinup")?sec/duration:1-sec/duration);
        peak_dev=fmax(peak_dev,fabs(deviation));
        if(i) area+=.5*(prev+deviation)*(a->start-v[i-1]->start)/duration;
        prev=deviation;
        fprintf(f,"knot %.9f %.10f %.10f %s\n",sec,y,dy,a->type);
    }
    if(n>=2) fprintf(f,"bend %d %.9f %.9f\n",index,peak_dev,area);
}
int model_export(const char *file,const Project *src,const float *x,int rate,Frame count,char *out,int cap)
{
    if(!check(src,x,rate,count,out,cap)) return 0;
    if(src->count<1) return msg(out,cap,"Add a label or curve point before exporting.");
    int need_shaft=0;
    EACH(i,src) if(ramp(src->labels+i) || point(src->labels+i)) need_shaft=1;
    if(need_shaft && !(src->order>0 && src->rpm>0)) return msg(out,cap,"Set rated RPM and order for speed ramps or curve points.");
    Project *p=malloc(sizeof(*p)); Spectrum *s=malloc(sizeof(*s));
    if(!p || !s) {free(p);free(s);return msg(out,cap,"Out of memory.");}
    *p=*src; qsort(p->labels,p->count,sizeof(Label),by_time);
    double last=-1,previous=-1;
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(ramp(a)) {
            if(a->start<last || a->end-a->start<1./rate) {
                free(s);free(p);return msg(out,cap,"Give each ramp a non-overlapping time interval.");
            }
            last=a->end;
        }
        if(point(a)) {
            if(a->start-previous<.5/rate) {
                free(s);free(p);return msg(out,cap,"Separate coincident curve points at %.6f s.",previous);
            }
            previous=a->start;
        }
    }
    Project fitted;
    model_prepare(p,&fitted);
    FILE *f=open_file(file,1);
    if(!f) { free(s);free(p);return msg(out,cap,"Could not create profile."); }
    fputs("DRIVE_PROFILE 1\n",f); fields(f,p,1);
    fprintf(f,"recording %d %lld\n",rate,count);
    if(p->mass_g>0 && p->outer_mm>0 && p->inner_mm>0)
        fprintf(f,"annular_inertia_proxy %.12g\n",.5e-9*p->mass_g*(p->outer_mm*p->outer_mm+p->inner_mm*p->inner_mm));
    int curves=0,events=0,pairs=0;
    double sx=0,sy=0,sxx=0,sxy=0;
    EACH(i,p) {
        const Label *a=p->labels+i;
        if(point(a)) {
            if(!excluded(p,a->start)) fprintf(f,"observation %.9f %.9f %.9f %s\n",a->start,a->value,a->aux>0?a->aux:p->order,a->type);
            continue;
        }
        event(f,p,a,x,rate,count,s); events++;
        if(ramp(a)) emit_curve(f,&fitted,a,++curves);
        if(IS(a,"seek") && a->value>=0 && a->aux>=0 && a->value!=a->aux && a->end>a->start) {
            int masked=0;
            EACH(j,p) {
                const Label *b=p->labels+j;
                if(IS(b,"ignore") && b->start<a->end && a->start<b->end) masked=1;
            }
            if(masked) continue;
            double u=sqrt(fabs(a->value-a->aux)),v=1.e6*(a->end-a->start);
            sx+=u; sy+=v; sxx+=u*u; sxy+=u*v; pairs++;
        }
    }
    double det=pairs*sxx-sx*sx;
    if(pairs>=2 && det>1.e-8*sxx*pairs) {
        double k=(pairs*sxy-sx*sy)/det, intercept=(sy-k*sx)/pairs;
        if(k>0 && intercept>=0)
            fprintf(f,"seek_fit_us %.9f %.9f %d\n",intercept,k,pairs);
    }
    fputs("end\n",f);
    free(s); free(p);
    if(!finish(f)) return msg(out,cap,"Failed writing the profile.");
    msg(out,cap,"Exported %d ramps and %d labeled events.",curves,events);
    return 1;
}
