/* SPDX-License-Identifier: GPL-2.0-or-later
 * One native drive per viewer. HTTP is a local transport only. No generic
 * file server, remote resources, process control or writable endpoints. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "physical_storage.h"
#include "physical_media.h"

enum { RATE=48000, MAX_MS=120, FIELDS=24 };
enum { ADVANCE, RESET, POWER_ON, POWER_OFF, SEEK, SWEEP, CYCLE, HOLD };
typedef struct {
    ps_drive *d;
    ps_medium *medium;
    unsigned encoding;
    ps_config c;
    int media, power, sweep, cycle, next, queued, gate, speed;
    double target;
    double cage_rev, ball_rev, cage_prev, ball_prev;
    unsigned quiet;
} Bench;
static Bench b;
static const unsigned kinds[]={0,1,2,3,4,5,6,6,6,7,7,7,7};
static char profiles[16384];
static void inventory(void) {
    size_t n=0;
    for(unsigned i=1;ps_profile_name(i);++i){
        ps_config c;
        const char *name=ps_profile_name(i);
        if(!ps_profile_config(&c,name,RATE)) continue;
        int len=snprintf(profiles+n,sizeof profiles-n,"%u %u %s %.0f %u %.6f %.6f %u\n",
                        i,c.kind,name,c.nominal_rpm,c.balls,c.ball_ratio,c.contact_angle,ps_media_encoding(&c));
        if(len<=0 || (size_t)len>=sizeof profiles-n) break;
        n+=len;
    }
}
static int reset_bench(unsigned media,unsigned profile,unsigned detail) {
    if(media>=sizeof kinds/sizeof kinds[0] || profile>1024 || detail>1) return 0;
    ps_config c;
    const char *name=profile ? ps_profile_name(profile) : NULL;
    if(profile ? !name || !ps_profile_config(&c,name,RATE) : !ps_defaults(&c,kinds[media],RATE)) return 0;
    if(c.kind!=kinds[media]) return 0;
    c.fidelity=detail;
    ps_drive *d=ps_create(&c);
    if(!d)return 0;
    const char *rom=ps_mfm_rom_name(d);
    if(rom){
        char path[4096]; unsigned char bytes[8192];
        const char *folder=getenv("86BOX_STORAGE_ROMS");
        if(!folder || !*folder) folder="roms/hdd/st506";
        int n=snprintf(path,sizeof path,"%s/%s",folder,rom);
        FILE *f=n>=0 && (size_t)n<sizeof path ? fopen(path,"rb") : NULL;
        if(f){
            size_t count=fread(bytes,1,sizeof bytes,f);fclose(f);
            if(!ps_mfm_load(d,bytes,(uint32_t)count)){ps_destroy(d);return 0;}
        }
    }
    ps_mfm_state m;
    if(ps_get_mfm(d,&m)&&m.cylinders) ps_mfm_rest(d,m.cylinders-1);
    ps_media_destroy(b.medium);
    if(b.d)ps_destroy(b.d);
    memset(&b,0,sizeof b);
    b.d=d;b.c=c;b.media=media;
    return 1;
}
static void access_drive(double pos,int gate) {
    if(b.media==6||b.media==9) if(gate==PS_WRITE)gate=PS_READ;
    if(b.c.kind>=PS_CD) ps_optical_speed(b.d,b.speed);
    if(b.c.kind<=PS_FLOPPY_525 && b.power){
        unsigned track=(unsigned)lround(pos*(b.c.outer_mm-b.c.inner_mm)/b.c.track_pitch_mm);
        if(track>0||pos==0) ps_floppy_seek(b.d,track,12000,0);
    }
    ps_access(b.d,pos,gate,b.power);
}
static int command(unsigned action,unsigned media,unsigned profile,unsigned detail,unsigned pos,unsigned speed,unsigned gate){
    if(action>HOLD||speed<1||speed>32||pos>1000||gate>2)return 0;
    if(action==RESET||action==CYCLE){
        if(!reset_bench(media,profile,detail))return 0;
    }
    if(!b.d)return 0;
    if(action==ADVANCE)return 1;
    b.sweep=b.cycle=b.queued=b.quiet=b.next=0;
    b.speed=speed;b.gate=gate;
    if(action==RESET||action==HOLD)return 1;
    if(action==POWER_OFF){
        ps_state s;
        ps_get_state(b.d,&s);
        ps_command off={0,fmin(b.c.outer_mm,fmax(b.c.inner_mm,s.radius)),PS_IDLE,0};
        b.power=0;
        return ps_command_set(b.d,&off);
    }
    if(!b.power){
        b.power=1;
        access_drive(0,PS_IDLE);
    }
    if(action==CYCLE)b.cycle=1;
    if(action==SWEEP)b.sweep=1;
    if(action==SEEK){b.queued=1;b.target=pos*.001;}
    return 1;
}
/* Schedule against the actual dwell time in lock, not a spin-up timer. */
static void sequence(ps_state *s) {
    static const double targets[]={1,0,.91,.09,.8,.2,.7,.3,.6,.4,.5,0};
    if(!b.power||!(b.queued||b.cycle||b.sweep))return;
    if(s->seek_busy||!s->locked || ((b.c.kind==PS_HDD||b.c.kind==PS_ST506) &&
       (ps_hdd_lines(b.d)&(PS_HDD_READY|PS_HDD_SEEK_COMPLETE))!=(PS_HDD_READY|PS_HDD_SEEK_COMPLETE))){
        b.quiet=0;return;
    }
    ++b.quiet;
    if(b.queued){
        access_drive(b.target,b.gate); b.queued=0;
    }else if(b.cycle && b.c.kind==PS_ST506) {
        if(b.quiet<=2200)return;
        command(POWER_OFF,0,0,0,0,b.speed,0);
    }else{
        if(b.quiet<=(b.sweep?265:650))return;
        if(b.sweep){
            access_drive(targets[b.next],b.gate);
            b.next=(b.next+1)%12;
        }else if(b.next<4){
            const double moves[]={1,0,.7,0};
            access_drive(moves[b.next++],PS_READ);
        }else command(POWER_OFF,0,0,0,0,b.speed,0);
    }
    b.quiet=0;
}
static void snapshot(float *p,const ps_state *s) {
    /* Unwrap once per ms. Even the faster ST-225 ball spins less than
     * 0.2 turns per tick. Keep sixty turns for the optional 1:60 view. */
    if(b.c.balls){
        if(s->ball_turn<b.ball_prev-.5)b.ball_rev=fmod(b.ball_rev+1,60);
        if(s->cage_turn<b.cage_prev-.5)b.cage_rev=fmod(b.cage_rev+1,60);
        b.ball_prev=s->ball_turn;b.cage_prev=s->cage_turn;
    }
    ps_mfm_state m={0};ps_optical_state o={0};
    int mfm=ps_get_mfm(b.d,&m);
    if(b.c.kind>=PS_CD)ps_get_optical(b.d,&o);
    unsigned flags=(b.power?1:0)|(s->locked?2:0)|(s->seek_busy?4:0)|
        (s->read_gate?8:0)|(s->write_gate?16:0)|(s->track_zero?32:0)|
        (o.focus_locked?256:0)|(o.tracking_locked?512:0)|
        (b.cycle?1024:0)|(b.sweep?2048:0)|(b.queued?4096:0);
    if(b.c.kind==PS_HDD||b.c.kind==PS_ST506){
        uint32_t lines=ps_hdd_lines(b.d);
        if(lines&PS_HDD_READY)flags|=64;
        if(lines&PS_HDD_SEEK_COMPLETE)flags|=128;
    }
    float values[FIELDS]={s->phase,s->rpm,s->radius,s->current*1000,s->revolutions,
        flags,s->velocity,s->actuator_current*1000,s->target_rpm,s->winding_c,
        mfm?m.cylinder:(b.c.outer_mm-s->radius)/b.c.track_pitch_mm,
        mfm?m.rom_steps:s->steps,m.host_steps,mfm?m.source:-1.,
        o.focus_um,o.tracking_um,o.focus_a*1000,o.tracking_a*1000,o.speed_stage,
        b.cage_rev+s->cage_turn,b.ball_rev+s->ball_turn,s->bearing_force,s->torque*1000,s->frame/48};
    memcpy(p,values,sizeof values);
}
static float packet[(MAX_MS+1)*FIELDS+MAX_MS*48];
static int render(unsigned ms){
    ps_state s;
    ps_get_state(b.d,&s);
    float *pcm=packet+(ms+1)*FIELDS;
    for(unsigned i=0;i<ms;++i){
        sequence(&s);
        ps_get_state(b.d,&s);
        snapshot(packet+i*FIELDS,&s);
        ps_render(b.d,pcm+i*48,48);
        ps_get_state(b.d,&s);
    }
    snapshot(packet+ms*FIELDS,&s);
    return ((ms+1)*FIELDS+ms*48)*sizeof(float);
}
/* A disposable test track, isolated from guest data. Changing the read
 * conditions never re-records the test sector. */
enum { NSCOPE=768, META=12 };
static float traces[META+2*NSCOPE];
static int scope(unsigned fmt,unsigned record,unsigned ma,unsigned position,unsigned offset,unsigned gap,unsigned age){
    if(!b.d || !ps_media_encoding(&b.c) || (fmt!=PS_MFM && fmt!=PS_RLL27) ||
       (b.c.kind!=PS_ST506 && fmt!=ps_media_encoding(&b.c)) || record>1 ||
       ma>60 || position>1000 || offset>150 || gap>2000 || age>100)return 0;
    if(!b.medium || fmt!=b.encoding){
        if(!record)return 0;
        ps_medium *m=ps_media_create(&b.c,fmt,0,0,1);
        if(!m)return 0;
        ps_media_destroy(b.medium);b.medium=m;b.encoding=fmt;
    }
    ps_pass pass;
    if(!ps_media_pass(b.medium,&pass,NULL,position*.001))return 0;
    unsigned char data[512];
    if(record){
        uint32_t v=0x9ca51db7u;
        for(unsigned i=0;i<sizeof data;i++){
            v^=v<<13;v^=v>>17;v^=v<<5;data[i]=(uint8_t)v;
        }
        pass.write_ma=ma;
        if(ps_media_write(b.medium,0,data,&pass)!=PS_SECTOR_OK)return 0;
    }
    pass.offtrack=offset*.01;pass.spacing_um=gap*.001;pass.age_years=age;
    int ok=ps_media_read(b.medium,0,NULL,data,&pass);
    ps_recording r;
    if((ok!=PS_SECTOR_OK && ok!=PS_SECTOR_UNREADABLE) || !ps_media_report(b.medium,&r) ||
       !ps_media_scope(b.medium,r.payload_cell,.0625,NSCOPE,traces+META,traces+META+NSCOPE))return 0;
    float info[META]={ok,r.transitions,r.detected,r.rms_ma,r.peak_mv,r.precomp_ns,
                      r.clock_hz,r.radius_mm,r.shift_ns,r.lost,r.margin_mv,r.cells};
    memcpy(traces,info,sizeof info);
    return 1;
}
#include "local.inc"
