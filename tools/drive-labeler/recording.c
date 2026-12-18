/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <windows.h>
#include <mmsystem.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "recording.h"
#define TAU 6.283185307179586
Wave wav;
static int fft_n=4096;
static double clamp(double a,double lo,double hi){return a<lo?lo:a>hi?hi:a;}
static int max_i(int a,int b){return a>b?a:b;}
static int min_i(int a,int b){return a<b?a:b;}
static unsigned le16(const unsigned char *p){return p[0]+256u*p[1];}
static unsigned le32(const unsigned char *p){return le16(p)+(le16(p+2)<<16);}
static int read_wave(const wchar_t *path,Wave *out){
    FILE *f=_wfopen(path,L"rb");
    if(!f)return 0;
    int success=0;
    unsigned char head[40],bytes[65536];
    unsigned fmt=0,ch=0,rate=0,bits=0,align=0,n=0;
    long long offset=0;
    if(fread(head,1,12,f)!=12||memcmp(head,"RIFF",4)||memcmp(head+8,"WAVE",4))goto done;
    while(fread(head,1,8,f)==8){
        unsigned size=le32(head+4);
        long long start=_ftelli64(f);
        if(!memcmp(head,"fmt ",4)){
            size_t k=size>40?40:size;
            if(k<16||fread(head,1,k,f)!=k)goto done;
            fmt=le16(head); ch=le16(head+2); rate=le32(head+4);
            align=le16(head+12); bits=le16(head+14);
            if(fmt==65534&&k>=40)fmt=le16(head+24);
        }else if(!memcmp(head,"data",4)){
            offset=start; n=size;
        }
        if(n&&fmt)break;
        if(_fseeki64(f,start+size+(size&1),SEEK_SET))goto done;
    }
    if(!ch||ch>32||rate<4000||rate>384000||!n||
       !((fmt==1&&(bits==8||bits==16||bits==24||bits==32))||
         (fmt==3&&(bits==32||bits==64)))||align!=ch*(bits/8)||n%align||
       _fseeki64(f,0,SEEK_END)||_ftelli64(f)<offset+n||
       _fseeki64(f,offset,SEEK_SET))goto done;
    long long frames=n/align;
    if((uint64_t)frames>SIZE_MAX/sizeof(float))goto done;
    float *mono=malloc((size_t)frames*sizeof(float));
    if(!mono)goto done;
    for(long long i=0;i<frames;){
        unsigned count=(unsigned)fmin((double)(frames-i),sizeof(bytes)/align);
        if(fread(bytes,align,count,f)!=count){free(mono);goto done;}
        const unsigned char *p=bytes;
        for(unsigned j=0;j<count;j++){
            double sum=0;
            for(unsigned k=0;k<ch;k++,p+=bits/8){
                double a;
                if(fmt==3&&bits==32){float b;memcpy(&b,p,4);a=b;}
                else if(fmt==3)memcpy(&a,p,8);
                else if(bits==8)a=(p[0]-128)/128.;
                else if(bits==16)a=(int16_t)le16(p)/32768.;
                else if(bits==24)a=(int32_t)((le16(p)<<8)|((unsigned)p[2]<<24))/2147483648.;
                else a=(int32_t)le32(p)/2147483648.;
                if(isfinite(a))sum+=clamp(a,-1,1);
            }
            mono[i++]=(float)(sum/ch);
        }
    }
    *out=(Wave){mono,(int)rate,frames};success=1;
done:
    fclose(f);return success;
}

static float spectrum[8192],window[8192],costab[4096],sintab[4096];
static void fft_at(double t){
    static int prepared;
    static float real[8192],imag[8192];
    int n=fft_n;
    if(prepared!=n){
        for(int i=0;i<n;i++)window[i]=(float)(.5-.5*cos(TAU*i/n));
        for(int i=0;i<n/2;i++){costab[i]=(float)cos(TAU*i/n);sintab[i]=(float)-sin(TAU*i/n);}
        prepared=n;
    }
    long long base=llround(t*wav.rate)-n/2;
    for(int i=0,j=0;i<n;i++){
        long long k=base+i;
        real[j]=k>=0&&k<wav.frames?wav.mono[k]*window[i]:0;imag[j]=0;
        int b=n/2;
        while(j&b){j^=b;b>>=1;}
        j|=b;
    }
    for(int len=2;len<=n;len*=2){
        int half=len/2;
        for(int k=0;k<n;k+=len)for(int j=0;j<half;j++){
            int a=k+j,b=a+half,c=j*(n/len);
            float x=costab[c]*real[b]-sintab[c]*imag[b],y=costab[c]*imag[b]+sintab[c]*real[b];
            real[b]=real[a]-x;real[a]+=x;imag[b]=imag[a]-y;imag[a]+=y;
        }
    }
    for(int i=0;i<=n/2;i++)spectrum[i]=(real[i]*real[i]+imag[i]*imag[i])*16.f/(n*n);
}
double recording_peak(double t,double hz){
    if(!wav.mono)return hz;
    fft_at(t);
    double bin=(double)wav.rate/fft_n;
    int target=(int)round(hz/bin),k=max_i(1,min_i(fft_n/2-1,target));
    int range=max_i(2,(int)(25/bin));
    for(int i=max_i(1,target-range);i<=min_i(target+range,fft_n/2-1);i++)
        if(spectrum[i]>spectrum[k])k=i;
    if(spectrum[k]<1e-12)return hz;
    double a=log(spectrum[k-1]+1e-24),b=log(spectrum[k]+1e-24),c=log(spectrum[k+1]+1e-24);
    return bin*(k+(a+c<2*b?clamp(.5*(a-c)/(a+c-2*b),-.5,.5):0));
}

static HWAVEOUT player;
static WAVEHDR header;
static double play_begin,play_end,play_pos;
static int play_rate;

void recording_stop(void){
    if(player){
        waveOutReset(player);
        waveOutUnprepareHeader(player,&header,sizeof(header));
        waveOutClose(player);player=NULL;
        free(header.lpData);memset(&header,0,sizeof(header));
    }
}
int recording_play(double a,double b){
    if(!wav.mono)return 0;
    recording_stop();
    long long i0=llround(a*wav.rate),n=llround(b*wav.rate)-i0;
    if(n<=0||i0<0||i0+n>wav.frames||n>0x7fffffff)return 0;
    return recording_play_mono(wav.mono+i0,wav.rate,n,a);
}
int recording_play_mono(const float *samples,int rate,long long count,double start){
    if(!samples||rate<=0||count<=0||count>0x7fffffff)return 0;
    recording_stop();
    play_rate=rate;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,rate,2*rate,2,16,0};
    if(waveOutOpen(&player,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
        player=NULL;return 0;
    }
    header.dwBufferLength=(DWORD)(count*2);header.lpData=malloc((size_t)count*2);
    if(!header.lpData){recording_stop();return 0;}
    for(long long i=0;i<count;i++)((int16_t*)header.lpData)[i]=(int16_t)(clamp(samples[i],-1,1)*32767);
    if(waveOutPrepareHeader(player,&header,sizeof(header))||waveOutWrite(player,&header,sizeof(header))){
        recording_stop();return 0;
    }
    play_pos=play_begin=start;play_end=start+(double)count/rate;return 1;
}
double recording_position(int loop){
    if(!player)return -1;
    if(header.dwFlags&WHDR_DONE){
        if(!loop||waveOutWrite(player,&header,sizeof(header))){ recording_stop(); return -1; }
        return play_begin;
    }
    MMTIME pos={0};pos.wType=TIME_SAMPLES;
    if(!waveOutGetPosition(player,&pos,sizeof(pos))){
        double t=pos.wType==TIME_SAMPLES?(double)pos.u.sample/play_rate:pos.wType==TIME_BYTES?(double)pos.u.cb/(2*play_rate):pos.u.ms*.001;
        play_pos=play_begin+fmod(t,play_end-play_begin);
    }
    return play_pos;
}
void recording_close(void){
    recording_stop();free(wav.mono);memset(&wav,0,sizeof(wav));
}
int recording_open(const wchar_t *path){
    Wave w;
    if(!read_wave(path,&w))return 0;
    recording_close();wav=w;return 1;
}
const float *recording_spectrum(double t,int bins){
    if(!wav.mono || bins<1024 || bins>8192 || (bins&(bins-1)))return NULL;
    fft_n=bins;fft_at(t);return spectrum;
}
