/* SPDX-License-Identifier: GPL-2.0-or-later
 * Drive Labeler. Native Win32 recording editor, no runtime beyond system DLLs.
 */
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <wchar.h>
#include "model.h"

#define PATH_CAP 4096
#define LEN(a) ((int)(sizeof(a)/sizeof((a)[0])))
#define TAU 6.283185307179586
static double clamp(double a,double lo,double hi){return a<lo?lo:a>hi?hi:a;}
static int max_i(int a,int b){return a>b?a:b;}
static int min_i(int a,int b){return a<b?a:b;}
static int utf8(const wchar_t *s,char *dst,int cap){
    return WideCharToMultiByte(CP_UTF8,0,s,-1,dst,cap,NULL,NULL);
}
static int wide(const char *s,wchar_t *dst,int cap){
    return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,-1,dst,cap);
}
static void suffix(wchar_t *buf,const wchar_t *path,const wchar_t *ext){
    wcsncpy(buf,path,PATH_CAP-16); buf[PATH_CAP-16]=0;
    wchar_t *dot=wcsrchr(buf,'.'),*slash=wcsrchr(buf,'\\'),*unix_slash=wcsrchr(buf,'/');
    if(dot&&(!slash||dot>slash)&&(!unix_slash||dot>unix_slash))*dot=0;
    wcscat(buf,ext);
}
static const wchar_t *filename(const wchar_t *path){
    const wchar_t *p=wcsrchr(path,'\\');
    if(!p)p=wcsrchr(path,'/');
    return p?p+1:path;
}

/* RIFF/WAVE PCM 8, 16, 24 or 32 bit and floating point 32 or 64 bit. */
typedef struct {float *mono; int rate; long long frames;} Wave;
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

static Wave wav;
static double duration,lo,hi,sel_a,sel_b,hover_t=-1,hover_f=-1;
static int fft_n=4096,ceiling=1600,cache_dirty=1;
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
static double snap_peak(double t,double hz){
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

enum { OPEN=1, LOAD, SAVE, UNDO, REDO, TRACE, EXPORT, PLAY, LOOP, FIT, ZSEL, ZOUT, ZIN,
       FREQ, FFT, EVENTS, DRIVE, RANGES, TYPE, START, END, VALUE, AUX, ADD, APPLY, REMOVE,
       CLEAR, DRAW, NAME, RPM, ORDER, DIAM, PLAT, HEADS, CYLS, INNER, OUTER, MASS, COMMIT,
       DESIGN, ACTUATOR, TRANSMISSION, EXPOSURE, POLES, FORM, LAST };
static const char *types[]={"spinup","steady","point","mode","tone","seek","track0","headbang","selftest","spindown","noise","ignore","trace"};
static const wchar_t *titles[]={L"Spin-up",L"Steady speed",L"Curve point",L"Mode change",L"Tone",L"Seek",L"Track zero",L"Head bang",L"Startup test",L"Spin-down",L"Noise",L"Ignore",L"Traced point"};
static const wchar_t *fields[]={L"Model name",L"Rated RPM",L"Harmonic order",L"Media diameter (mm)",L"Platters",L"Heads",L"Cylinders",L"Inner radius (mm)",L"Outer radius (mm)",L"Media mass (g)"};
static const int ranges[]={400,800,1600,3200,6400,12000,24000};
static HWND win,ctl[LAST];
static HFONT regular,bold,small,mono;
static HBRUSH edit_brush;
static wchar_t wav_path[PATH_CAP],label_path[PATH_CAP],shot[PATH_CAP],status[512];
static Project project,history[32],scratch,fitted;
static int undo_n,redo_n,dirty,tab,current=-1,scroll,drag;
static int sort_index[LABEL_CAPACITY],sorted_n,points[LABEL_CAPACITY],point_n;
static int left=60,right,inspector,top=125,wave_end,spec_top,spec_end,list_top,rows,cw,ch;
static double drag_anchor,pan_start;
static int drag_x,drag_y,drawing,design,ranges_only,curve_dirty=1;
static int *curve_y;
static HBITMAP graph;
static COLORREF ink=RGB(223,234,242),sub=RGB(152,175,195),mint=RGB(93,232,193),
                edge=RGB(47,65,84),paper=RGB(13,21,32),panel=RGB(20,31,45),
                field=RGB(28,44,61),amber=RGB(255,199,92),blue=RGB(121,188,253);
static void repaint(void){InvalidateRect(win,NULL,FALSE);}
static void note(const wchar_t *s){wcsncpy(status,s,LEN(status)-1);repaint();}
static int idx_type(const Label *a){
    for(int i=0;i<LEN(types);i++)if(!strcmp(types[i],a->type))return i;
    return 0;
}
static int is_point(int type){return type==2||type==12;}
static COLORREF color(int type){
    if(is_point(type))return type==2?mint:RGB(137,194,228);
    if(type==3||type==4)return amber;
    if(type==5||type==6||type==7||type==8)return RGB(238,145,143);
    if(type==10||type==11)return sub;
    return mint;
}
static int x_time(double t){return left+(int)round(clamp((t-lo)/(hi-lo),-4,5)*(right-left));}
static double time_x(int x){return lo+(hi-lo)*clamp((double)(x-left)/(right-left),0,1);}
static double freq_y(int y){return ceiling*clamp((double)(spec_end-y)/(spec_end-spec_top),0,1);}
static int y_freq(double f){return spec_end-(int)round(clamp(f/ceiling,0,5)*(spec_end-spec_top));}
static void view(double a,double b){
    if(!wav.mono)return;
    double size=clamp(b-a,fmin(.018,duration),duration);
    lo=clamp(a,0,duration-size);hi=lo+size;
    cache_dirty=1;repaint();
}
static void zoom(double pivot,double mult){
    if(!wav.mono)return;
    view(pivot+(lo-pivot)*mult,pivot+(hi-pivot)*mult);
}
static int compare_index(const void *p,const void *q){
    int i=*(const int*)p,j=*(const int*)q;
    double d=project.labels[i].start-project.labels[j].start;
    return d<0?-1:d>0?1:i-j;
}
static void index_labels(void){
    sorted_n=project.count;
    for(int i=0;i<sorted_n;i++)sort_index[i]=i;
    qsort(sort_index,sorted_n,sizeof(int),compare_index);
    point_n=0;curve_dirty=1;
    int n=0;
    for(int i=0;i<sorted_n;i++){
        int id=sort_index[i];
        if(is_point(idx_type(&project.labels[id]))){
            points[point_n++]=id;
            if(ranges_only)continue;
        }
        sort_index[n++]=id;
    }
    sorted_n=n;
    scroll=max_i(0,min_i(scroll,sorted_n-rows));
}
static void checkpoint(void){
    if(undo_n==LEN(history)){memmove(history,history+1,sizeof(history)-sizeof(Project));undo_n--;}
    history[undo_n++]=project;redo_n=0;
}
static void restore(int redo){
    if(!(redo?redo_n:undo_n))return;
    if(redo){
        scratch=history[LEN(history)-redo_n--];history[undo_n++]=project;
    }else{
        scratch=history[--undo_n];history[LEN(history)-1-redo_n++]=project;
    }
    project=scratch;dirty=1;current=-1;index_labels();
}

static HWAVEOUT player;
static WAVEHDR header;
static double play_begin,play_end,play_pos;
static int loop;
static void stop(void){
    if(player){
        waveOutReset(player);
        waveOutUnprepareHeader(player,&header,sizeof(header));
        waveOutClose(player);player=NULL;
        free(header.lpData);memset(&header,0,sizeof(header));
    }
    KillTimer(win,1);SetWindowTextW(ctl[PLAY],L"Play");repaint();
}
static void play(double a,double b){
    if(!wav.mono)return;
    stop();
    long long i0=llround(a*wav.rate),n=llround(b*wav.rate)-i0;
    if(n<=0||i0<0||i0+n>wav.frames||n>0x7fffffff)return;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,wav.rate,2*wav.rate,2,16,0};
    if(waveOutOpen(&player,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
        player=NULL;note(L"Audio device unavailable for this sample rate.");return;
    }
    header.dwBufferLength=(DWORD)(n*2);header.lpData=malloc((size_t)n*2);
    if(!header.lpData){stop();note(L"Playback buffer too large. Select a shorter region.");return;}
    for(long long i=0;i<n;i++)((int16_t*)header.lpData)[i]=(int16_t)(wav.mono[i+i0]*32767);
    if(waveOutPrepareHeader(player,&header,sizeof(header))||waveOutWrite(player,&header,sizeof(header))){
        stop();note(L"Could not start playback.");return;
    }
    play_pos=play_begin=a;play_end=b;SetTimer(win,1,25,NULL);SetWindowTextW(ctl[PLAY],L"Stop");
}
static void advance_play(void){
    if(!player)return;
    if(header.dwFlags&WHDR_DONE){
        if(!loop||waveOutWrite(player,&header,sizeof(header)))stop();
        return;
    }
    MMTIME pos={0};pos.wType=TIME_SAMPLES;
    if(!waveOutGetPosition(player,&pos,sizeof(pos))){
        double t=pos.wType==TIME_SAMPLES?(double)pos.u.sample/wav.rate:pos.wType==TIME_BYTES?(double)pos.u.cb/(2*wav.rate):pos.u.ms*.001;
        play_pos=play_begin+fmod(t,play_end-play_begin);
        if(play_pos>hi||play_pos<lo)view(play_pos,play_pos+hi-lo);
        repaint();
    }
}

static void box(HDC dc,int x,int y,int w,int h,COLORREF c){
    if(w<=0||h<=0)return;
    RECT r={x,y,x+w,y+h};SetDCBrushColor(dc,c);FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
static void line(HDC dc,int x,int y,int u,int v,COLORREF c){
    SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,c);MoveToEx(dc,x,y,NULL);LineTo(dc,u,v);
}
static void label(HDC dc,int x,int y,int w,int h,HFONT font,COLORREF c,const wchar_t *txt,UINT align){
    RECT r={x,y,x+w,y+h};
    SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);
    DrawTextW(dc,txt,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
static void write_at(HDC dc,int x,int y,int width,HFONT font,COLORREF c,const wchar_t *txt){
    label(dc,x,y,width,21,font,c,txt,DT_LEFT);
}
static COLORREF blend(COLORREF a,COLORREF b,int u){
    return RGB((GetRValue(a)*(255-u)+GetRValue(b)*u)/255,
               (GetGValue(a)*(255-u)+GetGValue(b)*u)/255,
               (GetBValue(a)*(255-u)+GetBValue(b)*u)/255);
}
static void button(DRAWITEMSTRUCT *d){
    int id=d->CtlID;
    int primary=id==EXPORT||id==PLAY||id==ADD||id==COMMIT;
    int active=(id==DRIVE&&tab)||(id==EVENTS&&!tab)||(id==LOOP&&loop)||(id==DRAW&&drawing)||(id==RANGES&&ranges_only);
    COLORREF bg=primary?mint:active?RGB(31,83,84):field;
    if(d->itemState&ODS_SELECTED)bg=blend(bg,paper,70);
    int w=d->rcItem.right,h=d->rcItem.bottom;
    box(d->hDC,0,0,w,h,bg);
    wchar_t txt[64];GetWindowTextW(d->hwndItem,txt,LEN(txt));
    label(d->hDC,1,0,w-2,h,primary?bold:regular,primary?paper:active?mint:id==REMOVE?RGB(255,154,154):ink,txt,DT_CENTER);
    if(d->itemState&ODS_FOCUS)box(d->hDC,0,h-2,w,2,blue);
}
static HFONT face(int sz,int weight,const wchar_t *name){
    return CreateFontW(-sz,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,name);
}
static HWND child(int id,const wchar_t *kind,const wchar_t *txt,DWORD style){
    HWND w=CreateWindowExW(0,kind,txt,WS_CHILD|WS_TABSTOP|style,0,0,1,1,win,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessage(w,WM_SETFONT,(WPARAM)regular,0);ctl[id]=w;return w;
}
static void controls(void){
    regular=face(15,400,L"Segoe UI");bold=face(15,600,L"Segoe UI");
    small=face(13,500,L"Segoe UI");mono=face(14,400,L"Consolas");
    edit_brush=CreateSolidBrush(field);
    const wchar_t *buttons[LAST]={[OPEN]=L"Open WAV",[LOAD]=L"Load labels",[SAVE]=L"Save labels",
        [UNDO]=L"Undo",[REDO]=L"Redo",[TRACE]=L"Trace ramp",[EXPORT]=L"Export profile",
        [PLAY]=L"Play",[LOOP]=L"Loop",[FIT]=L"Fit",[ZSEL]=L"Zoom selection",[ZOUT]=L"\u2212",[ZIN]=L"+",
        [EVENTS]=L"Labels",[DRIVE]=L"Drive details",[ADD]=L"Add label",[APPLY]=L"Update",[REMOVE]=L"Delete",
        [CLEAR]=L"New range",[DRAW]=L"Draw curve",[COMMIT]=L"Apply drive details",[DESIGN]=L"Mechanical design",[RANGES]=L"Ranges only"};
    for(int id=1;id<LAST;id++){
        if(buttons[id])child(id,L"BUTTON",buttons[id],BS_OWNERDRAW);
        else if(id==FREQ||id==FFT||id==TYPE||(id>=ACTUATOR&&id<=EXPOSURE))child(id,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL);
        else{
            child(id,L"EDIT",L"",ES_AUTOHSCROLL|WS_BORDER);
            SendMessage(ctl[id],EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELONG(6,5));
            SendMessage(ctl[id],EM_SETLIMITTEXT,id==NAME?95:30,0);
        }
    }
    wchar_t txt[40];
    for(int i=0;i<LEN(ranges);i++){
        swprintf(txt,LEN(txt),L"%d Hz",ranges[i]);
        SendMessageW(ctl[FREQ],CB_ADDSTRING,0,(LPARAM)txt);
    }
    for(int n=1024;n<=8192;n*=2){
        swprintf(txt,LEN(txt),L"%d FFT",n);SendMessageW(ctl[FFT],CB_ADDSTRING,0,(LPARAM)txt);
    }
    for(int i=0;i<LEN(titles);i++)SendMessageW(ctl[TYPE],CB_ADDSTRING,0,(LPARAM)titles[i]);
    const wchar_t *options[3][3]={{L"Unspecified",L"Stepper",L"VCM"},{L"Unspecified",L"Direct",L"Belt"},{L"Unspecified",L"Enclosed",L"Open"}};
    for(int id=ACTUATOR;id<=EXPOSURE;id++)
        for(int i=0;i<3;i++)SendMessageW(ctl[id],CB_ADDSTRING,0,(LPARAM)options[id-ACTUATOR][i]);
    SendMessage(ctl[TYPE],CB_SETCURSEL,0,0);SendMessage(ctl[FREQ],CB_SETCURSEL,2,0);SendMessage(ctl[FFT],CB_SETCURSEL,2,0);
}
static void place(int id,int x,int y,int w,int h){
    MoveWindow(ctl[id],x,y,w,h,TRUE);ShowWindow(ctl[id],SW_SHOWNA);
}
static int type(void){return (int)SendMessage(ctl[TYPE],CB_GETCURSEL,0,0);}
static int show_values(int t){return is_point(t)||t==3||t==4||t==5;}
static void layout(void){
    RECT r;GetClientRect(win,&r);cw=max_i(980,r.right);ch=max_i(640,r.bottom);
    inspector=cw-308;right=inspector-16;
    int x=inspector+16;
    wave_end=top+max_i(76,(ch-390)/4);
    spec_top=wave_end+34;spec_end=ch-202-max_i(0,(ch-660)/4);
    list_top=spec_end+62;rows=(ch-list_top-35)/24;
    place(OPEN,166,12,95,30);place(LOAD,267,12,95,30);place(SAVE,368,12,96,30);
    place(UNDO,481,12,62,30);place(REDO,548,12,62,30);
    place(TRACE,cw-253,12,106,30);place(EXPORT,cw-141,12,125,30);
    place(PLAY,16,62,64,28);place(LOOP,85,62,55,28);
    place(FIT,152,62,42,28);place(ZSEL,199,62,116,28);place(ZOUT,320,62,32,28);place(ZIN,357,62,32,28);
    place(FREQ,right-204,63,100,280);place(FFT,right-100,63,100,250);
    place(EVENTS,x,64,136,30);place(DRIVE,x+141,64,135,30);
    place(RANGES,244,spec_end+7,105,24);
    for(int i=TYPE;i<LAST;i++)ShowWindow(ctl[i],SW_HIDE);
    if(!tab){
        place(TYPE,x,144,276,360);
        place(START,x,202,134,26);place(END,x+142,202,134,26);
        if(show_values(type())){place(VALUE,x,263,134,26);place(AUX,x+142,263,134,26);}
        place(ADD,x,337,98,31);place(APPLY,x+104,337,86,31);place(REMOVE,x+196,337,80,31);
        place(CLEAR,x,378,134,29);place(DRAW,x+142,378,134,29);
    }else{
        if(!design){
            for(int i=NAME;i<=MASS;i++)place(i,x+(i==NAME?0:153),i==NAME?137:143+(i-NAME)*35,i==NAME?276:123,26);
        }else{
            for(int i=ACTUATOR;i<=FORM;i++)place(i,x+153,151+(i-ACTUATOR)*48,123,i<=EXPOSURE?138:26);
        }
        place(COMMIT,x,502,276,33);
        SetWindowTextW(ctl[DESIGN],design?L"Speed and geometry":L"Mechanical design");
        place(DESIGN,x,549,276,31);
    }
    cache_dirty=1;repaint();
}
static void num(int id,double v){
    wchar_t t[56];
    for(int precision=8;precision<=17;precision++){
        swprintf(t,LEN(t),L"%.*g",precision,v);
        if(wcstod(t,NULL)==v)break;
    }
    SetWindowTextW(ctl[id],t);
}
static int number(int id,double *v){
    wchar_t t[64],*end;
    GetWindowTextW(ctl[id],t,LEN(t));
    if(!*t){*v=0;return 1;}
    *v=wcstod(t,&end);
    if(!isfinite(*v)||*end||end==t||fabs(*v)>1e8){
        SetFocus(ctl[id]);note(L"Enter a finite number. Use a period for decimals.");return 0;
    }
    return 1;
}
static void drive_fields(void){
    wchar_t t[128]={0};wide(project.name,t,LEN(t));SetWindowTextW(ctl[NAME],t);
    double v[]={project.rpm,project.order,project.diameter_mm,project.platters,project.heads,project.cylinders,project.inner_mm,project.outer_mm,project.mass_g};
    for(int id=RPM;id<=MASS;id++)num(id,v[id-RPM]);
    SendMessage(ctl[ACTUATOR],CB_SETCURSEL,project.actuator,0);
    SendMessage(ctl[TRANSMISSION],CB_SETCURSEL,project.transmission,0);
    SendMessage(ctl[EXPOSURE],CB_SETCURSEL,project.exposure,0);
    num(POLES,project.pole_pairs);num(FORM,project.form_factor);
}
static int apply_drive(void){
    double v[9];wchar_t text[100];char name[96];
    GetWindowTextW(ctl[NAME],text,LEN(text));
    if(!*text||!utf8(text,name,sizeof(name))){note(L"Enter a short model name.");return 0;}
    for(int id=RPM;id<=MASS;id++)if(!number(id,&v[id-RPM]))return 0;
    for(int j=0;j<9;j++)if(v[j]<0||(j<=1&&v[j]==0)||(j>=3&&j<=5&&v[j]!=floor(v[j]))){
        note(L"Check positive RPM and order, nonnegative geometry and integer counts.");return 0;
    }
    if(v[7]>0&&v[6]>=v[7]){note(L"Inner radius must be smaller than outer radius.");return 0;}
    scratch=project;
    double poles,form;
    if(!number(POLES,&poles)||!number(FORM,&form))return 0;
    if(poles<0||poles>2048||floor(poles)!=poles||form<0||form>=1000){note(L"Check pole pairs and form factor under Mechanical design.");return 0;}
    if(v[0]>100000||v[1]>100000){note(L"RPM and order must be at most 100000.");return 0;}
    scratch.pole_pairs=(int)poles;scratch.form_factor=form;
    scratch.actuator=(int)SendMessage(ctl[ACTUATOR],CB_GETCURSEL,0,0);
    scratch.transmission=(int)SendMessage(ctl[TRANSMISSION],CB_GETCURSEL,0,0);
    scratch.exposure=(int)SendMessage(ctl[EXPOSURE],CB_GETCURSEL,0,0);
    strcpy(scratch.name,name);
    scratch.rpm=v[0];scratch.order=v[1];scratch.diameter_mm=v[2];scratch.platters=v[3];scratch.heads=v[4];
    scratch.cylinders=v[5];scratch.inner_mm=v[6];scratch.outer_mm=v[7];scratch.mass_g=v[8];
    if(memcmp(&scratch,&project,sizeof(Project))){checkpoint();project=scratch;dirty=curve_dirty=1;}
    note(L"Drive details applied.");return 1;
}

static void set_type(int t){
    SendMessage(ctl[TYPE],CB_SETCURSEL,t,0);num(VALUE,t==5?-1:0);num(AUX,t==5?-1:0);
    if(is_point(t))num(END,sel_a);
    layout();
}
static void times(void){
    num(START,sel_a);num(END,is_point(type())?sel_a:sel_b);
}
static void select_label(int id){
    if(id<0||id>=project.count)return;
    Label *a=project.labels+id;
    current=id;sel_a=a->start;sel_b=a->end;
    if(sel_a>hi||sel_b<lo)view(sel_a-.1*(hi-lo),sel_a+.9*(hi-lo));
    int t=idx_type(a);
    set_type(t);times();num(VALUE,a->value);num(AUX,a->aux);
    for(int i=0;i<sorted_n;i++)if(sort_index[i]==id){
        if(i<scroll||i>=scroll+rows)scroll=max_i(0,i-rows+1);
        break;
    }
    repaint();
}
static void commit(int replace){
    if(!wav.mono)return;
    if(replace&&current<0){note(L"Choose a label in the list to update it.");return;}
    if(!replace&&project.count>=LABEL_CAPACITY){note(L"Label capacity reached.");return;}
    Label a={0};int t=type();
    strcpy(a.type,types[t]);
    if(!number(START,&a.start)||!number(END,&a.end))return;
    if(show_values(t)&&(!number(VALUE,&a.value)||!number(AUX,&a.aux)))return;
    if(is_point(t))a.end=a.start;
    if(a.start<0||a.end<a.start||a.end>duration+1e-6){
        note(L"Check range bounds against recording duration.");return;
    }
    if(a.start==a.end&&(t==0||t==1||t==9||t==10||t==11)){
        note(L"Drag a range on the waveform for this label.");return;
    }
    if(t==5){
        if(a.value< -1||a.aux< -1||floor(a.value)!=a.value||floor(a.aux)!=a.aux){
            note(L"Use whole cylinders or -1 for an unknown endpoint.");return;
        }
    }else if(a.value<0||a.value>wav.rate*.5||a.aux<0){
        note(L"Frequency must be within Nyquist. Use a nonnegative order.");return;
    }
    if(t==12)strcpy(a.type,"point");
    if(replace && is_point(t) && is_point(idx_type(project.labels+current)))
        a.smooth=project.labels[current].smooth;
    checkpoint();int id=replace?current:project.count++;
    project.labels[id]=a;dirty=1;index_labels();select_label(id);note(L"Label applied. Ctrl+S saves your edits.");
}
static void remove_label(void){
    if(current<0)return;
    checkpoint();project.count--;
    memmove(project.labels+current,project.labels+current+1,(project.count-current)*sizeof(Label));
    current=-1;dirty=1;index_labels();note(L"Label deleted.");
}
static void add_point(double t,double hz){
    if(!wav.mono||hz<0)return;
    if(tab&&!apply_drive())return;
    tab=0;sel_a=sel_b=t;set_type(2);times();num(VALUE,hz);commit(0);
}
static int choose(wchar_t *buf,const wchar_t *filter,const wchar_t *ext,int save){
    OPENFILENAMEW p={.lStructSize=sizeof(p),.hwndOwner=win,.lpstrFilter=filter,.lpstrFile=buf,.nMaxFile=PATH_CAP,
        .lpstrDefExt=ext,.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST)};
    return save?GetSaveFileNameW(&p):GetOpenFileNameW(&p);
}
static int save_labels(int as){
    wchar_t file[PATH_CAP];char path[PATH_CAP*4];
    if(!wav.mono||(tab&&!apply_drive()))return 0;
    wcscpy(file,label_path);
    if((as||!*file)&&!choose(file,L"Drive labels\0*.labels\0\0",L"labels",1))return 0;
    if(!_wcsicmp(file,wav_path)){note(L"Choose a label filename separate from the audio.");return 0;}
    utf8(file,path,sizeof(path));
    if(!model_save(path,&project)){
        MessageBoxW(win,L"Could not save labels. Try Ctrl+Shift+S to choose another folder.",L"Drive Labeler",MB_ICONWARNING);return 0;
    }
    wcscpy(label_path,file);dirty=0;note(L"Labels saved. Ctrl+Shift+S saves a copy.");return 1;
}
static int can_leave(void){
    if(tab&&wav.mono&&!apply_drive())return 0;
    if(!dirty)return 1;
    int a=MessageBoxW(win,L"Save changes to the current label project?",L"Drive Labeler",MB_YESNOCANCEL|MB_ICONQUESTION);
    return a==IDNO||(a==IDYES&&save_labels(0));
}
static int read_labels(const wchar_t *file){
    char path[PATH_CAP*4];utf8(file,path,sizeof(path));
    if(!model_load(path,&scratch)||scratch.count<0||scratch.count>LABEL_CAPACITY)return 0;
    for(int i=0;i<scratch.count;i++){
        Label *a=scratch.labels+i;
        if(!isfinite(a->start+a->end+a->value+a->aux)||a->start<0||a->end<a->start||a->end>duration+.001)return 0;
    }
    project=scratch;return 1;
}
static void new_doc(void){
    scroll=dirty=undo_n=redo_n=tab=drawing=ranges_only=design=0;current=-1;sel_a=sel_b=0;
    index_labels();drive_fields();set_type(0);times();view(0,duration);
}
static void open_file(const wchar_t *file){
    if(!can_leave())return;
    Wave w;
    if(!read_wave(file,&w)){
        if(!*shot)MessageBoxW(win,L"Open an uncompressed RIFF WAV file (PCM or floating point).",L"Cannot open recording",MB_ICONERROR);
        return;
    }
    stop();free(wav.mono);wav=w;duration=(double)w.frames/w.rate;
    wcscpy(wav_path,file);suffix(label_path,file,L".labels");
    model_init(&project);
    note(L"Drag a range to label it. Double-click a spectral ridge to add a frequency point.");
    if(GetFileAttributesW(label_path)!=INVALID_FILE_ATTRIBUTES){
        if(read_labels(label_path))note(L"Loaded the matching label project.");
        else{label_path[0]=0;note(L"Existing labels do not match this audio. Choose a new name when saving.");}
    }
    ceiling=min_i(ranges[SendMessage(ctl[FREQ],CB_GETCURSEL,0,0)],wav.rate/2);
    new_doc();
}
static void model_action(int id){
    if(!wav.mono||(tab&&!apply_drive()))return;
    char msg[512]={0};wchar_t text[512]={0};
    wchar_t file[PATH_CAP];char path[PATH_CAP*4];
    if(id==EXPORT){
        suffix(file,wav_path,L".profile");
        if(!choose(file,L"Drive profile\0*.profile\0\0",L"profile",1))return;
        if(!_wcsicmp(file,wav_path)||!_wcsicmp(file,label_path)){note(L"Choose a separate profile file.");return;}
        utf8(file,path,sizeof(path));
    }
    stop();SetCursor(LoadCursor(NULL,IDC_WAIT));scratch=project;
    int ok=id==EXPORT?model_export(path,&project,wav.mono,wav.rate,wav.frames,msg,sizeof(msg)):
                     model_trace_range(&scratch,current,wav.mono,wav.rate,wav.frames,msg,sizeof(msg));
    SetCursor(LoadCursor(NULL,IDC_ARROW));wide(msg,text,LEN(text));
    if(!ok){MessageBoxW(win,text,L"Drive model",MB_ICONWARNING);return;}
    if(id==TRACE){
        Label range=project.labels[current];
        checkpoint();project=scratch;dirty=1;current=-1;index_labels();
        for(int i=0;i<project.count;i++)
            if(!strcmp(project.labels[i].type,range.type)&&project.labels[i].start==range.start){
                select_label(i);break;
            }
    }
    note(*text?text:id==EXPORT?L"Profile exported.":L"Curve traced.");
}
static void action(int id,int event){
    wchar_t file[PATH_CAP]={0};
    if(id==OPEN){
        if(choose(file,L"Wave audio\0*.wav\0\0",L"wav",0))open_file(file);
    }else if(id==LOAD){
        if(!wav.mono){note(L"Open the matching recording first.");return;}
        if(choose(file,L"Drive labels\0*.labels\0\0",L"labels",0)&&can_leave()){
            if(!read_labels(file)){note(L"Invalid labels or times beyond the recording.");return;}
            wcscpy(label_path,file);new_doc();note(L"Loaded labels.");
        }
    }else if(id==SAVE)save_labels(GetKeyState(VK_SHIFT)<0);
    else if(id==UNDO||id==REDO){restore(id==REDO);drive_fields();current=-1;times();note(L"History restored.");}
    else if(id==TRACE||id==EXPORT)model_action(id);
    else if(id==PLAY){if(player)stop();else play(sel_a,sel_b>sel_a?sel_b:duration);}
    else if(id==LOOP){loop=!loop;InvalidateRect(ctl[LOOP],NULL,FALSE);}
    else if(id==FIT)view(0,duration);
    else if(id==ZSEL&&sel_b>sel_a)view(sel_a,sel_b);
    else if(id==ZIN||id==ZOUT)zoom((lo+hi)*.5,id==ZIN?.5:2.);
    else if(id==FREQ||id==FFT||id==TYPE){
        if(event!=CBN_SELCHANGE)return;
        if(id==TYPE){set_type(type());times();}
        if(id==FREQ)ceiling=min_i(ranges[SendMessage(ctl[FREQ],CB_GETCURSEL,0,0)],wav.rate?wav.rate/2:24000);
        if(id==FFT)fft_n=1024<<SendMessage(ctl[FFT],CB_GETCURSEL,0,0);
        cache_dirty=1;
    }else if(id==EVENTS||id==DRIVE){
        if(tab&&wav.mono&&!apply_drive())return;
        tab=(id==DRIVE);layout();
    }else if(id==COMMIT){if(wav.mono)apply_drive();}
    else if(id==DESIGN){design=!design;layout();}
    else if(id==RANGES){ranges_only=!ranges_only;scroll=0;index_labels();InvalidateRect(ctl[RANGES],NULL,FALSE);}
    else if(id==REMOVE)remove_label();
    else if(id==CLEAR){current=-1;drawing=0;set_type(0);times();}
    else if(id==DRAW){
        drawing=!drawing;
        if(drawing){current=-1;set_type(2);times();}
        InvalidateRect(ctl[DRAW],NULL,FALSE);
        note(drawing?L"Click or drag a point in the spectrogram. Hold Ctrl to snap to a local peak. Escape leaves drawing mode.":L"Drag to select a range.");
    }
    else if(id==ADD||id==APPLY)commit(id==APPLY);
    else return;
    SetFocus(win);repaint();
}

static void cache(HDC dc){
    if(graph)DeleteObject(graph);
    int w=right-left,h=spec_end-top;
    BITMAPINFO b={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=w,.biHeight=-h,.biPlanes=1,.biBitCount=32}};
    DWORD *bits;
    graph=CreateDIBSection(dc,&b,DIB_RGB_COLORS,(void**)&bits,NULL,0);if(!graph)return;
    for(int i=0;i<w*h;i++)bits[i]=0x0d1520;
    int center=(wave_end-top)/2;
    static const DWORD palette[]={0x0b1524,0x152849,0x214a78,0x247f9e,0x27baa9,0x9fe0a1,0xffcb69,0xfff0cc};
    DWORD lut[256];
    for(int i=0;i<256;i++){
        int a=i*7/256;lut[i]=blend(palette[a],palette[a+1],(i*7)%256);
    }
    for(int x=0;x<w;x++){
        double t=time_x(x+left);long long a=(long long)(t*wav.rate),z=(long long)(time_x(x+left+1)*wav.rate);
        if(z<=a)z=a+1;
        double mn=0,mx=0;
        for(long long i=a;i<z&&i<wav.frames;i++){
            if(wav.mono[i]<mn)mn=wav.mono[i];
            if(wav.mono[i]>mx)mx=wav.mono[i];
        }
        int first=center-(int)(clamp(mx*2,0,1)*(center-1)),last=center-(int)(clamp(mn*2,-1,0)*(center-1));
        for(int i=0;i<wave_end-top;i++)bits[i*w+x]=i<first||i>last?0x111f2e:0x5bc7bb;
        fft_at(t);
        for(int y=spec_top;y<spec_end;y++){
            double bin=freq_y(y)*fft_n/wav.rate;
            int k=min_i(fft_n/2-1,(int)bin);
            double p=spectrum[k]+(bin-k)*(spectrum[k+1]-spectrum[k]);
            int low=(int)(freq_y(y+1)*fft_n/wav.rate);
            if(low<k)for(int j=low+1;j<=k;j++)if(spectrum[j]>p)p=spectrum[j];
            bits[(y-top)*w+x]=lut[(int)clamp((10*log10(p+1e-18)+98)*3,0,255)];
        }
    }
    cache_dirty=0;curve_dirty=1;
}
static void draw_graph(HDC dc){
    if(!wav.mono){
        box(dc,left,top,right-left,spec_end-top,panel);
        label(dc,left,top+42,right-left,30,bold,mint,L"Open a WAV recording or drop it here",DT_CENTER);
        label(dc,left,top+78,right-left,30,regular,sub,L"Select a time range, label motion, then trace the spindle curve.",DT_CENTER);
        return;
    }
    if(cache_dirty)cache(dc);
    if(graph){
        HDC src=CreateCompatibleDC(dc);HGDIOBJ prev=SelectObject(src,graph);
        BitBlt(dc,left,top,right-left,spec_end-top,src,0,0,SRCCOPY);
        SelectObject(src,prev);DeleteDC(src);
    }
    wchar_t t[256];
    swprintf(t,LEN(t),L"%.2f s    %d Hz    %ls",duration,wav.rate,filename(wav_path));write_at(dc,left,97,right-left-145,small,ink,t);
    label(dc,right-140,97,140,21,small,dirty?amber:sub,dirty?L"Unsaved changes":L"Waveform",DT_RIGHT);
    label(dc,0,top,53,21,small,sub,L"+0.5",DT_RIGHT);label(dc,0,wave_end-21,53,21,small,sub,L"-0.5",DT_RIGHT);
    for(int j=0;j<=4;j++){
        swprintf(t,LEN(t),L"%.0f",ceiling*j/4.);
        label(dc,0,y_freq(ceiling*j/4.)-10,52,21,small,sub,t,DT_RIGHT);
    }
    write_at(dc,5,wave_end+5,23,small,sub,L"Hz");
    int n=(right-left)/108;
    for(int i=0;i<=n;i++){
        int x=left+(right-left)*i/n;
        swprintf(t,LEN(t),L"%.3f s",time_x(x));
        label(dc,max_i(32,min_i(right-75,x-45)),wave_end+5,90,21,mono,sub,t,DT_CENTER);
    }
    int save=SaveDC(dc);IntersectClipRect(dc,left,top,right,spec_end);
    for(int i=0;i<project.count;i++){
        Label *a=project.labels+i;int ty=idx_type(a);
        if(a->start>hi||a->end<lo||is_point(ty))continue;
        int x=x_time(a->start),y=x_time(a->end),level=top+3+(ty==3||ty==4?5:ty>=5&&ty<=8?10:0);
        box(dc,x,level,max_i(2,y-x),3,color(ty));
        if((ty==3||ty==4)&&a->value>0&&a->value<=ceiling)box(dc,x,y_freq(a->value),max_i(y-x,4),2,amber);
    }
    IntersectClipRect(dc,left,spec_top,right,spec_end);
    int last_y=-1;
    if(curve_dirty){
        model_prepare(&project,&fitted);
        free(curve_y);curve_y=malloc((right-left)*sizeof(*curve_y));
        if(point_n>1&&curve_y)for(int x=left;x<right;x++){
            double f=model_sample(&fitted,time_x(x));
            curve_y[x-left]=f<0?-1:y_freq(f);
        }
        curve_dirty=0;
    }
    for(int x=left;point_n>1&&curve_y&&x<right;x++){
        int y=curve_y[x-left];
        if(y>=0&&last_y>=0)line(dc,x-1,last_y,x,y,mint);
        last_y=y;
    }
    for(int j=0;j<point_n;j++){
        Label *a=project.labels+points[j];int x=x_time(a->start),y=y_freq(a->value);
        if(a->aux>0)y=y_freq(a->value*project.order/a->aux);
        if(a->smooth>0&&x>=left&&x<right&&curve_y&&point_n>1){
            int target=curve_y[x-left];
            if(target>=0&&abs(target-y)>4)line(dc,x,y,x,target,sub);
        }
        int size=points[j]==current?5:idx_type(a)==12?2:3;
        box(dc,x-size,y-size,size*2+1,size*2+1,points[j]==current?amber:color(idx_type(a)));
    }
    RestoreDC(dc,save);
    int times_x[]={x_time(sel_a),x_time(sel_b)};
    for(int i=0;i<2;i++)if(times_x[i]>=left&&times_x[i]<=right){
        box(dc,times_x[i],top,2,wave_end-top,amber);
        box(dc,times_x[i],spec_top,2,spec_end-spec_top,amber);
    }
    int p=max_i(left,times_x[0]);
    box(dc,p,wave_end-4,min_i(right,times_x[1])-p,4,amber);
    if(player&&play_pos>=lo&&play_pos<=hi){
        box(dc,x_time(play_pos),top,2,wave_end-top,RGB(255,255,255));
        box(dc,x_time(play_pos),spec_top,2,spec_end-spec_top,RGB(255,255,255));
    }
    if(hover_t>=lo&&hover_t<=hi){
        int x=x_time(hover_t);
        for(int y=spec_top;y<spec_end;y+=7)box(dc,x,y,1,3,sub);
        if(hover_f>=0)for(int i=left;i<right;i+=7)box(dc,i,y_freq(hover_f),3,1,sub);
    }
}
/* For a range, only traced suggestions are affected. Individually edited
 * anchors never change as a side effect of the range control. */
static int smooth_target(int i){
    if(tab||current<0||current>=project.count)return 0;
    Label *a=project.labels+current,*b=project.labels+i;
    int t=idx_type(a);
    if(is_point(t))return i==current;
    return (t==0||t==9)&&idx_type(b)==12&&b->start>=a->start&&b->start<=a->end;
}
static int smooth_value(void){
    int v=-1;
    for(int i=0;i<project.count;i++)if(smooth_target(i)){
        int value=(int)project.labels[i].smooth;
        if(v>=0&&value!=v)return -2;
        v=value;
    }
    return v;
}
static void set_smooth(int value){
    value=max_i(0,min_i(value,100));
    int changed=0;
    for(int i=0;i<project.count;i++)if(smooth_target(i)&&project.labels[i].smooth!=value){
        if(!changed&&drag!=6)checkpoint();
        if(drag==5)drag=6;
        changed=1;
        project.labels[i].smooth=value;
    }
    if(changed){
        dirty=curve_dirty=1;
        note(L"Smoothing applied. Original frequencies are preserved. Ctrl+Z undoes this edit.");
    }
}
static void paint(HDC dc){
    wchar_t buf[512];box(dc,0,0,cw,ch,paper);box(dc,0,0,cw,53,panel);box(dc,inspector,54,cw-inspector,ch-84,panel);
    box(dc,15,17,3,20,mint);write_at(dc,26,16,136,bold,ink,L"Drive Labeler");
    draw_graph(dc);
    swprintf(buf,LEN(buf),L"%d ranges   /   %d points",project.count-point_n,point_n);
    write_at(dc,15,spec_end+8,225,bold,ink,buf);
    if(hover_f>=0)swprintf(buf,LEN(buf),L"%.4f s   %.1f Hz   %.1f RPM",hover_t,hover_f,project.order>0?hover_f*60/project.order:0);
    else swprintf(buf,LEN(buf),L"%.4f s   \u2192   %.4f s      %.1f ms",sel_a,sel_b,(sel_b-sel_a)*1000);
    label(dc,354,spec_end+8,right-354,21,mono,amber,buf,DT_RIGHT);
    box(dc,15,list_top-28,right-15,26,panel);
    int columns[]={24,167,278,384,491,594};
    const wchar_t *names[]={L"Label",L"Start (s)",L"End (s)",L"Time (ms)",L"Hz / from",L"Order / to"};
    for(int i=0;i<6;i++)write_at(dc,columns[i],list_top-26,92,small,sub,names[i]);
    if(right>=790)write_at(dc,700,list_top-26,86,small,sub,L"Smoothing");
    for(int i=0;i<rows&&i+scroll<sorted_n;i++){
        int id=sort_index[scroll+i],y=list_top+i*24;
        Label *a=project.labels+id;int ty=idx_type(a);
        if(id==current||i%2)box(dc,15,y,right-15,24,id==current?field:RGB(16,26,39));
        write_at(dc,24,y+1,136,regular,color(ty),titles[ty]);
        double values[]={a->start,a->end,(a->end-a->start)*1000,a->value,a->aux};
        for(int k=0;k<5;k++){
            if(k>=3&&!show_values(ty))break;
            swprintf(buf,LEN(buf),k<2?L"%.5f":k==2?L"%.2f":L"%.6g",values[k]);
            write_at(dc,columns[k+1],y+1,90,mono,ink,buf);
        }
        if(right>=790&&is_point(ty)){
            swprintf(buf,LEN(buf),L"%.0f%%",a->smooth);
            write_at(dc,700,y+1,86,mono,a->smooth?mint:sub,buf);
        }
    }
    if(sorted_n>rows)box(dc,right-2,list_top+scroll*24*rows/sorted_n,3,max_i(5,rows*24*rows/sorted_n),blue);
    int x=inspector+16;
    if(tab){
        if(!design){
            for(int i=NAME;i<=MASS;i++)write_at(dc,x,i==NAME?110:145+35*(i-NAME),151,regular,sub,fields[i-NAME]);
        }else{
            const wchar_t *names2[]={L"Actuator",L"Spindle drive",L"Motor housing",L"Pole pairs",L"Form factor (in)"};
            for(int i=ACTUATOR;i<=FORM;i++)write_at(dc,x,153+(i-ACTUATOR)*48,151,regular,sub,names2[i-ACTUATOR]);
        }
        write_at(dc,x,585,276,small,sub,L"Use zero for unknown geometry.");
    }else{
        int t=type();
        write_at(dc,x,111,276,bold,mint,current>=0?L"Selected label":L"New label");
        write_at(dc,x,178,132,small,sub,L"Start (s)");write_at(dc,x+142,178,130,small,sub,L"End (s)");
        if(show_values(t)){
            write_at(dc,x,239,130,small,sub,t==5?L"From cylinder":L"Tone (Hz)");
            write_at(dc,x+142,239,130,small,sub,t==5?L"To cylinder":L"Order (0 = drive)");
        }
        write_at(dc,x,298,276,small,ink,t==5?L"-1 leaves a cylinder unknown.":is_point(t)?L"Select a point to adjust smoothing.":L"Drag over the graph to choose a range.");
        box(dc,x,425,276,1,edge);
        swprintf(buf,LEN(buf),L"%.1f RPM    /    order %.4g",project.rpm,project.order);
        write_at(dc,x,437,276,bold,ink,buf);
        int smooth=smooth_value();
        if(smooth!=-1){
            int single=is_point(idx_type(project.labels+current));
            write_at(dc,x,466,192,bold,mint,single?L"Point smoothing":L"Trace smoothing");
            if(smooth<0)wcscpy(buf,L"Mixed");
            else swprintf(buf,LEN(buf),L"%d%%",smooth);
            label(dc,x+196,466,80,21,mono,ink,buf,DT_RIGHT);
            box(dc,x+8,503,260,5,edge);
            if(smooth>=0){
                int pos=(smooth*260+50)/100;
                box(dc,x+8,503,pos,5,mint);
                box(dc,x+pos+2,496,12,19,mint);
            }
            write_at(dc,x,521,130,small,sub,L"0%   Exact");
            label(dc,x+130,521,146,21,small,sub,L"Smooth   100%",DT_RIGHT);
            if(single){
                const Label *a=project.labels+current;
                double f=model_sample(&fitted,a->start);
                if(f<0)wcscpy(buf,L"Excluded from the curve");
                else swprintf(buf,LEN(buf),L"Fitted   %.2f Hz   /   %.1f RPM",f,f*60/project.order);
                write_at(dc,x,552,276,small,ink,buf);
            }else write_at(dc,x,552,276,small,ink,L"Only traced points in this ramp change.");
            write_at(dc,x,575,276,small,sub,L"Ramp endpoints stay fixed.");
            if(ch>=695){
                write_at(dc,x,612,276,small,sub,L"Drag the bar or use the arrow keys.");
                write_at(dc,x,635,276,small,sub,L"Ctrl+Z undoes. Ctrl+Y redoes.");
            }
        }else{
        write_at(dc,x,466,276,small,sub,L"Double-click a ridge for a point.");
        write_at(dc,x,488,276,small,sub,L"Shift + double-click for exact frequency.");
        write_at(dc,x,510,276,small,sub,L"Wheel zooms. Right-drag pans.");
        write_at(dc,x,532,276,small,sub,L"Space plays. Wheel scrolls the label list.");
        write_at(dc,x,554,276,small,sub,L"Ctrl+S saves. Ctrl+Shift+S saves as.");
        write_at(dc,x,576,276,small,sub,L"Ctrl+Z undoes. Ctrl+Y redoes.");
        if(ch>=695){
            write_at(dc,x,613,276,small,mint,L"TRACE RAMP");
            write_at(dc,x,636,276,small,sub,L"Set RPM and order under Drive details.");
            write_at(dc,x,658,276,small,sub,L"Select a spin-up or spin-down label.");
        }
        }
    }
    box(dc,0,ch-31,cw,31,field);write_at(dc,16,ch-27,cw-32,regular,ink,status);
}

static int save_shot(void){
    HDC dc=GetDC(win),mem=CreateCompatibleDC(dc);
    BITMAPINFO b={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=cw,.biHeight=-ch,.biPlanes=1,.biBitCount=32}};
    BITMAPFILEHEADER f={.bfType=0x4d42,.bfSize=54+cw*ch*4,.bfOffBits=54};
    void *bits;HBITMAP bmp=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&bits,NULL,0);HGDIOBJ prev=SelectObject(mem,bmp);
    paint(mem);
    for(int id=1;id<LAST;id++)if(GetWindowLong(ctl[id],GWL_STYLE)&WS_VISIBLE){
        RECT r;GetWindowRect(ctl[id],&r);MapWindowPoints(HWND_DESKTOP,win,(POINT*)&r,2);
        int saved=SaveDC(mem);SetViewportOrgEx(mem,r.left,r.top,NULL);
        SendMessage(ctl[id],WM_PRINT,(WPARAM)mem,PRF_CLIENT|PRF_NONCLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
        RestoreDC(mem,saved);
        /* EDIT and ComboBox skip painting their text in a hidden parent.
         * Include the actual control values in the headless QA bitmap. */
        wchar_t cls[32],value[128];
        GetClassNameW(ctl[id],cls,LEN(cls));GetWindowTextW(ctl[id],value,LEN(value));
        int combo=!_wcsicmp(cls,L"ComboBox");
        if(combo||!_wcsicmp(cls,L"Edit")){
            box(mem,r.left+1,r.top+1,r.right-r.left-(combo?21:2),r.bottom-r.top-2,field);
            label(mem,r.left+6,r.top,r.right-r.left-(combo?26:10),r.bottom-r.top,regular,ink,value,DT_LEFT);
        }
    }
    GdiFlush();FILE *out=_wfopen(shot,L"wb");int ok=0;
    if(out){ok=fwrite(&f,14,1,out)&&fwrite(&b,40,1,out)&&fwrite(bits,cw*ch*4,1,out);fclose(out);}
    SelectObject(mem,prev);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(win,dc);return ok;
}
static void mouse(int x,int y,int down){
    if(!wav.mono)return;
    if(down)SetFocus(win);
    if(down==1&&x>=inspector+16&&x<=inspector+292&&y>=488&&y<=521&&smooth_value()!=-1){
        SetCapture(win);drag=5;
    }
    if(drag==5||drag==6){
        set_smooth((int)lround((x-inspector-24)*100./260));
        return;
    }
    if(down&&y>=list_top&&y<list_top+24*rows&&x<inspector){
        int i=scroll+(y-list_top)/24;
        if(i<sorted_n){if(tab&&!apply_drive())return;tab=0;select_label(sort_index[i]);}
        return;
    }
    if(down&&x>=left&&x<=right&&y>=top&&y<=spec_end){
        drag=down;drag_anchor=time_x(x);pan_start=lo;drag_x=x;drag_y=y;
        SetCapture(win);
        if(down==1&&y>=spec_top&&drawing&&!tab){
            int hit=-1,dist=100;
            for(int j=0;j<point_n;j++){
                Label *a=project.labels+points[j];
                int dx=x-x_time(a->start),dy=y-y_freq(a->aux>0?a->value*project.order/a->aux:a->value);
                if(abs(dx)<10&&abs(dy)<10&&dx*dx+dy*dy<dist){dist=dx*dx+dy*dy;hit=points[j];}
            }
            if(hit>=0){select_label(hit);drag=4;return;}
            if(project.count==LABEL_CAPACITY){drag=0;note(L"Label capacity reached.");return;}
            add_point(drag_anchor,freq_y(y));drag=3;
        }else if(down==1){
            current=-1;
            if(y>=spec_top&&show_values(type())&&type()!=5)num(VALUE,freq_y(y));
        }
    }
    hover_t=x>=left&&x<=right&&y>=top&&y<=spec_end?time_x(x):-1;
    hover_f=hover_t>=0&&y>=spec_top?freq_y(y):-1;
    if(drag==4&&current>=0&&abs(x-drag_x)>1){checkpoint();drag=3;}
    if(drag==4&&current>=0&&abs(y-drag_y)>1){checkpoint();drag=3;}
    if(drag==3&&current>=0){
        double t=time_x(x),f=freq_y(y);
        if(GetKeyState(VK_CONTROL)<0)f=snap_peak(t,f);
        Label *a=project.labels+current;
        strcpy(a->type,"point");a->value=f;a->aux=0;a->start=a->end=sel_a=sel_b=t;
        dirty=1;num(VALUE,f);num(AUX,0);times();index_labels();
    }else if(drag==1){
        sel_a=fmin(drag_anchor,time_x(x));sel_b=fmax(drag_anchor,time_x(x));times();
    }else if(drag==2){
        double a=pan_start+(drag_x-x)*(hi-lo)/(right-left);view(a,a+hi-lo);
    }
    repaint();
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    switch(m){
    case WM_CREATE:
        win=h;controls();model_init(&project);drive_fields();times();DragAcceptFiles(win,TRUE);
        note(L"Open a WAV recording to begin.");return 0;
    case WM_GETMINMAXINFO:((MINMAXINFO*)lp)->ptMinTrackSize=(POINT){1020,690};return 0;
    case WM_SIZE:if(ctl[PLAY]&&wp!=SIZE_MINIMIZED)layout();return 0;
    case WM_DRAWITEM:button((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_CTLCOLOREDIT:SetTextColor((HDC)wp,ink);SetBkColor((HDC)wp,field);return (LRESULT)edit_brush;
    case WM_COMMAND:action(LOWORD(wp),HIWORD(wp));return 0;
    case WM_TIMER:advance_play();return 0;
    case WM_MOUSEWHEEL:{
        POINT p={x,y};ScreenToClient(win,&p);int d=GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1;
        if(p.y>=list_top-26&&p.x<inspector)scroll=max_i(0,min_i(scroll+d*3,sorted_n-rows));
        else if(p.x<inspector)zoom(time_x(p.x),d<0?.7:1/.7);
        repaint();return 0;
    }
    case WM_LBUTTONDOWN:mouse(x,y,1);return 0;
    case WM_RBUTTONDOWN:mouse(x,y,2);return 0;
    case WM_MOUSEMOVE:mouse(x,y,0);return 0;
    case WM_LBUTTONDBLCLK:
        if(wav.mono&&!drawing&&x>=left&&x<=right&&y>=spec_top&&y<=spec_end){
            double t=time_x(x),f=freq_y(y);
            add_point(t,wp&MK_SHIFT?f:snap_peak(t,f));
        }else if(y>=list_top&&x<inspector&&current>=0)play(sel_a,sel_b>sel_a?sel_b:fmin(duration,sel_a+.6));
        return 0;
    case WM_LBUTTONUP:case WM_RBUTTONUP:
        if(drag==3&&current>=0)select_label(current);
        drag=0;ReleaseCapture();return 0;
    case WM_CAPTURECHANGED:drag=0;return 0;
    case WM_DROPFILES:{
        HDROP drop=(HDROP)wp;wchar_t file[PATH_CAP];
        if(DragQueryFileW(drop,0,file,PATH_CAP))open_file(file);
        DragFinish(drop);return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps),back=CreateCompatibleDC(dc);
        HBITMAP bmp=CreateCompatibleBitmap(dc,cw,ch);HGDIOBJ prev=SelectObject(back,bmp);
        paint(back);BitBlt(dc,0,0,cw,ch,back,0,0,SRCCOPY);
        SelectObject(back,prev);DeleteObject(bmp);DeleteDC(back);EndPaint(h,&ps);return 0;
    }
    case WM_CLOSE:if(can_leave())DestroyWindow(win);return 0;
    case WM_DESTROY:stop();PostQuitMessage(0);return 0;
    }
    return DefWindowProc(h,m,wp,lp);
}

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,LPWSTR cmd,int show){
    (void)prev;(void)cmd;
    int argc;wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    const wchar_t *file=NULL;
    for(int i=1;i<argc;i++){
        if(!wcscmp(argv[i],L"--screenshot")&&i+1<argc){wcsncpy(shot,argv[++i],LEN(shot)-1);continue;}
        file=argv[i];
    }
    WNDCLASSW cls={.lpfnWndProc=proc,.hInstance=inst,.lpszClassName=L"DriveLabeler",
        .hCursor=LoadCursor(NULL,IDC_ARROW),.style=CS_DBLCLKS,.hIcon=LoadIcon(NULL,IDI_APPLICATION)};
    if(!RegisterClassW(&cls))return 1;
    if(!CreateWindowW(cls.lpszClassName,L"Drive Labeler  |  86Box recording tools",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,1260,820,NULL,NULL,inst,NULL))return 2;
    layout();
    wchar_t full[PATH_CAP];
    if(file){DWORD n=GetFullPathNameW(file,PATH_CAP,full,NULL);if(n&&n<PATH_CAP)open_file(full);}
    LocalFree(argv);
    if(*shot)return save_shot()&&wav.mono?0:3;
    ShowWindow(win,show);
    MSG m;
    while(GetMessageW(&m,NULL,0,0)>0){
        if(m.message==WM_KEYDOWN){
            int k=(int)m.wParam,ctrl=GetKeyState(VK_CONTROL)<0;
            if(ctrl&&(k=='S'||k=='O'||k=='Z'||k=='Y')){
                action(k=='S'?SAVE:k=='O'?OPEN:k=='Z'?UNDO:REDO,0);continue;
            }
            if(k==VK_ESCAPE){stop();drawing=0;InvalidateRect(ctl[DRAW],NULL,FALSE);SetFocus(win);continue;}
            if(m.hwnd==win){
                if((k==VK_LEFT||k==VK_RIGHT)&&smooth_value()>=0){
                    set_smooth(smooth_value()+(k==VK_RIGHT?1:-1));continue;
                }
                if(k==VK_SPACE)action(PLAY,0);
                if(k==VK_DELETE)remove_label();
                if(k==VK_RETURN)action(tab?COMMIT:current>=0?APPLY:ADD,0);
                if(k==VK_OEM_PLUS||k==VK_ADD)action(ZIN,0);
                if(k==VK_OEM_MINUS||k==VK_SUBTRACT)action(ZOUT,0);
            }
            if(k==VK_TAB){
                HWND target=GetNextDlgTabItem(win,m.hwnd,GetKeyState(VK_SHIFT)<0);
                if(target)SetFocus(target);
                continue;
            }
        }
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(graph)DeleteObject(graph);
    DeleteObject(regular);DeleteObject(bold);DeleteObject(mono);DeleteObject(small);DeleteObject(edit_brush);
    free(curve_y);free(wav.mono);return (int)m.wParam;
}
