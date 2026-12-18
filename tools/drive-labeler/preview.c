/* SPDX-License-Identifier: GPL-2.0-or-later
 * Offline profile audition for HDD, ST-506, floppy, Zip, MO and optical drives.
 * Only the motor reference is driven from the selected curve.
 * Position, actual RPM, current and sound stay in the DLL. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <wchar.h>
#include "motor_preview.h"
enum { RATE=48000, MAX_KNOTS=2048, STEP=48 };
typedef struct { double t,y,slope; } Knot;
typedef struct {
    double rpm,inner,outer,pairs,exposure,duration,inertia;
    char device[32];
    int count,down;
    Knot knot[MAX_KNOTS];
} Ramp;
static int load(FILE *f,int id,Ramp *r)
{
    char line[1024],type[24];
    if(!fgets(line,sizeof(line),f) || strcmp(line,"DRIVE_PROFILE 1\n")) return 0;
    int found=0;
    while(fgets(line,sizeof(line),f)) {
        int i,n;
        double start,dur;
        if(!strncmp(line,"geometry ",9)) {
            if(sscanf(line+9,"%lf %*f %*f %*f %*f %*f %lf %lf",&r->rpm,&r->inner,&r->outer)!=3) return 0;
        } else if(sscanf(line,"annular_inertia_proxy %lf",&r->inertia)==1) {
            if(!(r->inertia>=0 && r->inertia<.1)) return 0;
        } else if(!strncmp(line,"design ",7)) {
            if(sscanf(line+7,"%*d %*d %lf %lf",&r->pairs,&r->exposure)!=2) return 0;
        } else if(!strncmp(line,"device ",7)) {
            sscanf(line+7,"%31s",r->device);
        } else if(sscanf(line,"curve %d %23s %lf %lf %d",&i,type,&start,&dur,&n)==5 && i==id) {
            if(n<2 || n>MAX_KNOTS || !(dur>.001 && dur<=600) || found) return 0;
            r->count=n; r->duration=dur; r->down=!strcmp(type,"spindown");
            if(!r->down && strcmp(type,"spinup")) return 0;
            for(int j=0;j<n;j++) {
                Knot *k=&r->knot[j];
                if(!fgets(line,sizeof(line),f) || sscanf(line,"knot %lf %lf %lf",&k->t,&k->y,&k->slope)!=3 ||
                   !(k->t>=0 && k->t<=dur+1.e-7 && k->y>=0 && k->y<=2 && fabs(k->slope)<1.e5) ||
                   (j && k->t<=r->knot[j-1].t)) return 0;
            }
            found=1;
        } else if(!strcmp(line,"end\n")) return found && r->rpm>=60 && r->rpm<=18000;
    }
    return 0;
}
static double sample(const Ramp *r,double t)
{
    const Knot *a=r->knot,*last=r->knot+r->count-1;
    if(t<=0) return r->down;
    if(t>=r->duration) return !r->down;
    if(t<a->t) return r->down+(a->y-r->down)*t/a->t;
    if(t>last->t) return last->y+(!r->down-last->y)*(t-last->t)/(r->duration-last->t);
    while(a+1<last && a[1].t<t) a++;
    const Knot *b=a+1;
    double h=b->t-a->t,u=(t-a->t)/h,w=1-u;
    return w*w*((1+2*u)*a->y+u*h*a->slope)+u*u*((1+2*w)*b->y-w*h*b->slope);
}
static int resolve_base(ps_config *c,const char *base)
{
    static const struct { const char *name; uint32_t kind; } generics[]={
        {"generic-hdd",PS_HDD},{"generic-st506",PS_ST506},
        {"generic-floppy-35",PS_FLOPPY_35},{"generic-floppy-525",PS_FLOPPY_525},
        {"generic-zip",PS_ZIP},{"generic-mo",PS_MO},
        {"generic-cd",PS_CD},{"generic-dvd",PS_DVD}
    };
    for(size_t i=0;i<sizeof(generics)/sizeof(*generics);i++)
        if(!strcmp(base,generics[i].name))
            return ps_defaults(c,generics[i].kind,RATE);
    return ps_profile_config(c,base,RATE);
}
static const char *default_base_for_device(const char *dev)
{
    if(!dev||!dev[0]) return "seagate-st3120a";
    if(!strcmp(dev,"st506")) return "seagate-st225";
    if(!strcmp(dev,"floppy35")) return "epson-sd800";
    if(!strcmp(dev,"floppy525")) return "epson-sd700";
    if(!strcmp(dev,"cd")) return "generic-cd";
    if(!strcmp(dev,"dvd")) return "generic-dvd";
    if(!strcmp(dev,"zip")||!strcmp(dev,"jaz")) return "generic-zip";
    if(!strcmp(dev,"mo")) return "generic-mo";
    return "seagate-st3120a";
}
static void le(FILE *f,uint32_t v,int n) { while(n--){ fputc(v&255,f); v>>=8; } }
static int render(const Ramp *r,const char *base, FILE *wav,FILE *csv)
{
    ps_config c;
    if(!resolve_base(&c,base)) return 0;
    const int is_optical=c.kind>=PS_CD;
    const double base_optical_rpm=c.nominal_rpm;
    c.fidelity=PS_DETAILED;
    if(!is_optical) c.nominal_rpm=r->rpm;
    /* A recording identifies acceleration, not torque and inertia
     * separately. Hold the base current/torque budget fixed. Estimate
     * the largest feasible effective inertia with 25% reserved for
     * drag and commutation. Average over 150 ms to avoid fitting spikes.
     * A labeled disk-pack inertia is a lower bound (hub omitted). */
    if(!r->down && !is_optical) {
        double accel=0;
        const double window=fmin(.15,r->duration);
        for(double t=0;t+window<=r->duration;t+=.01)
            accel=fmax(accel,(sample(r,t+window)-sample(r,t))/window);
        preview_inertia(&c,accel,0);
    }
    if(!is_optical) c.inertia=fmax(c.inertia,r->inertia);
    printf("Preview base %s, effective inertia %.6g kg m^2\n",base,c.inertia);
    if(r->pairs>=1 && r->pairs<=32) c.pole_pairs=r->pairs;
    if(r->exposure==1) c.motor_exposure=.06;
    else if(r->exposure==2) c.motor_exposure=.7;
    else if(r->exposure==3) c.motor_exposure=.45;
    else if(r->exposure==4) c.motor_exposure=.35;
    if(r->inner>=1 && r->inner<=120 && r->outer>r->inner+.01 && r->outer<=200) {
        c.inner_mm=r->inner; c.outer_mm=r->outer;
    }
    ps_drive *d=ps_create(&c);
    if(!d) return 0;
    if(is_optical) ps_optical_speed(d,fmax(.5,fmin(64.,r->rpm/base_optical_rpm)));
    double tau=preview_tau(&c);
    double pos=c.kind>=PS_MO?c.inner_mm:c.outer_mm;
    int blocks=(int)ceil(1000*r->duration)+850;
    int size=blocks*STEP*2;
    fputs("RIFF",wav);le(wav,36+size,4);fputs("WAVEfmt ",wav);le(wav,16,4);
    le(wav,1,2);le(wav,1,2);le(wav,RATE,4);le(wav,2*RATE,4);le(wav,2,2);le(wav,16,2);
    fputs("data",wav);le(wav,size,4);
    fputs("second,curve_rpm,command_rpm,actual_rpm,simulated_current_A\n",csv);
    if(r->down) {
        ps_access(d,0,PS_IDLE,1);
        for(int i=0;i<60;i++) {
            ps_state state;
            ps_render(d,NULL,RATE/4);
            ps_get_state(d,&state);
            if(state.rpm>.5*c.nominal_rpm && fabs(state.rpm-state.target_rpm)<.01*fmax(60.,state.target_rpm)) break;
        }
    }
    for(int i=0;i<blocks;i++) {
        const double t=.001*i,ref=sample(r,t),ahead=sample(r,t+tau);
        ps_state st; ps_get_state(d,&st);
        double cmd_rpm=0;
        if(is_optical) {
            double sp=t>=r->duration?(!r->down?1.:0.):ref;
            if(sp>.02) {
                ps_optical_speed(d,fmax(.5,fmin(64.,sp*r->rpm/base_optical_rpm)));
                cmd_rpm=base_optical_rpm;
            }
        } else {
            /* Phase lead compensates governor lag. Limit the requested speed,
             * never overwrite motor state. Coast previews are speed-controlled. */
            double demand=preview_demand(ref,ahead,st.rpm/r->rpm);
            if(t>=r->duration) demand=!r->down;
            cmd_rpm=fmax(0,fmin(20000,r->rpm*demand));
        }
        ps_command cmd={cmd_rpm,pos,PS_IDLE,0};
        if(!ps_command_set(d,&cmd)) {ps_destroy(d);return 0;}
        float y[STEP];
        ps_render(d,y,STEP);
        fprintf(csv,"%.3f,%.4f,%.4f,%.4f,%.7f\n",t,ref*r->rpm,cmd.rpm,st.rpm,st.current);
        for(int j=0;j<STEP;j++) {
            double gain=fmin(1, (blocks-i-j/(double)STEP)/25.);
            if(r->down) gain=fmin(gain,(i+j/(double)STEP)/25.);
            le(wav,(uint16_t)lround(31000*tanh(6*gain*y[j])),2);
        }
    }
    ps_destroy(d);
    return !ferror(csv) && !ferror(wav);
}
int wmain(int argc,wchar_t **argv)
{
    if(argc<2 || wcslen(argv[1])>3950) {
        fputs("Usage: preview.exe file.profile [curve ID] [base profile, e.g. seagate-st3120a, epson-sd800, generic-zip, generic-cd]\n",stderr);
        return 2;
    }
    int id=argc>2?(int)wcstol(argv[2],NULL,10):1;
    Ramp r={0};
    FILE *f=_wfopen(argv[1],L"rt");
    int ok=f && load(f,id,&r);
    if(f) fclose(f);
    if(!ok) { fputs("Select an exported ramp with at least two valid points and a duration up to 600 s.\n",stderr);return 1; }
    char base[128];
    if(argc>3) {
        if(wcstombs(base,argv[3],sizeof(base))>=sizeof(base)) return 2;
    } else {
        snprintf(base,sizeof(base),"%s",default_base_for_device(r.device));
    }
    wchar_t path[4096];
    swprintf(path,4096,L"%ls.%d.preview.wav",argv[1],id);
    FILE *wav=_wfopen(path,L"wb");
    swprintf(path,4096,L"%ls.%d.preview.csv",argv[1],id);
    FILE *csv=_wfopen(path,L"wb");
    ok=csv && wav && render(&r,base,wav,csv);
    if(wav && fclose(wav)) ok=0;
    if(csv && fclose(csv)) ok=0;
    if(!ok) {fputs("Check the drive base profile, geometry and output folder.\n",stderr);return 1;}
    printf("Rendered %s (%s), %.3f seconds, %d knots. See the adjacent preview WAV and CSV.\n",
           r.down?"spindown":"spinup",base,r.duration,r.count);
    return 0;
}
