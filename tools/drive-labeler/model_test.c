/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "model.h"
#include "voice_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(e) do { if(!(e)) {fprintf(stderr,"line %d: %s\n",__LINE__,#e); return 1;} } while(0)
static int find(const Project *p,const char *type)
{
    for(int i=0;i<p->count;i++) if(!strcmp(p->labels[i].type,type)) return i;
    return -1;
}
static Project p,q;
static char text[256];
int main(void)
{
    enum { R=48000, N=R*5 };
    static float x[N];
    double phase=0;
    for(int k=0;k<N;k++) {
        double t=(double)k/R;
        double hz= t<2 ? 600*t : t<3 ? 1200 : 600*(5-t);
        phase+=6.28318530718*hz/R;
        x[k]=(float)(.45*sin(phase)+.014*sin(k*.067));
    }
    model_init(&p); p.order=20; p.heads=3; p.actuator=2; p.form_factor=3.5;
    p.labels[p.count++]=(Label){"spinup",0,2,0,0,0};
    p.labels[p.count++]=(Label){"steady",2,3,0,0,0};
    p.labels[p.count++]=(Label){"spindown",3,5,0,0,0};
    p.labels[p.count++]=(Label){"point",.5,.5,300,0,0};
    p.labels[p.count++]=(Label){"point",1,1,1200,40,0};
    p.labels[p.count++]=(Label){"point",1.5,1.5,900,20,0};
    p.labels[p.count++]=(Label){"mode",1.3,1.35,810,20,0};
    p.labels[p.count++]=(Label){"seek",2.4,2.403,0,1,0};
    p.labels[p.count++]=(Label){"seek",2.7,2.725,1,1024,0};
    p.labels[p.count++]=(Label){"track0",2.13,2.17,0,0,0};
    p.labels[p.count++]=(Label){"headbang",2.18,2.23,0,0,0};
    p.labels[p.count++]=(Label){"selftest",2.1,2.9,0,0,0};
    p.labels[p.count++]=(Label){"ignore",1.10,1.28,0,0,0};
    CHECK(fabs(model_curve(&p,.75)-450)<1e-8 && model_curve(&p,2.2)<0);
    q=p;
    for(int i=0;i<p.count;i++) if(i!=0 && i!=2) {
        CHECK(!model_trace_range(&p,i,x,R,N,text,sizeof(text)));
        CHECK(!memcmp(&p,&q,sizeof(p)));
    }
    for(int pass=0;pass<2;pass++) {
        int idx=find(&p,pass?"spindown":"spinup");
        CHECK(model_trace_range(&p,idx,x,R,N,text,sizeof(text)));
        int n=0; double err=0;
        for(int i=0;i<p.count;i++) {
            Label a=p.labels[i];
            if(strcmp(a.type,"trace")) continue;
            CHECK(a.start<2 || a.start>3);
            CHECK(a.start<1.10 || a.start>1.28);
            if(!pass) CHECK(a.start<2);
            if((a.start>3)==pass) {
                n++; err+=fabs(a.value-600*(pass?5-a.start:a.start));
            }
        }
        CHECK(n>20 && err/n<5);
        printf("%s %d points, mean error %.3f Hz\n",pass?"down":"up",n,err/n);
    }
    for(int i=0;i<q.count;i++) {
        int matched=0;
        for(int j=0;j<p.count;j++) if(!memcmp(q.labels+i,p.labels+j,sizeof(Label))) matched++;
        CHECK(matched==1);
    }
    CHECK(model_save("test-drive.labels",&p));
    CHECK(model_load("test-drive.labels",&q));
    CHECK(model_export("test-drive-a.profile",&p,x,R,N,text,sizeof(text)));
    CHECK(model_export("test-drive-b.profile",&q,x,R,N,text,sizeof(text)));
    FILE *a=fopen("test-drive-a.profile","rb"),*b=fopen("test-drive-b.profile","rb");
    CHECK(a && b);
    int ch;
    do { ch=fgetc(a); CHECK(ch==fgetc(b)); } while(ch!=EOF);
    fclose(a); fclose(b);
    q=p; q.labels[0].start=-1;
    CHECK(!model_export("bad.profile",&q,x,R,N,text,sizeof(text)));
    CHECK(!model_load("test-drive-a.profile",&p));
    model_init(&p);
    p.labels[p.count++]=(Label){"spinup",0,2,0,0,0};
    p.labels[p.count++]=(Label){"point",0,0,0,0,0};
    p.labels[p.count++]=(Label){"trace",.5,.5,800,24,0};
    p.labels[p.count++]=(Label){"point",1,1,600,0,0};
    p.labels[p.count++]=(Label){"point",2,2,900,0,0};
    CHECK(fabs(model_curve(&p,.5)-400)<1e-8);
    p.labels[2].smooth=50;
    CHECK(fabs(model_curve(&p,.5)-350)<1e-8);
    CHECK(p.labels[2].value==800 && model_curve(&p,1)==600);
    p.labels[2].smooth=p.labels[3].smooth=100;
    CHECK(fabs(model_curve(&p,.5)-225)<1e-8);
    CHECK(fabs(model_curve(&p,1)-450)<1e-8);
    p.labels[p.count++]=(Label){"spindown",2.3,4,0,0,0};
    p.labels[p.count++]=(Label){"trace",2.3,2.3,700,0,100};
    p.labels[p.count++]=(Label){"trace",4,4,0,0,100};
    p.labels[4].smooth=100;
    CHECK(model_curve(&p,2)==900 && model_curve(&p,2.3)==700);
    CHECK(model_curve(&p,2.2)<0);
    CHECK(model_save("smoothed.labels",&p) && model_load("smoothed.labels",&q));
    CHECK(q.labels[2].smooth==100 && q.labels[2].value==800);
    CHECK(model_export("smoothed.profile",&q,x,R,N,text,sizeof(text)));
    q.labels[2].smooth=101;
    CHECK(!model_save("bad.labels",&q));

    /* Multi-device types: Floppy, CD/DVD, Iomega Zip/Jaz, MO, Removable, Tape. */
    for(int dk=0;dk<DL_KIND_COUNT;dk++) {
        CHECK(model_kind_from_id(model_kind_id(dk))==dk);
        CHECK(model_kind_title(dk)!=NULL && model_kind_default_voice(dk)!=NULL);
        model_init(&p);
        model_apply_kind(&p,dk);
        CHECK(p.kind==dk);
        p.labels[p.count++]=(Label){"insert",0.1,0.5,0,0,0};
        p.labels[p.count++]=(Label){"click",1.0,1.05,0,0,0};
        p.labels[p.count++]=(Label){"eject",2.0,2.4,0,0,0};
        CHECK(model_save("device-kind.labels",&p));
        CHECK(model_load("device-kind.labels",&q));
        CHECK(q.kind==dk && q.speed_mode==p.speed_mode && q.actuator==p.actuator && q.exposure==p.exposure);
    }
    /* Iomega Zip with cartridge insert, head load, click, read and eject. */
    model_init(&p);
    model_apply_kind(&p,DL_ZIP);
    strcpy(p.name,"Iomega Zip 100");
    p.labels[p.count++]=(Label){"insert",0.1,0.45,0,0,0};
    p.labels[p.count++]=(Label){"headload",0.5,0.65,0,0,0};
    p.labels[p.count++]=(Label){"read",1.0,2.0,100,0,0};
    p.labels[p.count++]=(Label){"click",2.2,2.28,0,0,0};
    p.labels[p.count++]=(Label){"eject",3.0,3.5,0,0,0};
    CHECK(model_save("zip.labels",&p) && model_load("zip.labels",&q));
    CHECK(q.kind==DL_ZIP && q.rpm==2941 && q.count==5);
    CHECK(model_export("zip.profile",&q,x,R,N,text,sizeof(text)));

    /* Purely mechanical optical tray recording with zero RPM / no ramps. */
    model_init(&p);
    model_apply_kind(&p,DL_DVD);
    p.rpm=0; p.order=0;
    p.labels[p.count++]=(Label){"tray_open",0.1,1.3,0,0,0};
    p.labels[p.count++]=(Label){"tray_close",2.0,3.2,1,0,0};
    p.labels[p.count++]=(Label){"clamp",3.2,3.4,0,0,0};
    p.labels[p.count++]=(Label){"focus",3.5,4.1,0,0,0};
    CHECK(model_save("dvd-tray.labels",&p) && model_load("dvd-tray.labels",&q));
    CHECK(q.kind==DL_DVD && q.speed_mode==SPEED_CLV && q.rpm==0);
    CHECK(model_export("dvd-tray.profile",&q,x,R,N,text,sizeof(text)));

    /* Floppy 3.5" step burst + recalibrate. */
    model_init(&p);
    model_apply_kind(&p,DL_FLOPPY_35);
    p.labels[p.count++]=(Label){"track0",0.2,0.5,0,0,0};
    p.labels[p.count++]=(Label){"step",1.0,1.2,12,3,0};
    CHECK(model_save("floppy.labels",&p) && model_load("floppy.labels",&q));
    CHECK(q.kind==DL_FLOPPY_35 && q.cylinders==80);
    CHECK(model_export("floppy.profile",&q,x,R,N,text,sizeof(text)));

    puts("Smoothing, harmonic conversion, pins, ramp isolation and persistence passed.");
    puts("Scoped tracing, manual edits, exclusions, field validation and repeatable export passed.");
    /* WAV-less synthetic profile export (x == NULL) and trace rejection. */
    model_init(&p);
    model_apply_kind(&p,DL_ZIP);
    strcpy(p.name,"Synthetic Zip 250");
    p.labels[p.count++]=(Label){"spinup",0.0,1.5,0,0,0};
    p.labels[p.count++]=(Label){"point",0.0,0.0,0,0,0};
    p.labels[p.count++]=(Label){"point",1.5,1.5,p.rpm*p.order/60.0,0,0};
    p.labels[p.count++]=(Label){"seek",2.0,2.03,0,1200,0};
    CHECK(!model_trace_range(&p,0,NULL,48000,48000*5,text,sizeof(text)));
    CHECK(model_export("synthetic-zip.profile",&p,NULL,48000,48000*5,text,sizeof(text)));
    CHECK(model_save("synthetic-zip.labels",&p) && model_load("synthetic-zip.labels",&q));
    CHECK(q.kind==DL_ZIP && q.count==4);

    puts("Multi-device presets (HDD, ST-506, Floppy, CD/DVD, Zip/Jaz, MO, Removable, Tape) passed.");
    puts("WAV-less synthetic profile creation and export passed.");

    /* Custom voice profile validation, persistence (.voice) and C snippet export. */
    VoiceProfile vp, vp2;
    memset(&vp,0,sizeof(vp));
    strcpy(vp.id,"custom-zip-250");
    vp.config.kind=PS_ZIP;
    vp.config.sample_rate=48000;
    vp.config.seed=1;
    vp.config.fidelity=PS_DETAILED;
    vp.config.nominal_rpm=2941;
    vp.config.inertia=3.2e-5;
    vp.config.voltage=5.0;
    vp.config.max_current=0.9;
    vp.config.max_velocity=220.0;
    vp.config.winding_r=3.2;
    vp.config.winding_l=0.0008;
    vp.config.torque_constant=0.014;
    vp.config.supply_r=0.2;
    vp.config.inner_mm=16.0;
    vp.config.outer_mm=44.0;
    vp.config.track_pitch_mm=0.012;
    vp.config.pole_pairs=6;
    vp.config.mounting=0.42;
    vp.config.wear=0.15;
    vp.config.imbalance=0.08;
    vp.config.motor_exposure=0.45;
    vp.config.wind_gain=0.65;
    vp.config.balls=7;
    vp.config.ball_ratio=0.16;
    vp.config.contact_angle=0.25;
    vp.voice.kind=PS_ZIP;
    vp.voice.rpm=2941;
    vp.voice.finish_mm=0.015;
    vp.voice.finish_gain=0.018;
    for(int i=0;i<12;i++){
        vp.voice.hz[i]=180.0*(i+1);
        vp.voice.weight[i]=(i&1)?-0.6:0.8;
        vp.voice.decay_ms[i]=15.0-0.8*i;
    }
    for(int i=0;i<6;i++){
        vp.voice.order[i]=i+1;
        vp.voice.level[i]=0.2/(i+1);
    }
    vp.voice.motor=1.1; vp.voice.surface=0.9; vp.voice.step=1.2; vp.voice.slide=0.75;
    vp.voice.soft_carriage=1; vp.voice.quick_tray=1;
    CHECK(voice_profile_valid(&vp));
    CHECK(voice_profile_save("custom-zip.voice",&vp));
    CHECK(voice_profile_load("custom-zip.voice",&vp2));
    CHECK(!strcmp(vp.id,vp2.id) && vp2.config.kind==PS_ZIP && vp2.config.balls==7);
    CHECK(fabs(vp2.config.nominal_rpm-2941)<1e-9 && fabs(vp2.voice.hz[5]-1080)<1e-9);
    CHECK(fabs(vp2.voice.order[3]-4)<1e-9 && vp2.voice.soft_carriage==1 && vp2.voice.quick_tray==1);
    char cbuf[4096];
    CHECK(voice_profile_format_c(&vp2,cbuf,sizeof(cbuf)));
    CHECK(strstr(cbuf,"custom-zip-250")!=NULL && strstr(cbuf,"PS_ZIP")!=NULL);
    vp2.voice.hz[0]=5.0; /* below 20 Hz engine floor */
    CHECK(!voice_profile_valid(&vp2));
    CHECK(!voice_profile_save("bad.voice",&vp2));
    puts("Custom voice profile validation, .voice persistence and C snippet export passed.");
    return 0;
}
