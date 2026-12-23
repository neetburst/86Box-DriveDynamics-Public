/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <QtWidgets>
#include <QStandardItemModel>
#include <cmath>
#include <algorithm>
#include <deque>
extern "C" {
#include "model.h"
#include "recording.h"
#include "audition.h"
}
static QIcon icon(QString name){return QIcon(":/icons/"+name+".ico");}
static QString kindIconName(int dk){
    switch(dk){
        case DL_FLOPPY_35: return "floppy_35";
        case DL_FLOPPY_525: return "floppy_525";
        case DL_CD: return "cdrom";
        case DL_DVD: return "dvdrom";
        case DL_ZIP: return "zip";
        case DL_JAZ: return "jaz";
        case DL_MO: return "mo";
        case DL_REMOVABLE: return "syquest";
        case DL_TAPE: return "tape";
        case DL_OTHER: return "rdisk";
        default: return "hard_disk";
    }
}
static QIcon kindIcon(int dk){return icon(kindIconName(dk));}
static int psKindToDl(uint32_t k){
    switch(k){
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
static QString fmt(double v,int places=3){return QString::number(v,'f',places);}
static QString fmtG(double v,int prec=7){return QString::number(v,'g',prec);}
static const char *names[]={
    "spinup","steady","point","mode","tone","seek","track0","headbang","selftest","spindown","noise","ignore","trace",
    "insert","eject","tray_open","tray_close","clamp","headload","focus","step","read","write","speedstep","click"
};
static QStringList titles={
    "Spin-up","Steady speed","Curve point","Mode change","Tone","Seek","Track zero","Head bang","Startup test","Spin-down","Noise","Ignore","Traced point",
    "Media insert","Media eject","Tray open","Tray close","Clamp / latch","Head load / park","Focus / track lock","Step burst","Read / transfer","Write / format","Speed change","Click / retry"
};
static QStringList psKindTitles={
    "3.5\" Floppy (PS_FLOPPY_35)","5.25\" Floppy (PS_FLOPPY_525)","Hard disk (PS_HDD)","ST-506 / MFM (PS_ST506)",
    "Iomega Zip (PS_ZIP)","Magneto-optical (PS_MO)","CD-ROM (PS_CD)","DVD-ROM (PS_DVD)"
};
static int kind(const Label &a){for(int i=0;i<titles.size();i++)if(!strcmp(a.type,names[i]))return i;return -1;}
static bool point(int t){return t==2||t==12;}
static bool ramp(int t){return t==0||t==9;}
static bool hasNumbers(int t){return point(t)||t==3||t==4||t==5||t==16||t==20||t==21||t==22||t==23;}
static bool hasAux(int t){return point(t)||t==3||t==4||t==5||t==20||t==21||t==22||t==23;}
static double synthDuration=10.0;
static double duration(){return wav.mono&&wav.rate?double(wav.frames)/wav.rate:synthDuration;}
static int effectiveRate(){return wav.mono&&wav.rate?wav.rate:AUDITION_RATE;}
static long long effectiveFrames(){return wav.mono&&wav.frames>0?wav.frames:llround(synthDuration*AUDITION_RATE);}
static double lohi(double v,double a,double b){return std::max(a,std::min(b,v));}
static QString sidecar(QString file,QString ext){
    QFileInfo f(file);return f.dir().filePath(f.completeBaseName()+ext);
}
static QColor color(int k){
    if(k==9)return QColor("#9265dc");
    if(k==3||k==4||k==23)return QColor("#db9b20");
    if((k>=5&&k<=8)||k==20||k==24)return QColor("#d56348");
    if(k>=13&&k<=19)return QColor("#28a99e");
    if(k==21)return QColor("#4ea8de");
    if(k==22)return QColor("#e07a5f");
    if(k==10||k==11)return QColor("#8996aa");
    return k==0?QColor("#2582d7"):QColor("#229675");
}
static QIcon swatchIcon(int k){
    QPixmap tag(9,12);tag.fill(color(k));return QIcon(tag);
}
static bool parseNum(const QString &text,double &out){
    bool ok=false;
    double v=QLocale::c().toDouble(text.trimmed(),&ok);
    if(!ok||!std::isfinite(v))return false;
    out=v;return true;
}
static VoiceProfile fallbackVoiceProfile(){
    VoiceProfile vp{};
    strcpy(vp.id,"custom-hdd");
    vp.config.kind=PS_HDD;
    vp.config.sample_rate=AUDITION_RATE;
    vp.config.seed=1;
    vp.config.fidelity=PS_DETAILED;
    vp.config.nominal_rpm=3600;
    vp.config.inertia=1.8e-4;
    vp.config.voltage=12.0;
    vp.config.mounting=0.35;
    vp.config.wear=0.1;
    vp.config.imbalance=0.05;
    vp.config.max_current=1.8;
    vp.config.max_velocity=280.0;
    vp.config.winding_r=2.8;
    vp.config.winding_l=0.0012;
    vp.config.torque_constant=0.025;
    vp.config.supply_r=0.25;
    vp.config.inner_mm=21.0;
    vp.config.outer_mm=46.0;
    vp.config.track_pitch_mm=0.012;
    vp.config.pole_pairs=6;
    vp.config.motor_exposure=0.18;
    vp.config.balls=8;
    vp.config.ball_ratio=0.18;
    vp.config.contact_angle=0.2;
    vp.config.wind_gain=0.45;
    vp.voice.kind=PS_HDD;
    vp.voice.rpm=3600;
    vp.voice.finish_mm=0.02;
    vp.voice.finish_gain=0.012;
    double hz[12]={240,420,680,1040,1480,2050,2750,3600,4700,6200,8100,10500};
    double wt[12]={0.45,0.65,0.9,1.0,0.85,0.75,0.6,0.5,0.4,0.3,0.2,0.12};
    double dk[12]={18,16,14,12,11,9.5,8.5,7.5,6.5,5.5,4.5,3.5};
    for(int i=0;i<12;i++){vp.voice.hz[i]=hz[i];vp.voice.weight[i]=wt[i];vp.voice.decay_ms[i]=dk[i];}
    double ord[6]={1,2,3,6,12,18};
    double lvl[6]={0.25,0.14,0.08,0.12,0.18,0.06};
    for(int i=0;i<6;i++){vp.voice.order[i]=ord[i];vp.voice.level[i]=lvl[i];}
    vp.voice.motor=1.0;vp.voice.surface=1.0;vp.voice.step=1.0;vp.voice.slide=1.0;
    return vp;
}

class Scope : public QWidget {
public:
    Project p{},fitted{};
    int idx=-1,ceiling=1600,fft=4096,drag=0;
    double lo=0,hi=1,start=0,end=0,play=-1,anchor=0,pan=0;
    QPoint origin;
    bool draw=false,active=false;
    QImage cache;
    QPainterPath path;
    bool curveDirty=true;
    std::function<void()> changed,selectRange,checkpoint,requestOpen;
    std::function<void(int)> select;
    std::function<void(QString)> coordinate;
    Scope(){
        setMinimumSize(420,245);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);setMouseTracking(true);setFocusPolicy(Qt::StrongFocus);
        model_init(&p);
    }
    void prepare(){model_prepare(&p,&fitted);curveDirty=true;update();}
    void invalidate(){cache={};curveDirty=true;update();}
    void view(double a,double b){
        if(!active)return;
        double dur=duration();
        if(!(dur>0))return;
        double span=lohi(b-a,std::min(.015,dur),dur);
        lo=lohi(a,0,dur-span);hi=lo+span;invalidate();
    }
    void zoom(double t,double factor){view(t-(t-lo)*factor,t+(hi-t)*factor);}
    QRect wave()const{return QRect(61,10,width()-75,std::max(52,height()/5));}
    QRect spec()const{int top=wave().bottom()+43;return QRect(61,top,width()-75,height()-top-14);}
    int x(double t)const{return 61+qRound(lohi((t-lo)/(hi-lo),-5,6)*(spec().width()-1));}
    int y(double hz)const{return spec().bottom()-qRound(lohi(hz/ceiling,0,4)*(spec().height()-1));}
    double timeAt(int px)const{return lo+(hi-lo)*lohi((px-61.)/(spec().width()-1),0,1);}
    double freqAt(int py)const{return ceiling*lohi(double(spec().bottom()-py)/(spec().height()-1),0,1);}
    double freq(const Label &a)const{return a.aux>0&&p.order>0?a.value*p.order/a.aux:a.value;}
    void build(){
        curveDirty=true;
        cache=QImage(size(),QImage::Format_RGB32); cache.fill(palette().color(QPalette::Base));
        auto w=wave(),s=spec();
        QPainter b(&cache);b.fillRect(w,QColor("#132544"));
        b.setPen(QColor("#405471"));b.drawLine(w.left(),w.center().y(),w.right(),w.center().y());
        if(wav.mono){
            QImage energy(s.size(),QImage::Format_RGB32);
            QRgb lut[256];
            QColor colors[]={"#09122b","#1a3064","#235d93","#1c9ca2","#91d78d","#ffdf6b","#fff9e8"};
            for(int i=0;i<256;i++){
                double u=i*5.999/255;int k=int(u);u-=k;
                auto a=colors[k],c=colors[k+1];
                lut[i]=qRgb(a.red()*(1-u)+c.red()*u,a.green()*(1-u)+c.green()*u,a.blue()*(1-u)+c.blue()*u);
            }
            float gain=.025f;
            auto at=[&](int i){return (long long)(timeAt(i)*wav.rate);};
            for(long long i=at(w.left());i<std::min(wav.frames,at(w.right()));i++)
                gain=std::max(gain,std::abs(wav.mono[i]));
            b.setPen(QColor("#7fcfee"));
            for(int i=0;i<s.width();i++){
                int px=w.left()+i;
                long long a=at(px),z=std::min(wav.frames,std::max(a+1,at(px+1)));
                float low=0,high=0;
                for(;a<z;a++){low=std::min(low,wav.mono[a]);high=std::max(high,wav.mono[a]);}
                b.drawLine(px,w.center().y()-qRound(.47*w.height()*high/gain),px,w.center().y()-qRound(.47*w.height()*low/gain));
                const float *power=recording_spectrum(timeAt(px),fft);
                double fbin=double(fft)*ceiling/wav.rate/s.height();
                for(int j=0;j<s.height();j++){
                    int k=std::min(int(j*fbin),fft/2),top=std::min(int((j+1)*fbin),fft/2);
                    float e=power[k]; for(int m=k+1;m<=top;m++)e=std::max(e,power[m]);
                    energy.setPixel(i,s.height()-1-j,lut[int(lohi((10*log10(e+1e-16)+96)*3.35,0,255))]);
                }
            }
            b.drawImage(s.topLeft(),energy);
        } else {
            b.fillRect(s,QColor("#09122b"));
            b.setPen(QColor("#8aa8c8"));
            b.drawText(w,Qt::AlignCenter,"Synthetic timeline (no reference WAV) — drag to select ranges, draw curves, and press Play to audition");
            for(int i=1;i<16;i++){
                if(i%4==0)continue;
                int yy=y(ceiling*i/16.);
                b.setPen(QColor(220,230,252,16));b.drawLine(s.left(),yy,s.right(),yy);
            }
        }
        auto fg=palette().color(QPalette::Text);
        b.setPen(fg); b.drawText(QRect(0,w.top(),53,21),Qt::AlignRight|Qt::AlignVCenter,wav.mono?"Wave":"Time");
        if(wav.mono)b.drawText(QRect(0,w.center().y()-10,53,21),Qt::AlignRight|Qt::AlignVCenter,"0");
        b.drawText(QRect(0,s.top()-32,29,21),Qt::AlignRight|Qt::AlignVCenter,"Hz");
        int nx=std::max(3,s.width()/115);
        for(int j=0;j<=nx;j++){
            double t=lo+(hi-lo)*j/nx; int pos=x(t);
            b.setPen(QColor(220,230,252,34));b.drawLine(pos,s.top(),pos,s.bottom());
            b.setPen(fg);b.drawText(QRect(std::min(pos-43,width()-88),s.top()-27,86,20),Qt::AlignCenter,fmt(t,hi-lo<.15?4:3)+" s");
        }
        for(int i=0;i<=4;i++){
            int yy=y(ceiling*i/4.);
            b.setPen(fg);b.drawText(QRect(0,yy-10,53,20),Qt::AlignRight|Qt::AlignVCenter,QString::number(ceiling*i/4));
            b.setPen(QColor(220,230,252,32));b.drawLine(s.left(),yy,s.right(),yy);
        }
    }
    void paintEvent(QPaintEvent*)override{
        QPainter b(this); b.fillRect(rect(),palette().base());
        if(!active){
            kindIcon(p.kind).paint(&b,QRect(width()/2-24,height()/2-76,48,48));
            b.drawText(rect(),Qt::AlignCenter,"Drop a WAV, .labels or .voice file here, double-click to open,\nor press Ctrl+N to create a new drive profile without a WAV");
            return;
        }
        if(cache.size()!=size())build();
        b.drawImage(0,0,cache);
        auto w=wave(),s=spec();
        b.save();b.setClipRect(QRect(w.topLeft(),s.bottomRight()));
        if(!wav.mono&&p.rpm>0&&p.order>0){
            double nom=p.rpm*p.order/60.0;
            if(nom>0&&nom<=ceiling){
                int ny=y(nom);
                b.setPen(QPen(QColor(95,212,165,160),1,Qt::DashLine));
                b.drawLine(s.left(),ny,s.right(),ny);
                b.setPen(QColor(150,236,200,210));
                b.drawText(QRect(s.left()+6,ny-18,220,16),Qt::AlignLeft|Qt::AlignVCenter,
                           QString("Rated %1 Hz (%2 RPM)").arg(fmt(nom,1),fmt(p.rpm,0)));
            }
        }
        for(int i=0;i<p.count;i++){
            const Label &a=p.labels[i];int k=kind(a);
            if(k<0||point(k)||a.start>hi||a.end<lo)continue;
            int pos=x(a.start),span=std::max(3,x(a.end)-pos);
            b.fillRect(pos,w.bottom()+1+4*(k%3),span,4,color(k));
            if((k==3||k==4)&&a.value>0&&a.value<=ceiling)
                b.fillRect(pos,y(a.value),span,2,color(k));
        }
        int a=x(start),z=x(end);
        if(z>a){
            b.fillRect(a,w.top(),z-a,w.height(),QColor(167,217,247,53));
            b.fillRect(a,s.top(),z-a,s.height(),QColor(167,217,247,39));
        }
        for(int px:{a,z}){
            b.setPen(QColor("#fac64e")); b.drawLine(px,w.top(),px,w.bottom());b.drawLine(px,s.top(),px,s.bottom());
        }
        b.setClipRect(s);
        b.setRenderHint(QPainter::Antialiasing);
        if(curveDirty){
            path=QPainterPath();bool fresh=true;
            for(int px=s.left();px<=s.right();px++){
                double v=model_sample(&fitted,timeAt(px));
                if(v<0){fresh=true;continue;}
                if(fresh)path.moveTo(px,y(v));else path.lineTo(px,y(v));
                fresh=false;
            }
            curveDirty=false;
        }
        b.setPen(QPen(QColor(5,20,45,165),4));b.drawPath(path);
        b.setPen(QPen(QColor("#ffed9b"),2));b.drawPath(path);
        for(int i=0;i<p.count;i++){
            const Label &l=p.labels[i];
            if(!point(kind(l))||l.start<lo||l.start>hi)continue;
            int px=x(l.start),py=y(freq(l)),r=i==idx?5:kind(l)==2?4:2;
            if(l.smooth&&i==idx){
                double v=model_sample(&fitted,l.start);
                if(v>=0){b.setPen(QPen(QColor("#eaf3ff"),1,Qt::DotLine));b.drawLine(px,py,px,y(v));}
            }
            b.setPen(QPen(QColor("#152641"),1));
            b.setBrush(i==idx?QColor("#ff952c"):kind(l)==2?QColor("#faffff"):QColor("#80d9ff"));
            b.drawEllipse(QPoint(px,py),r,r);
        }
        b.restore();
        if(play>=lo&&play<=hi){b.setPen(QPen(Qt::white,2));b.drawLine(x(play),w.top(),x(play),s.bottom());}
    }
    void wheelEvent(QWheelEvent *e)override{
        if(!active)return;
        zoom(timeAt(int(e->position().x())),e->angleDelta().y()>0?.72:1/.72);
    }
    int hit(QPoint q){
        int found=-1,best=100;
        for(int i=0;i<p.count;i++){
            const Label &a=p.labels[i];if(!point(kind(a)))continue;
            QPoint diff=q-QPoint(x(a.start),y(freq(a)));
            int dist=diff.manhattanLength();
            if(dist<11&&dist<best){found=i;best=dist;}
        }
        return found;
    }
    void insert(QPoint q,bool snap){
        if(p.count>=LABEL_CAPACITY)return;
        checkpoint();idx=p.count++;
        start=end=timeAt(q.x());double f=freqAt(q.y());
        p.labels[idx]=Label{"point",start,start,(snap&&wav.mono)?recording_peak(start,f):f,0,0};
        changed();select(idx);
    }
    void mouseDoubleClickEvent(QMouseEvent *e)override{
        if(!active){requestOpen();return;}
        if(!draw&&spec().contains(e->pos())&&hit(e->pos())<0)
            insert(e->pos(),!(e->modifiers()&Qt::ShiftModifier));
    }
    void mousePressEvent(QMouseEvent *e)override{
        if(!active)return;
        origin=e->pos();anchor=timeAt(origin.x());pan=lo;
        if(e->button()==Qt::RightButton){drag=2;return;}
        if(spec().contains(origin)){
            int id=hit(origin);
            if(id>=0){select(id);drag=4;return;}
            if(draw&&p.count<LABEL_CAPACITY){insert(origin,e->modifiers()&Qt::ControlModifier);drag=3;return;}
        }
        start=end=anchor;idx=-1;drag=1;selectRange();update();
    }
    void mouseMoveEvent(QMouseEvent *e)override{
        if(!active)return;
        double t=timeAt(e->pos().x()),v=freqAt(e->pos().y());
        QString rpmStr=p.order>0?fmt(60*v/p.order,1)+" RPM":"— RPM";
        coordinate(fmt(t,5)+" s     "+fmt(v,1)+" Hz     "+rpmStr);
        if(drag==4&&(origin-e->pos()).manhattanLength()>3){checkpoint();drag=3;}
        if(drag==3&&idx>=0){
            if(wav.mono&&(e->modifiers()&Qt::ControlModifier))v=recording_peak(t,v);
            auto &a=p.labels[idx];a=Label{"point",t,t,v,0,a.smooth};start=end=t;
            prepare();select(idx);
        }else if(drag==1){start=std::min(anchor,t);end=std::max(anchor,t);selectRange();update();}
        else if(drag==2){
            double begin=pan+(origin.x()-e->pos().x())*(hi-lo)/(spec().width()-1);view(begin,begin+hi-lo);
        }
    }
    void mouseReleaseEvent(QMouseEvent*)override{if(drag==3)changed();drag=0;}
};

static QDoubleSpinBox *number(int decimals=6,double max=1e8){
    auto *s=new QDoubleSpinBox;
    s->setLocale(QLocale::c());s->setDecimals(decimals);s->setRange(0,max);s->setKeyboardTracking(false);
    s->setAccelerated(true);s->setSingleStep(.01);s->setMinimumWidth(85);
    return s;
}
static QComboBox *choices(QStringList opts){
    auto *b=new QComboBox;b->addItems(opts);return b;
}
static QLabel *hint(QString text){
    auto *l=new QLabel(text);l->setWordWrap(true);
    l->setForegroundRole(QPalette::PlaceholderText);
    return l;
}
struct Snapshot{ Project data; int current; };
struct CustomVoiceEntry{ QString path; VoiceProfile vp; };

class Editor : public QMainWindow {
public:
    Scope *scope=new Scope;
    Project &p=scope->p;
    int &id=scope->idx;
    double &a=scope->start,&b=scope->end;
    QTableWidget *list=new QTableWidget;
    QTabWidget *tabs=new QTabWidget;
    QComboBox *type=choices(titles),*band=new QComboBox,*fft=new QComboBox;
    QLabel *fftLabel=new QLabel("FFT size"),*synthLenLabel=new QLabel("Timeline (s)");
    QDoubleSpinBox *synthLen=number(2,600.0);
    QDoubleSpinBox *from=number(),*until=number(),*value=number(5),*aux=number(6);
    QLabel *valueLabel=new QLabel,*auxLabel=new QLabel,*length=new QLabel,*fitText=new QLabel;
    QLabel *coords=new QLabel,*info=new QLabel;
    QGroupBox *smoothGroup=new QGroupBox("Point smoothing");
    QSlider *slider=new QSlider(Qt::Horizontal);
    QSpinBox *amount=new QSpinBox;
    QCheckBox *ranges=new QCheckBox("Ranges only");
    QLineEdit *name=new QLineEdit;
    QComboBox *driveKind=new QComboBox,*speedMode=choices({"Unspecified","CAV (constant RPM)","CLV (constant linear)","ZCLV","P-CAV","Linear (tape)"});
    QLabel *propLabels[10];
    QLineEdit *props[10];
    QComboBox *act=choices({"Unspecified","Stepper","Voice coil","Sled + lens (optical)","Linear / capstan"}),
              *belt=choices({"Unspecified","Direct","Belt","Gear / leadscrew","Friction / capstan"}),
              *housing=choices({"Unspecified","Enclosed","Open","Cartridge / shutter","Tray / slot-load"}),
              *enclosure=new QComboBox;
    QSpinBox *poles=new QSpinBox;
    QAction *undo,*redo,*draw,*loop,*play,*trace,*save,*exportProfile;
    QPushButton *apply,*remove;
    QToolButton *customizeVoiceBtn=new QToolButton;
    QTimer tick;
    QComboBox *source=choices({"Recording","Synthesized","A/B compare"}),*voice=new QComboBox;
    QThread *worker=nullptr;
    Audition preview{};
    bool synthHalf=false;
    std::deque<Snapshot> past,future;
    bool busy=false,dirty=false,sliding=false,userVoice=false,hasProject=false;
    QString file,labels;

    /* Custom Voice Designer widgets & state */
    QVector<CustomVoiceEntry> customVoices;
    VoiceProfile designerVoice{};
    bool voiceBusy=false,voiceDraftActive=false,hasDll=false;
    QLineEdit *vId=new QLineEdit;
    QComboBox *vKind=new QComboBox,*vCloneSrc=new QComboBox;
    QLabel *vStatus=new QLabel;
    /* 18 motor/mech fields + 3 bearing fields + 6 gain fields */
    QLineEdit *vMotor[9];   /* rpm, inertia, voltage, max_current, winding_r, winding_l, torque_constant, supply_r, pole_pairs */
    QLineEdit *vMech[9];    /* max_velocity, inner_mm, outer_mm, track_pitch_mm, mounting, wear, imbalance, motor_exposure, wind_gain */
    QSpinBox *vBalls=new QSpinBox;
    QLineEdit *vBallRatio=new QLineEdit,*vContactAngle=new QLineEdit;
    QCheckBox *vFlags[6];
    QComboBox *vController=new QComboBox;
    QLineEdit *vGains[6];   /* motor, surface, step, slide, finish_mm, finish_gain */
    QTableWidget *vModes=new QTableWidget(12,3);
    QTableWidget *vOrders=new QTableWidget(6,3);

    Editor(){
        setWindowIcon(icon("hard_disk"));setAcceptDrops(true);resize(1340,840);
        auto *bar=addToolBar("Recording");bar->setIconSize(QSize(20,20));bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        auto *fm=menuBar()->addMenu("&File"),*em=menuBar()->addMenu("&Edit");
        auto *vm=menuBar()->addMenu("&View"),*tm=menuBar()->addMenu("&Transport");
        auto *mm=menuBar()->addMenu("&Model"),*help=menuBar()->addMenu("&Help");
        auto make=[&](QMenu *menu,QString text,QIcon ic,QKeySequence key,auto fn,bool tool=false){
            auto *ac=menu->addAction(ic,text);if(!key.isEmpty())ac->setShortcut(key);
            connect(ac,&QAction::triggered,this,fn);
            if(tool)bar->addAction(ac);
            return ac;
        };
        make(fm,"&New project (no WAV)",icon("new"),QKeySequence::New,[this]{newProject(10.0);},true);
        make(fm,"&Open WAV...",icon("browse"),QKeySequence::Open,[this]{openDialog();},true);
        make(fm,"Open &labels...",icon("general_sound"),{},[this]{loadDialog();});
        make(fm,"Import custom &voice...",icon("settings"),{},[this]{importVoiceDialog();});
        save=make(fm,"&Save labels",icon("floppy_35"),QKeySequence::Save,[this]{write(false);},true);
        make(fm,"Save labels &as...",{},QKeySequence::SaveAs,[this]{write(true);});
        fm->addSeparator();
        make(fm,"E&xit",{},QKeySequence::Quit,[this]{close();});
        undo=make(em,"&Undo",style()->standardIcon(QStyle::SP_ArrowBack),QKeySequence::Undo,[this]{history(false);});
        redo=make(em,"&Redo",style()->standardIcon(QStyle::SP_ArrowForward),QKeySequence::Redo,[this]{history(true);});
        make(em,"&Delete label",{},QKeySequence::Delete,[this]{erase();});
        bar->addSeparator();
        play=make(tm,"&Play",icon("run"),QKeySequence(Qt::Key_Space),[this]{playback();},true);
        loop=make(tm,"&Loop",style()->standardIcon(QStyle::SP_BrowserReload),QKeySequence("Ctrl+L"),[]{},true);
        loop->setCheckable(true);
        bar->addSeparator();
        make(vm,"Zoom &in",{},QKeySequence::ZoomIn,[this]{scope->zoom((scope->lo+scope->hi)*.5,.65);});
        make(vm,"Zoom &out",{},QKeySequence::ZoomOut,[this]{scope->zoom((scope->lo+scope->hi)*.5,1.55);});
        make(vm,"&Fit",style()->standardIcon(QStyle::SP_TitleBarMaxButton),QKeySequence("Ctrl+0"),[this]{scope->view(0,duration());},true);
        make(vm,"Zoom &selection",{},QKeySequence("Ctrl+J"),[this]{if(b>a)scope->view(a,b);},true);
        bar->addSeparator();
        draw=make(em,"&Draw curve",icon("record"),QKeySequence("Ctrl+D"),[this](bool on){drawing(on);},true);
        draw->setCheckable(true);
        make(em,"Leave drawing mode",{},QKeySequence("Esc"),[this]{drawing(false);stop();});
        trace=make(mm,"&Trace ramp",icon("performance"),QKeySequence("Ctrl+T"),[this]{runTrace();},true);
        exportProfile=make(mm,"&Export profile...",icon("export"),QKeySequence("Ctrl+E"),[this]{exportFile();},true);
        mm->addSeparator();
        make(mm,"&Drive properties",icon("settings"),{},[this]{tabs->setCurrentIndex(1);});
        make(mm,"Custom &voice designer",icon("sound"),{},[this]{tabs->setCurrentIndex(3);});
        make(help,"&Editing controls",{},QKeySequence::HelpContents,[this]{
            QMessageBox::information(this,"Editing controls",
            "Open a WAV recording, open a .labels file directly, or press Ctrl+N to create a new drive profile from scratch without a WAV.\n\n"
            "Drag across the timeline to select time. Use the wheel to zoom and right-drag to pan. Double-click a label row to play it, or select a label to edit it in the Label tab.\n\n"
            "Custom Voice Designer (Voice tab): clone any built-in DriveDynamics voice or design one from scratch with full motor/electrical, geometry, bearing, 12 resonance modes, and 6 shaft harmonic orders. Save .voice files to the voices/ folder to audition them right alongside built-in profiles, or copy a C snippet for ps_profiles.c.");});
        make(help,"About Drive Labeler",icon("hard_disk"),{},[this]{QMessageBox::about(this,"Drive Labeler","Standalone Qt recording, synthetic profile, and custom acoustic voice designer for the 86Box physical storage model (HDD, ST-506, Floppy, CD/DVD, Iomega Zip/Jaz, MO, Removable and Tape).\n\nGPL-2.0-or-later");});
        auto *split=new QSplitter;setCentralWidget(split);
        auto *left=new QSplitter(Qt::Vertical);split->addWidget(left);
        auto *top=new QWidget;auto *v=new QVBoxLayout(top);v->setContentsMargins(6,5,4,0);
        auto *opts=new QHBoxLayout;
        opts->addWidget(new QLabel("Frequency range"));
        for(int i:{400,800,1600,3200,6400,12000,24000})band->addItem(QString::number(i)+" Hz",i);
        band->setCurrentIndex(2);opts->addWidget(band);opts->addSpacing(8);
        opts->addWidget(fftLabel);
        for(int i:{1024,2048,4096,8192})fft->addItem(QString::number(i),i);
        fft->setCurrentIndex(2);opts->addWidget(fft);
        synthLen->setRange(0.5,600.0);synthLen->setSingleStep(1.0);synthLen->setValue(synthDuration);synthLen->setMinimumWidth(72);
        synthLen->setToolTip("Duration of the synthetic timeline when editing without a reference WAV.");
        opts->addWidget(synthLenLabel);opts->addWidget(synthLen);
        synthLenLabel->setVisible(false);synthLen->setVisible(false);
        opts->addSpacing(8);
        auto dll=QCoreApplication::applicationDirPath()+"/drivedynamics.dll";
        hasDll=audition_load(dll.toStdWString().c_str())!=0;
        if(hasDll){
            for(int i=0;const char *cn=audition_case(i);i++)enclosure->addItem(cn);
        }
        if(!enclosure->count())enclosure->addItem("bench");
        loadCustomVoiceLibrary();
        rebuildVoiceCombos(QString(),false);
        if(hasDll){
            int n=voice->findText("st3120a",Qt::MatchContains);
            if(n>=0)voice->setCurrentIndex(n);
        }
        source->setEnabled(voice->count()>0);voice->setEnabled(false);
        enclosure->setEnabled(hasDll);
        source->setToolTip(hasDll?"Synthesized auditions your profile through drivedynamics.dll (works with or without a WAV). A/B compares the recording against synthesis.":"Install a matching drivedynamics.dll beside Drive Labeler for preview.");
        voice->setToolTip("DriveDynamics mechanism or saved custom .voice for synthesis. Click Customize... to edit or design custom voices.");
        customizeVoiceBtn->setIcon(icon("settings"));
        customizeVoiceBtn->setText("Customize…");
        customizeVoiceBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        customizeVoiceBtn->setToolTip("Open the currently selected voice in the Custom Voice Designer tab.");
        opts->addWidget(new QLabel("Play"));opts->addWidget(source);opts->addWidget(voice);opts->addWidget(customizeVoiceBtn);opts->addStretch();
        connect(source,&QComboBox::currentIndexChanged,this,[this](int i){stop();voice->setEnabled(i!=0&&voice->count()>0);});
        connect(voice,&QComboBox::activated,this,[this]{userVoice=true;stop();});
        connect(voice,&QComboBox::currentIndexChanged,this,[this]{stop();});
        connect(customizeVoiceBtn,&QToolButton::clicked,this,[this]{openSelectedVoiceInDesigner();});
        connect(enclosure,&QComboBox::currentIndexChanged,this,[this]{stop();});
        connect(synthLen,&QDoubleSpinBox::valueChanged,this,[this](double sec){
            if(busy||wav.mono||!hasProject)return;
            double minEnd=0.5;
            for(int i=0;i<p.count;i++)minEnd=std::max(minEnd,p.labels[i].end);
            if(sec<minEnd){
                QSignalBlocker bl(synthLen);synthLen->setValue(minEnd);
                say(QString("Timeline cannot be shorter than the last label (%1 s).").arg(fmt(minEnd,3)));
                sec=minEnd;
            }
            stop();
            synthDuration=sec;
            if(a>sec)a=sec;
            if(b>sec)b=sec;
            scope->view(0,sec);setTimes();state();
        });
        opts->addWidget(length);v->addLayout(opts);
        auto *frame=new QFrame;frame->setFrameStyle(int(QFrame::StyledPanel)|int(QFrame::Sunken));
        auto *wrap=new QVBoxLayout(frame);wrap->setContentsMargins(0,0,0,0);wrap->addWidget(scope);
        v->addWidget(frame,1);left->addWidget(top);
        auto *bottom=new QWidget;v=new QVBoxLayout(bottom);v->setContentsMargins(6,0,4,4);
        auto *row=new QHBoxLayout;
        row->addWidget(new QLabel("Labels"));row->addStretch();row->addWidget(ranges);
        v->addLayout(row);v->addWidget(list);
        list->setColumnCount(7);
        list->setHorizontalHeaderLabels({"Event","Start (s)","End (s)","Length (ms)","Value / From","Aux / To","Smooth"});
        list->setSelectionBehavior(QAbstractItemView::SelectRows);list->setSelectionMode(QAbstractItemView::SingleSelection);
        list->setEditTriggers(QAbstractItemView::NoEditTriggers);
        list->setAlternatingRowColors(true);
        list->verticalHeader()->setDefaultSectionSize(24);list->verticalHeader()->setVisible(false);
        list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);list->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        left->addWidget(bottom);
        left->setSizes({465,245});left->setChildrenCollapsible(false);
        split->addWidget(tabs);split->setChildrenCollapsible(false);
        split->setStretchFactor(0,1);split->setSizes({890,440});

        /* Tab 0: Label */
        auto *ed=new QWidget;v=new QVBoxLayout(ed);
        auto *box=new QGroupBox("Label properties");auto *form=new QFormLayout(box);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->addRow("Type",type);form->addRow("Start (s)",from);form->addRow("End (s)",until);
        form->addRow(valueLabel,value);form->addRow(auxLabel,aux);
        v->addWidget(box);
        row=new QHBoxLayout;auto *add=new QPushButton(icon("new"),"Add");
        apply=new QPushButton("Update");remove=new QPushButton("Delete");
        row->addWidget(add);row->addWidget(apply);row->addWidget(remove);v->addLayout(row);
        auto *gain=new QVBoxLayout(smoothGroup);row=new QHBoxLayout;
        amount->setRange(0,100);amount->setSuffix("%");slider->setRange(0,100);
        slider->setTickPosition(QSlider::TicksBelow);slider->setTickInterval(25);
        row->addWidget(slider);row->addWidget(amount);gain->addLayout(row);
        fitText->setWordWrap(true);gain->addWidget(fitText);
        gain->addWidget(hint("0% holds the measured point. The first and last points stay fixed."));
        v->addWidget(smoothGroup);
        auto *tools=new QGroupBox("Curve tools");auto *l=new QVBoxLayout(tools);
        l->addWidget(new QLabel("Select a point to adjust smoothing."));
        l->addWidget(hint("To trace a WAV ridge, select a spin-up or spin-down label. Manual points stay in place."));
        auto *tr=new QToolButton;tr->setDefaultAction(trace);tr->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);l->addWidget(tr);
        v->addWidget(tools);v->addStretch();
        tabs->addTab(ed,icon("sound"),"Label");

        /* Tab 1: Drive */
        auto *drive=new QWidget;v=new QVBoxLayout(drive);
        box=new QGroupBox("Identification");form=new QFormLayout(box);
        for(int dk=0;dk<DL_KIND_COUNT;dk++)driveKind->addItem(kindIcon(dk),model_kind_title(dk),dk);
        form->addRow("Drive type",driveKind);
        form->addRow("Speed mode",speedMode);
        form->addRow("Model",name);name->setMaxLength(95);
        auto *defaultsBtn=new QPushButton("Load type defaults");
        defaultsBtn->setToolTip("Fill typical RPM, order, geometry and mechanical design defaults for the selected drive type without altering labels.");
        form->addRow("",defaultsBtn);
        QStringList propNames={"Rated RPM","Frequency order","Diameter (mm)","Platters","Heads","Cylinders","Inner radius (mm)","Outer radius (mm)","Media mass (g)","Form factor (in)"};
        for(int j=0;j<10;j++){
            if(j==2){v->addWidget(box);box=new QGroupBox("Physical geometry");form=new QFormLayout(box);}
            propLabels[j]=new QLabel(propNames[j]);
            props[j]=new QLineEdit;form->addRow(propLabels[j],props[j]);
        }
        v->addWidget(box);v->addWidget(hint("Leave unknown dimensions at zero. Order is the tracked frequency divided by shaft frequency."));
        auto *set=new QPushButton("Apply drive properties");v->addWidget(set);v->addStretch();
        tabs->addTab(drive,icon("hard_disk"),"Drive");

        /* Tab 2: Design */
        auto *hardware=new QWidget;v=new QVBoxLayout(hardware);
        box=new QGroupBox("Mechanical design");form=new QFormLayout(box);
        form->addRow("Actuator",act);form->addRow("Spindle drive",belt);form->addRow("Housing / load",housing);
        poles->setMaximum(2048);poles->setSpecialValueText("Unknown");form->addRow("Pole pairs",poles);
        form->addRow("Audition case",enclosure);
        v->addWidget(box);auto *set2=new QPushButton("Apply design");v->addWidget(set2);v->addStretch();
        tabs->addTab(hardware,icon("machine"),"Design");

        /* Tab 3: Custom Voice Designer */
        tabs->addTab(buildVoiceDesignerTab(),icon("settings"),"Voice");

        statusBar()->addPermanentWidget(coords);statusBar()->addPermanentWidget(info);
        connect(band,&QComboBox::currentIndexChanged,this,[this]{display();});
        connect(fft,&QComboBox::currentIndexChanged,this,[this]{display();});
        connect(driveKind,&QComboBox::currentIndexChanged,this,[this](int dk){
            updateKindLabels(dk);
            if(!busy&&!userVoice)selectDefaultVoice(dk);
        });
        connect(defaultsBtn,&QPushButton::clicked,this,[this]{loadTypeDefaults();});
        connect(set,&QPushButton::clicked,this,[this]{driveApply();});
        connect(set2,&QPushButton::clicked,this,[this]{driveApply();});
        connect(type,&QComboBox::currentIndexChanged,this,[this]{fieldType();});
        connect(add,&QPushButton::clicked,this,[this]{commit(false);});
        connect(apply,&QPushButton::clicked,this,[this]{commit(true);});
        connect(remove,&QPushButton::clicked,this,[this]{erase();});
        connect(ranges,&QCheckBox::toggled,this,[this]{refresh();});
        connect(list,&QTableWidget::currentCellChanged,this,[this](int r,int,int,int){
            if(!busy&&r>=0&&list->item(r,0))select(list->item(r,0)->data(Qt::UserRole).toInt());
        });
        connect(list,&QTableWidget::cellClicked,this,[this](int r,int){if(!busy&&list->item(r,0))select(list->item(r,0)->data(Qt::UserRole).toInt());});
        connect(list,&QTableWidget::cellDoubleClicked,this,[this]{stop();playback();});
        connect(slider,&QSlider::sliderPressed,this,[this]{sliding=false;});
        connect(slider,&QSlider::sliderReleased,this,[this]{sliding=false;});
        connect(slider,&QSlider::valueChanged,this,[this](int n){smooth(n);});
        connect(amount,&QSpinBox::valueChanged,this,[this](int n){smooth(n);});
        amount->setKeyboardTracking(false);
        connect(&tick,&QTimer::timeout,this,[this]{
            bool ab=wav.mono&&source->currentIndex()==2;
            scope->play=recording_position(!ab&&loop->isChecked());
            if(scope->play<0){
                if(ab&&(!synthHalf||loop->isChecked()))startAudio(!synthHalf);
                else stop();
            }
            else if(scope->play>scope->hi||scope->play<scope->lo)scope->view(scope->play,scope->play+scope->hi-scope->lo);
            scope->update();
        });
        scope->select=[this](int i){select(i);};
        scope->changed=[this]{refresh();};
        scope->checkpoint=[this]{push();};
        scope->coordinate=[this](QString s){coords->setText(s);};
        scope->requestOpen=[this]{openDialog();};
        scope->selectRange=[this]{
            list->clearSelection();tabs->setCurrentIndex(0);
            if(point(type->currentIndex()))type->setCurrentIndex(0);
            setTimes();smoothing();state();
        };
        initInitialDesignerVoice();
        driveFields();refresh();fieldType();statusBar()->showMessage("Open a WAV, open a .labels file, or press Ctrl+N to start without a WAV.");
    }

    /* ================= Custom Voice Designer ================= */
    QString voicesDirPath()const{
        return QCoreApplication::applicationDirPath()+"/voices";
    }
    static QString sanitizeVoiceId(const QString &raw){
        QString s=raw.trimmed();
        s.replace(QRegularExpression("[^A-Za-z0-9._-]+"),"-");
        s.remove(QRegularExpression("^-+|-+$"));
        if(s.size()>60)s=s.left(60);
        return s;
    }
    void loadCustomVoiceLibrary(){
        customVoices.clear();
        QDir dir(voicesDirPath());
        if(!dir.exists())return;
        QStringList files=dir.entryList({"*.voice"},QDir::Files,QDir::Name);
        for(const QString &fn:files){
            QString fp=dir.filePath(fn);
            VoiceProfile vp{};
            if(voice_profile_load(fp.toUtf8().constData(),&vp))
                customVoices.push_back({fp,vp});
        }
    }
    void rebuildVoiceCombos(const QString &selectText,bool keepDraft){
        QSignalBlocker b1(voice),b2(vCloneSrc);
        QString prevPlay=selectText.isEmpty()?voice->currentText():selectText;
        QString prevClone=vCloneSrc->currentText();
        voice->clear();
        vCloneSrc->clear();
        if(keepDraft&&voiceDraftActive){
            int dk=psKindToDl(designerVoice.config.kind);
            QString lbl=QString::fromUtf8(designerVoice.id)+" [designer]";
            voice->addItem(kindIcon(dk),lbl,dk);
            voice->setItemData(voice->count()-1,-2,Qt::UserRole+1);
        }
        for(int i=0;i<customVoices.size();i++){
            const auto &e=customVoices[i];
            int dk=psKindToDl(e.vp.config.kind);
            QString lbl=QString::fromUtf8(e.vp.id)+" [custom]";
            voice->addItem(kindIcon(dk),lbl,dk);
            voice->setItemData(voice->count()-1,i,Qt::UserRole+1);
            vCloneSrc->addItem(kindIcon(dk),lbl,i);
        }
        if(hasDll){
            for(int i=0;const char *nm=audition_profile(i);i++){
                int dk=audition_profile_kind(nm);
                voice->addItem(kindIcon(dk),nm,dk);
                voice->setItemData(voice->count()-1,-1,Qt::UserRole+1);
                vCloneSrc->addItem(kindIcon(dk),nm,-1);
            }
        }
        int idx=prevPlay.isEmpty()?-1:voice->findText(prevPlay,Qt::MatchExactly);
        if(idx>=0)voice->setCurrentIndex(idx);
        else if(voice->count()>0)voice->setCurrentIndex(0);
        int cidx=prevClone.isEmpty()?-1:vCloneSrc->findText(prevClone,Qt::MatchExactly);
        if(cidx>=0)vCloneSrc->setCurrentIndex(cidx);
        else if(vCloneSrc->count()>0){
            int st=vCloneSrc->findText("st3120a",Qt::MatchContains);
            vCloneSrc->setCurrentIndex(st>=0?st:0);
        }
    }
    QWidget *buildVoiceDesignerTab(){
        auto *root=new QWidget;
        auto *vl=new QVBoxLayout(root);vl->setContentsMargins(6,6,6,6);vl->setSpacing(6);

        if(hasDll&&!audition_supports_custom_voice()){
            auto *warn=new QLabel("Note: installed drivedynamics.dll does not export ps_set_voice(). Rebuild/update drivedynamics.dll to audition custom voices.");
            warn->setWordWrap(true);
            warn->setStyleSheet("color:#b04020;font-weight:bold;");
            vl->addWidget(warn);
        }

        auto *head=new QGroupBox("Custom voice profile");
        auto *hf=new QFormLayout(head);
        vId->setMaxLength(63);vId->setPlaceholderText("e.g. my-seagate-custom");
        for(int i=0;i<PS_KIND_COUNT;i++)vKind->addItem(kindIcon(psKindToDl(i)),psKindTitles[i],i);
        hf->addRow("Voice ID",vId);
        hf->addRow("Engine family",vKind);
        auto *cloneRow=new QHBoxLayout;
        auto *cloneBtn=new QPushButton("Clone");
        cloneBtn->setToolTip("Load all motor, mechanics, bearing, 12 resonance modes, and 6 shaft harmonic orders from the selected profile.");
        cloneRow->addWidget(vCloneSrc,1);cloneRow->addWidget(cloneBtn);
        hf->addRow("Start from",cloneRow);
        vl->addWidget(head);

        auto *btnRow1=new QHBoxLayout;
        auto *useBtn=new QPushButton(icon("run"),"Use & test");
        useBtn->setToolTip("Apply these designer settings for Play and audition immediately (if a project is active).");
        auto *saveVoiceBtn=new QPushButton(icon("floppy_35"),"Save");
        saveVoiceBtn->setToolTip("Save this custom voice to voices/<id>.voice so it appears in the Play voice list.");
        auto *delVoiceBtn=new QPushButton("Delete");
        delVoiceBtn->setToolTip("Delete the saved .voice file matching this Voice ID from voices/.");
        btnRow1->addWidget(useBtn);btnRow1->addWidget(saveVoiceBtn);btnRow1->addWidget(delVoiceBtn);
        vl->addLayout(btnRow1);

        auto *btnRow2=new QHBoxLayout;
        auto *impBtn=new QPushButton("Import .voice…");
        auto *expBtn=new QPushButton("Export .voice…");
        auto *copyCBtn=new QPushButton("Copy C snippet");
        copyCBtn->setToolTip("Copy a ready-to-paste ps_profiles.c voice table + ps_profile_config() snippet to the clipboard.");
        btnRow2->addWidget(impBtn);btnRow2->addWidget(expBtn);btnRow2->addWidget(copyCBtn);
        vl->addLayout(btnRow2);

        auto *vTabs=new QTabWidget;
        /* Sub-tab 1: Motor & Mechanics */
        auto *mmScroll=new QScrollArea;mmScroll->setWidgetResizable(true);mmScroll->setFrameShape(QFrame::NoFrame);
        auto *mmPage=new QWidget;auto *mml=new QVBoxLayout(mmPage);mml->setContentsMargins(2,4,6,4);
        auto *gMotor=new QGroupBox("Spindle & electrical");auto *fm=new QFormLayout(gMotor);
        QStringList motorLbls={
            "Nominal RPM (60..18000)","Rotor inertia (kg·m²)","Bus voltage (V)","Max current (A)",
            "Winding R (Ω)","Winding L (H)","Torque constant (N·m/A)","Supply R (Ω)","Pole pairs (1..32)"
        };
        for(int i=0;i<9;i++){vMotor[i]=new QLineEdit;fm->addRow(motorLbls[i],vMotor[i]);}
        mml->addWidget(gMotor);

        auto *gMech=new QGroupBox("Geometry & acoustic coupling");auto *fme=new QFormLayout(gMech);
        QStringList mechLbls={
            "Max velocity (mm/s)","Inner radius (mm)","Outer radius (mm)","Track pitch (mm)",
            "Mounting (0..1)","Wear (0..1)","Imbalance (0..1)","Motor exposure (0..1)","Wind / airflow gain (0..4)"
        };
        for(int i=0;i<9;i++){vMech[i]=new QLineEdit;fme->addRow(mechLbls[i],vMech[i]);}
        mml->addWidget(gMech);

        auto *gBear=new QGroupBox("Rolling bearing model");auto *fb=new QFormLayout(gBear);
        vBalls->setRange(0,24);vBalls->setSpecialValueText("0 (statistical)");
        fb->addRow("Ball count (0 or 3..24)",vBalls);
        fb->addRow("Ball ratio (d / Dp)",vBallRatio);
        fb->addRow("Contact angle (rad)",vContactAngle);
        mml->addWidget(gBear);

        auto *gFlags=new QGroupBox("Mechanism flags");auto *fl=new QGridLayout(gFlags);
        const QStringList flagNames={"Soft carriage","Index recalibration","Single Hall sensor","Quick tray","Slim start","Self-bias braking"};
        for(int i=0;i<flagNames.size();i++){vFlags[i]=new QCheckBox(flagNames[i]);fl->addWidget(vFlags[i],i/2,i%2);}
        vController->addItem("Generic",PS_MFM_GENERIC);
        vController->addItem("Seagate ST-412",PS_MFM_ST412);
        vController->addItem("Seagate ST-225",PS_MFM_ST225);
        vController->addItem("Seagate ST-251",PS_MFM_ST251);
        vController->addItem("MiniScribe 4020",PS_MFM_M4020);
        vController->addItem("MiniScribe 8425",PS_MFM_M8425);
        fl->addWidget(new QLabel("MFM controller"),3,0);
        fl->addWidget(vController,3,1);
        mml->addWidget(gFlags);
        mml->addStretch();
        mmScroll->setWidget(mmPage);
        vTabs->addTab(mmScroll,"Motor && Mech");

        /* Sub-tab 2: 12 Structural Resonance Modes & Gains */
        auto *modesPage=new QWidget;auto *mdl=new QVBoxLayout(modesPage);mdl->setContentsMargins(2,4,2,2);
        auto *gGain=new QGroupBox("Acoustic radiation & finish");auto *gg=new QGridLayout(gGain);
        QStringList gainLbls={"Motor gain","Surface gain","Step gain","Slide gain","Finish (mm)","Finish gain"};
        for(int i=0;i<6;i++){
            vGains[i]=new QLineEdit;
            gg->addWidget(new QLabel(gainLbls[i]),i/2,(i%2)*2);
            gg->addWidget(vGains[i],i/2,(i%2)*2+1);
        }
        mdl->addWidget(gGain);
        vModes->setHorizontalHeaderLabels({"Freq (Hz)","Weight","Decay (ms)"});
        vModes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        vModes->verticalHeader()->setDefaultSectionSize(22);
        vModes->setAlternatingRowColors(true);
        vModes->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed|QAbstractItemView::AnyKeyPressed);
        for(int i=0;i<12;i++){
            vModes->setVerticalHeaderItem(i,new QTableWidgetItem(QString::number(i+1)));
            for(int c=0;c<3;c++){
                auto *it=new QTableWidgetItem("0");it->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
                vModes->setItem(i,c,it);
            }
        }
        mdl->addWidget(vModes,1);
        auto *mTools=new QHBoxLayout;
        auto *sortModes=new QPushButton("Sort by Hz");
        auto *pitchDown=new QPushButton("Hz ×0.95");
        auto *pitchUp=new QPushButton("Hz ×1.05");
        mTools->addWidget(sortModes);mTools->addWidget(pitchDown);mTools->addWidget(pitchUp);
        mdl->addLayout(mTools);
        mdl->addWidget(hint("12 modal resonators: Freq 20..24000 Hz, Weight -10..10, Decay 0.2..500 ms."));
        vTabs->addTab(modesPage,"Modes (12)");

        /* Sub-tab 3: 6 Shaft Harmonic Orders */
        auto *ordPage=new QWidget;auto *ol=new QVBoxLayout(ordPage);ol->setContentsMargins(2,4,2,2);
        vOrders->setHorizontalHeaderLabels({"Order (×shaft)","Level","Hz @ RPM"});
        vOrders->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        vOrders->verticalHeader()->setDefaultSectionSize(24);
        vOrders->setAlternatingRowColors(true);
        vOrders->setEditTriggers(QAbstractItemView::DoubleClicked|QAbstractItemView::EditKeyPressed|QAbstractItemView::AnyKeyPressed);
        for(int i=0;i<6;i++){
            vOrders->setVerticalHeaderItem(i,new QTableWidgetItem(QString::number(i+1)));
            for(int c=0;c<3;c++){
                auto *it=new QTableWidgetItem(c==2?"—":"0");it->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
                if(c==2)it->setFlags(it->flags()&~Qt::ItemIsEditable);
                vOrders->setItem(i,c,it);
            }
        }
        ol->addWidget(vOrders);
        ol->addWidget(hint("Shaft harmonic tones locked to spindle RPM (Order 0..1000, Level -2..2). Set Order=0 or Level=0 to mute a slot. Examples: 1 = shaft fundamental, 2 = 2×, 12 = 12-pole commutation."));
        ol->addStretch();
        vTabs->addTab(ordPage,"Orders (6)");

        vl->addWidget(vTabs,1);
        vStatus->setWordWrap(true);vStatus->setForegroundRole(QPalette::PlaceholderText);
        vl->addWidget(vStatus);

        connect(cloneBtn,&QPushButton::clicked,this,[this]{cloneSelectedSourceVoice();});
        connect(useBtn,&QPushButton::clicked,this,[this]{applyDesignerVoice(true);});
        connect(saveVoiceBtn,&QPushButton::clicked,this,[this]{saveDesignerVoice();});
        connect(delVoiceBtn,&QPushButton::clicked,this,[this]{deleteDesignerVoice();});
        connect(impBtn,&QPushButton::clicked,this,[this]{importVoiceDialog();});
        connect(expBtn,&QPushButton::clicked,this,[this]{exportVoiceDialog();});
        connect(copyCBtn,&QPushButton::clicked,this,[this]{copyVoiceCSnippet();});
        connect(vController,&QComboBox::currentIndexChanged,this,[this]{markDesignerEdited();});
        connect(vKind,&QComboBox::currentIndexChanged,this,[this](int k){
            vController->setEnabled(k==PS_ST506);
            vFlags[5]->setEnabled(k==PS_ST506 || k==PS_HDD);
            tabs->setTabIcon(3,kindIcon(psKindToDl(k)));
            markDesignerEdited();
        });
        connect(vMotor[0],&QLineEdit::editingFinished,this,[this]{refreshOrderHzColumn();markDesignerEdited();});
        for(int i=1;i<9;i++)connect(vMotor[i],&QLineEdit::editingFinished,this,[this]{markDesignerEdited();});
        for(int i=0;i<9;i++)connect(vMech[i],&QLineEdit::editingFinished,this,[this]{markDesignerEdited();});
        connect(vBalls,&QSpinBox::valueChanged,this,[this]{markDesignerEdited();});
        connect(vBallRatio,&QLineEdit::editingFinished,this,[this]{markDesignerEdited();});
        connect(vContactAngle,&QLineEdit::editingFinished,this,[this]{markDesignerEdited();});
        for(auto *flag:vFlags)connect(flag,&QCheckBox::toggled,this,[this]{markDesignerEdited();});
        for(int i=0;i<6;i++)connect(vGains[i],&QLineEdit::editingFinished,this,[this]{markDesignerEdited();});
        connect(vModes,&QTableWidget::itemChanged,this,[this]{if(!voiceBusy)markDesignerEdited();});
        connect(vOrders,&QTableWidget::itemChanged,this,[this](QTableWidgetItem *it){
            if(!voiceBusy&&it&&it->column()<2){refreshOrderHzColumn();markDesignerEdited();}
        });
        connect(sortModes,&QPushButton::clicked,this,[this]{sortDesignerModes();});
        connect(pitchDown,&QPushButton::clicked,this,[this]{scaleDesignerModes(0.95);});
        connect(pitchUp,&QPushButton::clicked,this,[this]{scaleDesignerModes(1.05);});
        return root;
    }
    void initInitialDesignerVoice(){
        VoiceProfile vp=fallbackVoiceProfile();
        if(hasDll){
            QString initName=voice->currentText();
            int cidx=voice->currentData(Qt::UserRole+1).toInt();
            if(cidx>=0&&cidx<customVoices.size())vp=customVoices[cidx].vp;
            else if(!initName.isEmpty()&&audition_inspect_profile(initName.toUtf8().constData(),&vp)){}
            else audition_inspect_profile("seagate-st3120a",&vp);
        }
        populateVoiceUi(vp);
    }
    void populateVoiceUi(const VoiceProfile &vp){
        voiceBusy=true;
        designerVoice=vp;
        vId->setText(QString::fromUtf8(vp.id));
        vKind->setCurrentIndex(int(vp.config.kind<PS_KIND_COUNT?vp.config.kind:PS_HDD));
        tabs->setTabIcon(3,kindIcon(psKindToDl(vp.config.kind)));
        const ps_config &c=vp.config;
        const ps_voice_spec &v=vp.voice;
        double mv[9]={c.nominal_rpm,c.inertia,c.voltage,c.max_current,c.winding_r,c.winding_l,c.torque_constant,c.supply_r,c.pole_pairs};
        for(int i=0;i<9;i++)vMotor[i]->setText(fmtG(mv[i],QLocale::FloatingPointShortest));
        double mev[9]={c.max_velocity,c.inner_mm,c.outer_mm,c.track_pitch_mm,c.mounting,c.wear,c.imbalance,c.motor_exposure,c.wind_gain};
        for(int i=0;i<9;i++)vMech[i]->setText(fmtG(mev[i],QLocale::FloatingPointShortest));
        vBalls->setValue(int(c.balls));
        vBallRatio->setText(fmtG(c.ball_ratio,QLocale::FloatingPointShortest));
        vContactAngle->setText(fmtG(c.contact_angle,QLocale::FloatingPointShortest));
        const int fl[]={v.soft_carriage,v.index_recal,v.single_hall,v.quick_tray,v.slim_start,v.self_bias};
        for(int i=0;i<6;i++)vFlags[i]->setChecked(fl[i]!=0);
        vController->setCurrentIndex(vController->findData(int(v.mfm_controller)));
        vController->setEnabled(c.kind==PS_ST506);
        vFlags[5]->setEnabled(c.kind==PS_ST506 || c.kind==PS_HDD);
        double gv[6]={v.motor,v.surface,v.step,v.slide,v.finish_mm,v.finish_gain};
        for(int i=0;i<6;i++)vGains[i]->setText(fmtG(gv[i],QLocale::FloatingPointShortest));
        for(int i=0;i<12;i++){
            vModes->item(i,0)->setText(fmtG(v.hz[i],QLocale::FloatingPointShortest));
            vModes->item(i,1)->setText(fmtG(v.weight[i],QLocale::FloatingPointShortest));
            vModes->item(i,2)->setText(fmtG(v.decay_ms[i],QLocale::FloatingPointShortest));
        }
        for(int i=0;i<6;i++){
            vOrders->item(i,0)->setText(fmtG(v.order[i],QLocale::FloatingPointShortest));
            vOrders->item(i,1)->setText(fmtG(v.level[i],QLocale::FloatingPointShortest));
        }
        voiceBusy=false;
        refreshOrderHzColumn();
        vStatus->setText(QString("Loaded '%1' (%2 RPM, 12 modes, 6 orders).").arg(QString::fromUtf8(vp.id),fmtG(c.nominal_rpm,6)));
    }
    void refreshOrderHzColumn(){
        voiceBusy=true;
        double rpm=0;
        bool hasRpm=parseNum(vMotor[0]->text(),rpm)&&rpm>0;
        for(int i=0;i<6;i++){
            double ord=0;
            bool ok=parseNum(vOrders->item(i,0)->text(),ord)&&ord>0&&hasRpm;
            vOrders->item(i,2)->setText(ok?fmt(rpm*ord/60.0,1)+" Hz":"—");
        }
        voiceBusy=false;
    }
    void markDesignerEdited(){
        if(voiceBusy)return;
        if(voice->currentData(Qt::UserRole+1).toInt()==-2){
            stop();free(preview.pcm);preview.pcm=nullptr;
        }
        vStatus->setText("Modified — click 'Use & test' to audition or 'Save' to add to your custom voice library.");
    }
    QString readVoiceFromUi(VoiceProfile &vp)const{
        memset(&vp,0,sizeof(vp));
        QString idStr=sanitizeVoiceId(vId->text());
        if(idStr.isEmpty())return "Enter a Voice ID (letters, numbers, dashes or underscores).";
        QByteArray idUtf=idStr.toUtf8();
        if(idUtf.size()>=int(sizeof(vp.id)))return "Voice ID must be under 64 characters.";
        strcpy(vp.id,idUtf.constData());
        ps_config &c=vp.config;
        ps_voice_spec &v=vp.voice;
        c.kind=uint32_t(vKind->currentData().toInt());
        c.sample_rate=AUDITION_RATE;c.seed=1;c.fidelity=PS_DETAILED;c.profile=0;
        double mv[9],mev[9],gv[6];
        for(int i=0;i<9;i++)if(!parseNum(vMotor[i]->text(),mv[i]))return QString("Motor field #%1 is not a valid number.").arg(i+1);
        for(int i=0;i<9;i++)if(!parseNum(vMech[i]->text(),mev[i]))return QString("Mechanics field #%1 is not a valid number.").arg(i+1);
        c.nominal_rpm=mv[0];c.inertia=mv[1];c.voltage=mv[2];c.max_current=mv[3];
        c.winding_r=mv[4];c.winding_l=mv[5];c.torque_constant=mv[6];c.supply_r=mv[7];c.pole_pairs=mv[8];
        c.max_velocity=mev[0];c.inner_mm=mev[1];c.outer_mm=mev[2];c.track_pitch_mm=mev[3];
        c.mounting=mev[4];c.wear=mev[5];c.imbalance=mev[6];c.motor_exposure=mev[7];c.wind_gain=mev[8];
        c.balls=uint32_t(vBalls->value());
        if(!parseNum(vBallRatio->text(),c.ball_ratio))return "Ball ratio is not a valid number.";
        if(!parseNum(vContactAngle->text(),c.contact_angle))return "Contact angle is not a valid number.";
        if(c.nominal_rpm<60||c.nominal_rpm>18000)return "Nominal RPM must be between 60 and 18000.";
        if(c.inertia<1e-7||c.inertia>0.1)return "Rotor inertia must be between 1e-7 and 0.1 kg·m².";
        if(c.voltage<1||c.voltage>48)return "Bus voltage must be between 1 and 48 V.";
        if(c.max_current<0.01||c.max_current>12)return "Max current must be between 0.01 and 12 A.";
        if(c.winding_r<0.01||c.winding_r>150)return "Winding R must be between 0.01 and 150 Ω.";
        if(c.winding_l<1e-6||c.winding_l>1)return "Winding L must be between 1e-6 and 1 H.";
        if(c.torque_constant<0.0001||c.torque_constant>0.25)return "Torque constant must be between 0.0001 and 0.25 N·m/A.";
        if(c.supply_r<0||c.supply_r>5)return "Supply R must be between 0 and 5 Ω.";
        if(c.pole_pairs<1||c.pole_pairs>32)return "Pole pairs must be between 1 and 32.";
        if(c.max_velocity<1||c.max_velocity>5000)return "Max velocity must be between 1 and 5000 mm/s.";
        if(c.inner_mm<1||c.inner_mm>120)return "Inner radius must be between 1 and 120 mm.";
        if(c.outer_mm<c.inner_mm+0.01||c.outer_mm>200)return "Outer radius must be at least inner radius + 0.01 mm (max 200 mm).";
        if(c.track_pitch_mm<0.00001||c.track_pitch_mm>2)return "Track pitch must be between 0.00001 and 2 mm.";
        if(c.mounting<0||c.mounting>1||c.wear<0||c.wear>1||c.imbalance<0||c.imbalance>1||c.motor_exposure<0||c.motor_exposure>1)
            return "Mounting, wear, imbalance, and motor exposure must be between 0 and 1.";
        if(c.wind_gain<0||c.wind_gain>4)return "Wind gain must be between 0 and 4.";
        if(c.balls!=0){
            if(c.balls<3||c.balls>24)return "Ball count must be 0 (statistical) or 3..24.";
            double maxRatio=std::sin(3.14159265358979323846/c.balls);
            if(c.ball_ratio<0.02||c.ball_ratio>maxRatio)
                return QString("Ball ratio must be between 0.02 and %1 for %2 balls.").arg(fmt(maxRatio,4)).arg(c.balls);
            if(c.contact_angle<0||c.contact_angle>1.3)return "Contact angle must be between 0 and 1.3 rad.";
        }
        for(int i=0;i<6;i++)if(!parseNum(vGains[i]->text(),gv[i]))return QString("Radiation gain field #%1 is not a valid number.").arg(i+1);
        v.kind=c.kind;v.rpm=c.nominal_rpm;
        v.motor=gv[0];v.surface=gv[1];v.step=gv[2];v.slide=gv[3];v.finish_mm=gv[4];v.finish_gain=gv[5];
        if(v.motor<0||v.motor>10||v.surface<0||v.surface>10||v.step<0||v.step>10||v.slide<0||v.slide>10)
            return "Motor, surface, step, and slide gains must be between 0 and 10.";
        if(v.finish_mm<0.0005||v.finish_mm>5)return "Finish (mm) must be between 0.0005 and 5.";
        if(v.finish_gain<0||v.finish_gain>2)return "Finish gain must be between 0 and 2.";
        v.soft_carriage=vFlags[0]->isChecked()?1:0;
        v.index_recal=vFlags[1]->isChecked()?1:0;
        v.single_hall=vFlags[2]->isChecked()?1:0;
        v.quick_tray=vFlags[3]->isChecked()?1:0;
        v.slim_start=vFlags[4]->isChecked()?1:0;
        v.self_bias=(c.kind==PS_ST506 || c.kind==PS_HDD) && vFlags[5]->isChecked();
        if(c.kind==PS_ST506)v.mfm_controller=vController->currentData().toUInt();
        for(int i=0;i<12;i++){
            if(!parseNum(vModes->item(i,0)->text(),v.hz[i])||v.hz[i]<20||v.hz[i]>24000)
                return QString("Mode %1 frequency must be between 20 and 24000 Hz.").arg(i+1);
            if(!parseNum(vModes->item(i,1)->text(),v.weight[i])||v.weight[i]<-10||v.weight[i]>10)
                return QString("Mode %1 weight must be between -10 and 10.").arg(i+1);
            if(!parseNum(vModes->item(i,2)->text(),v.decay_ms[i])||v.decay_ms[i]<0.2||v.decay_ms[i]>500)
                return QString("Mode %1 decay must be between 0.2 and 500 ms.").arg(i+1);
        }
        for(int i=0;i<6;i++){
            if(!parseNum(vOrders->item(i,0)->text(),v.order[i])||v.order[i]<0||v.order[i]>1000)
                return QString("Order %1 multiplier must be between 0 and 1000.").arg(i+1);
            if(!parseNum(vOrders->item(i,1)->text(),v.level[i])||v.level[i]<-2||v.level[i]>2)
                return QString("Order %1 level must be between -2 and 2.").arg(i+1);
        }
        if(!voice_profile_valid(&vp))return "Custom voice parameters failed engine validation.";
        return QString();
    }
    void openSelectedVoiceInDesigner(){
        int cidx=voice->currentData(Qt::UserRole+1).toInt();
        if(cidx==-2){
            tabs->setCurrentIndex(3);return;
        }
        if(cidx>=0&&cidx<customVoices.size()){
            populateVoiceUi(customVoices[cidx].vp);
            tabs->setCurrentIndex(3);return;
        }
        QString nm=voice->currentText();
        VoiceProfile vp{};
        if(hasDll&&!nm.isEmpty()&&audition_inspect_profile(nm.toUtf8().constData(),&vp)){
            populateVoiceUi(vp);
        }
        tabs->setCurrentIndex(3);
    }
    void cloneSelectedSourceVoice(){
        if(!vCloneSrc->count())return;
        int cidx=vCloneSrc->currentData().toInt();
        VoiceProfile vp{};
        if(cidx>=0&&cidx<customVoices.size()){
            vp=customVoices[cidx].vp;
            QString copyId=sanitizeVoiceId(QString::fromUtf8(vp.id)+"-copy");
            qstrncpy(vp.id,copyId.toUtf8().constData(),sizeof(vp.id));
            populateVoiceUi(vp);
            return;
        }
        QString nm=vCloneSrc->currentText();
        if(!hasDll||!audition_inspect_profile(nm.toUtf8().constData(),&vp))
            return error("Could not inspect profile '"+nm+"'. Check that drivedynamics.dll is up to date.");
        populateVoiceUi(vp);
    }
    void sortDesignerModes(){
        struct ModeRow{double hz,w,d;};
        QVector<ModeRow> rows;
        for(int i=0;i<12;i++){
            double hz=100*(i+1),w=0,d=10;
            parseNum(vModes->item(i,0)->text(),hz);
            parseNum(vModes->item(i,1)->text(),w);
            parseNum(vModes->item(i,2)->text(),d);
            rows.push_back({hz,w,d});
        }
        std::sort(rows.begin(),rows.end(),[](const ModeRow &x,const ModeRow &y){return x.hz<y.hz;});
        voiceBusy=true;
        for(int i=0;i<12;i++){
            vModes->item(i,0)->setText(fmtG(rows[i].hz,7));
            vModes->item(i,1)->setText(fmtG(rows[i].w,7));
            vModes->item(i,2)->setText(fmtG(rows[i].d,7));
        }
        voiceBusy=false;
        markDesignerEdited();
    }
    void scaleDesignerModes(double factor){
        voiceBusy=true;
        for(int i=0;i<12;i++){
            double hz=0;
            if(parseNum(vModes->item(i,0)->text(),hz)){
                hz=lohi(hz*factor,20.0,24000.0);
                vModes->item(i,0)->setText(fmtG(hz,7));
            }
        }
        voiceBusy=false;
        markDesignerEdited();
    }
    void applyDesignerVoice(bool playNow){
        VoiceProfile vp{};
        QString err=readVoiceFromUi(vp);
        if(!err.isEmpty())return error(err);
        designerVoice=vp;
        voiceDraftActive=true;
        userVoice=true;
        QString draftLbl=QString::fromUtf8(vp.id)+" [designer]";
        rebuildVoiceCombos(draftLbl,true);
        stop();free(preview.pcm);preview.pcm=nullptr;
        if(hasDll&&source->currentIndex()==0){
            QSignalBlocker bl(source);source->setCurrentIndex(1);
        }
        syncSourceModes();
        vStatus->setText("Active for Play as '"+draftLbl+"'.");
        say("Custom voice '"+QString::fromUtf8(vp.id)+"' active for Synthesized playback.");
        if(playNow&&hasProject&&hasDll)playback();
    }
    void saveDesignerVoice(){
        VoiceProfile vp{};
        QString err=readVoiceFromUi(vp);
        if(!err.isEmpty())return error(err);
        QString cleanId=sanitizeVoiceId(QString::fromUtf8(vp.id));
        qstrncpy(vp.id,cleanId.toUtf8().constData(),sizeof(vp.id));
        vId->setText(cleanId);
        QDir dir(voicesDirPath());
        if(!dir.exists()&&!dir.mkpath("."))return error("Could not create voices folder: "+dir.absolutePath());
        QString outPath=dir.filePath(cleanId+".voice");
        if(!voice_profile_save(outPath.toUtf8().constData(),&vp))
            return error("Could not save custom voice to "+outPath);
        designerVoice=vp;
        voiceDraftActive=false;
        userVoice=true;
        loadCustomVoiceLibrary();
        QString customLbl=cleanId+" [custom]";
        rebuildVoiceCombos(customLbl,false);
        stop();free(preview.pcm);preview.pcm=nullptr;
        syncSourceModes();
        vStatus->setText("Saved "+outPath);
        say("Saved custom voice '"+cleanId+"' to voices/.");
    }
    void deleteDesignerVoice(){
        QString cleanId=sanitizeVoiceId(vId->text());
        if(cleanId.isEmpty())return;
        QString target=QDir(voicesDirPath()).filePath(cleanId+".voice");
        if(!QFile::exists(target))return say("No saved file found for '"+cleanId+"' in voices/.");
        if(QMessageBox::question(this,"Delete custom voice","Delete saved custom voice '"+cleanId+"'?",
                                 QMessageBox::Yes|QMessageBox::No)!=QMessageBox::Yes)return;
        QFile::remove(target);
        loadCustomVoiceLibrary();
        rebuildVoiceCombos(QString(),voiceDraftActive);
        stop();free(preview.pcm);preview.pcm=nullptr;
        syncSourceModes();
        vStatus->setText("Deleted '"+cleanId+".voice'.");
        say("Deleted custom voice '"+cleanId+"'.");
    }
    void importVoiceFile(const QString &path){
        VoiceProfile vp{};
        if(!voice_profile_load(path.toUtf8().constData(),&vp))
            return error("Could not load custom voice file: "+path);
        populateVoiceUi(vp);
        voiceDraftActive=true;
        userVoice=true;
        QString draftLbl=QString::fromUtf8(vp.id)+" [designer]";
        rebuildVoiceCombos(draftLbl,true);
        tabs->setCurrentIndex(3);
        syncSourceModes();
        say("Imported custom voice '"+QString::fromUtf8(vp.id)+"'. Click Save to add it permanently to voices/.");
    }
    void importVoiceDialog(){
        QString path=QFileDialog::getOpenFileName(this,"Import custom voice",voicesDirPath(),"Drive voices (*.voice)");
        if(!path.isEmpty())importVoiceFile(path);
    }
    void exportVoiceDialog(){
        VoiceProfile vp{};
        QString err=readVoiceFromUi(vp);
        if(!err.isEmpty())return error(err);
        QString def=QDir(voicesDirPath()).filePath(sanitizeVoiceId(QString::fromUtf8(vp.id))+".voice");
        QString path=QFileDialog::getSaveFileName(this,"Export custom voice",def,"Drive voices (*.voice)");
        if(path.isEmpty())return;
        if(!path.endsWith(".voice",Qt::CaseInsensitive))path+=".voice";
        if(!voice_profile_save(path.toUtf8().constData(),&vp))return error("Could not write "+path);
        vStatus->setText("Exported "+path);
        say("Exported custom voice to "+path);
    }
    void copyVoiceCSnippet(){
        VoiceProfile vp{};
        QString err=readVoiceFromUi(vp);
        if(!err.isEmpty())return error(err);
        char buf[4096];
        if(!voice_profile_format_c(&vp,buf,int(sizeof(buf))))return error("Could not format C snippet.");
        QApplication::clipboard()->setText(QString::fromUtf8(buf));
        vStatus->setText("Copied ps_profiles.c snippet to clipboard.");
        say("Copied C voice snippet for '"+QString::fromUtf8(vp.id)+"' to clipboard.");
    }

    void syncSourceModes(){
        bool hasWav=wav.mono!=nullptr;
        bool canSynth=hasDll&&voice->count()>0;
        if(auto *m=qobject_cast<QStandardItemModel*>(source->model())){
            if(auto *it=m->item(0))it->setEnabled(hasWav);
            if(auto *it=m->item(1))it->setEnabled(canSynth);
            if(auto *it=m->item(2))it->setEnabled(hasWav&&canSynth);
        }
        source->setEnabled(canSynth&&(hasWav||hasProject));
        if(!hasWav&&hasProject&&canSynth&&source->currentIndex()!=1){
            QSignalBlocker bl(source);
            source->setCurrentIndex(1);
        } else if(hasWav&&!canSynth&&source->currentIndex()!=0){
            QSignalBlocker bl(source);
            source->setCurrentIndex(0);
        }
        voice->setEnabled(canSynth&&source->currentIndex()!=0);
        bool synthUi=hasProject&&!hasWav;
        fftLabel->setVisible(!synthUi);fft->setVisible(!synthUi);
        synthLenLabel->setVisible(synthUi);synthLen->setVisible(synthUi);
        if(synthUi){QSignalBlocker bl(synthLen);synthLen->setValue(synthDuration);}
    }
    void selectDefaultVoice(int dk){
        if(!voice->count())return;
        QString def=model_kind_default_voice(dk);
        int idx=voice->findText(def,Qt::MatchExactly);
        if(idx<0){
            for(int i=0;i<voice->count();i++)
                if(voice->itemData(i).toInt()==dk&&voice->itemData(i,Qt::UserRole+1).toInt()==-1){idx=i;break;}
        }
        if(idx>=0)voice->setCurrentIndex(idx);
    }
    void updateKindLabels(int dk){
        tabs->setTabIcon(1,kindIcon(dk));
        if(dk==DL_CD||dk==DL_DVD){
            propLabels[0]->setText("Base / rated RPM");
            propLabels[3]->setText("Discs");
            propLabels[4]->setText("Pickups");
            propLabels[5]->setText("Tracks / sectors");
        } else if(dk==DL_TAPE){
            propLabels[0]->setText("Capstan / reel RPM");
            propLabels[3]->setText("Reels");
            propLabels[4]->setText("Heads");
            propLabels[5]->setText("Tracks");
        } else if(dk==DL_FLOPPY_35||dk==DL_FLOPPY_525||dk==DL_ZIP||dk==DL_JAZ||dk==DL_MO||dk==DL_REMOVABLE){
            propLabels[0]->setText("Rated RPM");
            propLabels[3]->setText("Disks");
            propLabels[4]->setText("Heads");
            propLabels[5]->setText("Tracks");
        } else {
            propLabels[0]->setText("Rated RPM");
            propLabels[3]->setText("Platters");
            propLabels[4]->setText("Heads");
            propLabels[5]->setText("Cylinders");
        }
        fieldType();
        scope->update();
    }
    void loadTypeDefaults(){
        int dk=driveKind->currentIndex();
        Project q=p;
        model_apply_kind(&q,dk);
        if(hasProject&&memcmp(&q,&p,sizeof(p)))push();
        p=q;userVoice=false;
        driveFields();selectDefaultVoice(dk);scope->prepare();smoothing();state();
        say(QString("Loaded typical defaults for %1.").arg(model_kind_title(dk)));
    }
    void display(){
        scope->fft=fft->currentData().toInt();scope->ceiling=band->currentData().toInt();
        if(wav.mono&&wav.rate)scope->ceiling=std::min(scope->ceiling,wav.rate/2);
        scope->invalidate();
    }
    void say(QString s){statusBar()->showMessage(s,7000);}
    void error(QString s){QMessageBox::warning(this,"Drive Labeler",s);}
    QString defaultFileBase()const{
        if(!file.isEmpty())return sidecar(file,"");
        if(!labels.isEmpty())return sidecar(labels,"");
        QString n=QString::fromUtf8(p.name).trimmed();
        n.replace(QRegularExpression("[\\\\/:*?\"<>|]+"),"_");
        return n.isEmpty()?"Untitled":n;
    }
    void state(){
        scope->active=hasProject;
        syncSourceModes();
        undo->setEnabled(!past.empty());redo->setEnabled(!future.empty());
        remove->setEnabled(id>=0);apply->setEnabled(id>=0);
        trace->setEnabled(wav.mono&&id>=0&&ramp(kind(p.labels[id])));
        save->setEnabled(hasProject);exportProfile->setEnabled(hasProject&&p.count>0);
        play->setEnabled(wav.mono||(hasProject&&hasDll&&voice->count()>0));
        draw->setEnabled(hasProject);
        QString titlePart;
        if(!file.isEmpty())titlePart=QFileInfo(file).fileName();
        else if(!labels.isEmpty())titlePart=QFileInfo(labels).fileName();
        else if(hasProject)titlePart=QString::fromUtf8(p.name)+" (No WAV)";
        setWindowTitle((titlePart.isEmpty()?QString():titlePart+(dirty?" *":"")+" — ")+"Drive Labeler");
        if(wav.mono)
            info->setText(QString("%1 Hz    %2 s    %3    %4 RPM    %5 labels")
                .arg(wav.rate).arg(fmt(duration())).arg(model_kind_title(p.kind)).arg(p.rpm).arg(p.count));
        else if(hasProject)
            info->setText(QString("No WAV    %1 s    %2    %3 RPM    %4 labels")
                .arg(fmt(duration())).arg(model_kind_title(p.kind)).arg(p.rpm).arg(p.count));
        else
            info->clear();
    }
    void push(){
        if(worker)stop();
        if(past.size()>=32)past.pop_front();
        past.push_back({p,id});future.clear();dirty=true;state();
    }
    void history(bool next){
        if(worker)stop();
        auto &src=next?future:past,&dest=next?past:future;
        if(src.empty())return;
        dest.push_back({p,id});p=src.back().data;id=src.back().current;src.pop_back();
        dirty=true;driveFields();refresh();
    }
    void setTimes(){
        from->setValue(a);until->setValue(b);
        length->setText(fmt(a,4)+" – "+fmt(b,4)+" s    ("+fmt(1000*(b-a),2)+" ms)");
    }
    void fieldType(){
        int k=type->currentIndex();
        int dk=driveKind->currentIndex();
        bool seek=k==5,step=k==20,trayc=k==16,sp=k==23,rw=k==21||k==22;
        bool opt=dk==DL_CD||dk==DL_DVD;
        bool trackUnit=dk==DL_FLOPPY_35||dk==DL_FLOPPY_525||dk==DL_ZIP||dk==DL_JAZ||dk==DL_MO||dk==DL_REMOVABLE||dk==DL_TAPE;
        until->setEnabled(!point(k));
        value->setMaximum(trayc?1:1e8);
        value->setMinimum(seek?-1:step?-1000:0);
        aux->setMinimum(seek?-1:0);
        value->setEnabled(hasNumbers(k));
        aux->setEnabled(hasAux(k));
        if(seek){
            valueLabel->setText(opt?"From LBA / track":trackUnit?"From track":"From cylinder");
            auxLabel->setText(opt?"To LBA / track":trackUnit?"To track":"To cylinder");
            value->setValue(-1);aux->setValue(-1);
        } else if(step){
            valueLabel->setText("Steps (+in / -out)");
            auxLabel->setText("Step period (ms)");
            value->setValue(1);aux->setValue(3);
        } else if(trayc){
            valueLabel->setText("Disc loaded (1/0)");
            auxLabel->setText("Unused");
            value->setValue(1);aux->setValue(0);
        } else if(sp){
            valueLabel->setText("From speed (x / RPM)");
            auxLabel->setText("To speed (x / RPM)");
            value->setValue(opt?1:p.rpm>0?p.rpm:3600);aux->setValue(opt?8:p.rpm>0?p.rpm*1.25:4500);
        } else if(rw){
            valueLabel->setText(opt?"Speed (x) / LBA":"Track / speed");
            auxLabel->setText("End / rate (0 = none)");
            value->setValue(0);aux->setValue(0);
        } else {
            valueLabel->setText("Frequency (Hz)");
            auxLabel->setText("Order (0 = drive)");
            value->setValue(k==3?420:k==4?600:0);aux->setValue(0);
        }
    }
    void select(int i){
        if(i<0||i>=p.count)return;
        id=i;const Label &l=p.labels[i];a=l.start;b=l.end;
        if(b<scope->lo||a>scope->hi){double w=scope->hi-scope->lo;scope->view(a-.15*w,a+.85*w);}
        int k=kind(l);
        if(k>=0)type->setCurrentIndex(k);
        setTimes();value->setValue(l.value);aux->setValue(l.aux);
        QSignalBlocker block(list);
        int curCol=std::max(0,list->currentColumn());
        list->clearSelection();
        for(int r=0;r<list->rowCount();r++)if(list->item(r,0)->data(Qt::UserRole).toInt()==id){
            list->setCurrentCell(r,curCol);list->selectRow(r);break;
        }
        if(tabs->currentIndex()!=3)tabs->setCurrentIndex(0);
        state();smoothing();scope->update();
    }
    void refresh(){
        busy=true;scope->prepare();
        QVector<int> order;
        for(int i=0;i<p.count;i++)if(!ranges->isChecked()||!point(kind(p.labels[i])))order<<i;
        std::stable_sort(order.begin(),order.end(),[this](int i,int j){return p.labels[i].start<p.labels[j].start;});
        list->setUpdatesEnabled(false);list->clearContents();list->setRowCount(order.size());
        for(int row=0;row<order.size();row++){
            int i=order[row];const auto &l=p.labels[i];int k=kind(l);
            bool pt=point(k),nums=hasNumbers(k),auxn=hasAux(k);
            QStringList s={k>=0?titles.value(k):QString::fromUtf8(l.type),fmt(l.start,5),pt?"":fmt(l.end,5),pt?"":fmt((l.end-l.start)*1000,2),
                           nums?QString::number(l.value,'g',7):"",auxn?QString::number(l.aux,'g',6):"",
                           pt?QString::number(l.smooth)+"%":""};
            for(int col=0;col<7;col++){
                auto *it=new QTableWidgetItem(s[col]);
                list->setItem(row,col,it);
                if(col)it->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
                else {it->setData(Qt::UserRole,i);it->setIcon(swatchIcon(k));}
            }
        }
        list->setUpdatesEnabled(true);busy=false;
        if(id>=0)select(id);
        else {setTimes();smoothing();state();}
    }
    bool target(int i){
        if(id<0)return false;
        const Label &center=p.labels[id],&l=p.labels[i];
        if(point(kind(center)))return id==i;
        return ramp(kind(center))&&kind(l)==12&&l.start>=center.start&&l.start<=center.end;
    }
    void smoothing(){
        QSignalBlocker block1(slider),block2(amount);
        int n=0,v=-1;bool mixed=false;
        for(int i=0;i<p.count;i++)if(target(i)){int pct=int(p.labels[i].smooth);if(n&&pct!=v)mixed=true;v=pct;++n;}
        slider->setEnabled(n);amount->setEnabled(n);
        amount->setMinimum(mixed?-1:0);amount->setSpecialValueText(mixed?"Mixed":"");
        slider->setValue(std::max(0,v));amount->setValue(mixed?-1:v);
        bool single=id>=0&&point(kind(p.labels[id]));
        smoothGroup->setTitle(single?"Point smoothing":"Trace smoothing");
        if(!n)fitText->setText("Choose a point or a ramp with traced points.");
        else if(single){
            const Label &l=p.labels[id];double f=model_sample(&scope->fitted,l.start);
            QString rpmStr=p.order>0?fmt(f*60/p.order,1)+" RPM":"— RPM";
            fitText->setText(f<0?"Outside the fitted curve":QString("Raw %1 Hz    Fitted %2 Hz\n%3").arg(fmt(scope->freq(l),2),fmt(f,2),rpmStr));
        }else fitText->setText(QString("%1 traced points. Manual anchors stay fixed.").arg(n));
    }
    void smooth(int n){
        if(n<0||id<0)return;
        bool edit=false;
        for(int i=0;i<p.count;i++)if(target(i)&&p.labels[i].smooth!=n){
            if(!edit&&!sliding)push();
            edit=true;p.labels[i].smooth=n;
        }
        if(!edit)return;
        sliding=slider->isSliderDown();scope->prepare();
        {
            QSignalBlocker block(list);
            for(int i=0;i<list->rowCount();i++)if(target(list->item(i,0)->data(Qt::UserRole).toInt()))
                list->item(i,6)->setText(QString::number(n)+"%");
        }
        smoothing();say("Smoothing applied. Ctrl+Z restores the previous curve.");
    }
    void erase(){
        if(id<0)return;
        push();for(int i=id;i<p.count-1;i++)p.labels[i]=p.labels[i+1];
        p.count--;id=-1;refresh();
    }
    void commit(bool update){
        if(!hasProject||(!update&&p.count>=LABEL_CAPACITY)||(update&&id<0))return;
        int k=type->currentIndex();
        Label l={};strcpy(l.type,names[k==12?2:k]);
        l.start=from->value();l.end=point(k)?l.start:until->value();
        if(!wav.mono&&l.end>synthDuration&&l.end<=600.0){
            synthDuration=std::min(600.0,std::ceil(l.end));
            scope->view(scope->lo,std::max(scope->hi,synthDuration));
        }
        if(l.end<l.start||l.end>duration()+1e-6||((ramp(k)||k==1||k==10||k==11)&&l.end==l.start))
            return error("Check the start and end of the label.");
        if(value->isEnabled())l.value=value->value();
        if(aux->isEnabled())l.aux=aux->value();
        if(k==5&&(floor(l.value)!=l.value||floor(l.aux)!=l.aux))
            return error("Enter whole track/cylinder numbers or -1 for unknown.");
        if(k==20&&floor(l.value)!=l.value)
            return error("Enter a whole number of steps (positive inward, negative outward).");
        if((point(k)||k==3||k==4)&&l.value>effectiveRate()*.5)return error("The frequency exceeds the Nyquist limit.");
        if(point(k)&&update&&point(kind(p.labels[id])))l.smooth=p.labels[id].smooth;
        push();if(!update)id=p.count++;p.labels[id]=l;refresh();
    }
    void driveFields(){
        busy=true;
        driveKind->setCurrentIndex(p.kind);
        speedMode->setCurrentIndex(p.speed_mode);
        name->setText(QString::fromUtf8(p.name));
        double vals[]={p.rpm,p.order,p.diameter_mm,p.platters,p.heads,p.cylinders,p.inner_mm,p.outer_mm,p.mass_g,p.form_factor};
        for(int i=0;i<10;i++)props[i]->setText(QString::number(vals[i],'g',17));
        act->setCurrentIndex(p.actuator);belt->setCurrentIndex(p.transmission);
        housing->setCurrentIndex(p.exposure);poles->setValue(p.pole_pairs);
        updateKindLabels(p.kind);
        busy=false;
    }
    bool hasCurveData()const{
        for(int i=0;i<p.count;i++){int k=kind(p.labels[i]);if(ramp(k)||point(k))return true;}
        return false;
    }
    bool driveApply(){
        if(!hasProject)return true;
        Project q=p;
        bool needShaft=hasCurveData();
        double *fields[]={&q.rpm,&q.order,&q.diameter_mm,&q.platters,&q.heads,&q.cylinders,&q.inner_mm,&q.outer_mm,&q.mass_g,&q.form_factor};
        for(int i=0;i<10;i++){
            bool ok=false;double v=props[i]->text().toDouble(&ok);
            if(!ok||!(v>=0&&v<=(i<2?100000:i==9?999:1e8))||(needShaft&&i<2&&!v)||(i>=3&&i<=5&&v!=floor(v))){
                error("Check the drive dimensions, integer counts, RPM and order.");return false;
            }
            *fields[i]=v;
        }
        QByteArray utf=name->text().toUtf8();
        if(utf.isEmpty()||utf.size()>=int(sizeof(q.name))||(q.outer_mm&&q.inner_mm>=q.outer_mm)||
           (q.diameter_mm&&q.outer_mm*2>q.diameter_mm)){error("Check the model name, inner radius and outer radius.");return false;}
        strcpy(q.name,utf.constData());
        q.kind=driveKind->currentIndex();q.speed_mode=speedMode->currentIndex();
        q.actuator=act->currentIndex();q.transmission=belt->currentIndex();
        q.pole_pairs=poles->value();q.exposure=housing->currentIndex();
        if(memcmp(&q,&p,sizeof(p))){push();p=q;scope->prepare();smoothing();state();say("Drive properties updated.");}
        return true;
    }
    void drawing(bool on){
        draw->setChecked(on);scope->draw=on;
        scope->setCursor(on?Qt::CrossCursor:Qt::ArrowCursor);
        say(on?(wav.mono?"Click to add points. Drag to edit. Hold Ctrl to snap. Esc exits.":"Click to add curve points. Drag to edit. Esc exits."):"Drag to select a range.");
    }
    ~Editor(){stop();free(preview.pcm);}
    void startAudio(bool synth){
        synthHalf=synth;
        bool ab=wav.mono&&source->currentIndex()==2;
        bool ok=synth?recording_play_mono(preview.pcm,AUDITION_RATE,preview.count,preview.begin):
                       recording_play(ab?preview.begin:a,ab?preview.end:(b>a?b:duration()));
        if(!ok){stop();say("Choose a playable interval and check the audio device.");return;}
        QString msg=synth?"Synthesized — "+voice->currentText():"Recording";
        if(synth&&preview.skipped)msg+=QString(" — %1 seeks without track/cylinder data skipped").arg(preview.skipped);
        statusBar()->showMessage(msg);
        play->setIcon(icon("stop"));play->setText("Stop");tick.start(24);
    }
    void playback(){
        if(tick.isActive()||worker){stop();return;}
        if(!hasProject)return;
        if(wav.mono&&!source->currentIndex())return startAudio(false);
        if(!hasDll||!voice->count()){say("Install a matching drivedynamics.dll beside Drive Labeler to audition without a WAV.");return;}
        if(!driveApply())return;
        double end=b>a?b:duration();
        int cidx=voice->currentData(Qt::UserRole+1).toInt();
        bool useCustom=(cidx==-2)||(cidx>=0&&cidx<customVoices.size());
        VoiceProfile customVp{};
        if(cidx==-2){
            QString err=readVoiceFromUi(customVp);
            if(!err.isEmpty())return error(err);
            designerVoice=customVp;
        } else if(cidx>=0&&cidx<customVoices.size()){
            customVp=customVoices[cidx].vp;
        }
        QByteArray base=useCustom?QByteArray(customVp.id):voice->currentText().toUtf8();
        QByteArray enc=enclosure->currentText().toUtf8();
        bool sameCustom=(preview.use_custom==int(useCustom))&&(!useCustom||!memcmp(&preview.custom,&customVp,sizeof(VoiceProfile)));
        if(preview.pcm&&preview.begin==a&&preview.end==end&&base==preview.base&&enc==preview.enclosure&&
           sameCustom&&!memcmp(&p,&preview.project,sizeof(p)))
            return startAudio(!wav.mono||source->currentIndex()==1);
        free(preview.pcm);preview.pcm=nullptr;
        preview.project=p;preview.begin=a;preview.end=end;
        preview.use_custom=useCustom?1:0;
        preview.custom=customVp;
        qstrncpy(preview.base,base.constData(),sizeof(preview.base));
        qstrncpy(preview.enclosure,enc.constData(),sizeof(preview.enclosure));
        play->setIcon(icon("stop"));play->setText("Cancel");
        statusBar()->showMessage("Rendering "+voice->currentText()+"…");
        worker=QThread::create([this]{
            audition_render(&preview,[]()->int{return QThread::currentThread()->isInterruptionRequested();});
        });
        connect(worker,&QThread::finished,this,[this,thread=worker]{
            if(worker!=thread)return;
            worker=nullptr;thread->deleteLater();
            if(!preview.pcm){stop();say(preview.error);return;}
            double ref=0,sig=0,peak=0;
            long long first=0,last=0;
            if(wav.mono){
                first=llround(preview.begin*wav.rate);last=llround(preview.end*wav.rate);
                for(auto i=first;i<last&&i<wav.frames;i++)ref+=wav.mono[i]*wav.mono[i];
            }
            for(int i=0;i<preview.count;i++){
                double s=preview.pcm[i];sig+=s*s;peak=std::max(peak,fabs(s));
            }
            if(peak>0){
                double gain=1.0;
                if(wav.mono&&ref>0&&last>first&&sig>0)gain=sqrt(ref*preview.count/((last-first)*sig));
                else if(!wav.mono)gain=std::min(4.0,.90/peak);
                gain=std::min(gain,.96/peak);
                for(int i=0;i<preview.count;i++)preview.pcm[i]*=gain;
            }
            startAudio(!wav.mono||source->currentIndex()==1);
        });
        worker->start();
    }
    void stop(){
        if(worker){
            worker->requestInterruption();worker->wait();worker->deleteLater();worker=nullptr;
            free(preview.pcm);preview.pcm=nullptr;
        }
        statusBar()->clearMessage();
        tick.stop();recording_stop();scope->play=-1;scope->update();play->setIcon(icon("run"));play->setText("&Play");
    }
    void runTrace(){
        if(!wav.mono||id<0||!ramp(kind(p.labels[id]))||!driveApply())return;
        Label selected=p.labels[id];Project q=p;char msg[300];
        if(!model_trace_range(&q,id,wav.mono,wav.rate,wav.frames,msg,sizeof(msg)))return error(msg);
        push();p=q;id=-1;
        for(int i=0;i<p.count;i++)if(kind(p.labels[i])==kind(selected)&&p.labels[i].start==selected.start){id=i;break;}
        refresh();say(msg);
    }
    void exportFile(){
        if(!hasProject||!driveApply())return;
        QString defPath=defaultFileBase()+".profile";
        QString path=QFileDialog::getSaveFileName(this,"Export fitted profile",defPath,"Drive profiles (*.profile)");
        if(path.isEmpty())return;
        if(!path.endsWith(".profile",Qt::CaseInsensitive))path+=".profile";
        char msg[300];
        if(!model_export(path.toUtf8(),&p,wav.mono,effectiveRate(),effectiveFrames(),msg,sizeof(msg)))return error(msg);
        say(msg);
    }
    bool write(bool ask){
        if(!hasProject||!driveApply())return false;
        QString path=labels;
        if(ask||path.isEmpty())path=QFileDialog::getSaveFileName(this,"Save editable labels",path.isEmpty()?defaultFileBase()+".labels":path,"Drive labels (*.labels)");
        if(path.isEmpty())return false;
        if(!path.endsWith(".labels",Qt::CaseInsensitive))path+=".labels";
        if(!model_save(path.toUtf8(),&p)){error("Could not save this project.");return false;}
        labels=path;dirty=false;state();say("Saved "+path);return true;
    }
    bool canLeave(){
        if(!driveApply())return false;
        if(!dirty)return true;
        auto choice=QMessageBox::question(this,"Drive Labeler","Save changes to the current project?",
                          QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel);
        return choice==QMessageBox::Discard||(choice==QMessageBox::Save&&write(false));
    }
    bool read(const QString &path,bool allowResize=false){
        Project q;
        if(!model_load(path.toUtf8(),&q))return false;
        bool needShaft=false;
        double maxEnd=0;
        for(int i=0;i<q.count;i++){
            int k=kind(q.labels[i]);
            if(k<0)return false;
            if(!allowResize&&q.labels[i].end>duration()+1e-6)return false;
            if(q.labels[i].end>maxEnd)maxEnd=q.labels[i].end;
            if(ramp(k)||point(k))needShaft=true;
        }
        if(needShaft&&(q.order<=0||q.rpm<=0))return false;
        if(allowResize){
            double target=std::max(10.0,std::ceil(maxEnd+1.0));
            if(target>600.0)target=std::max(600.0,maxEnd);
            synthDuration=target;
        }
        p=q;labels=path;hasProject=true;return true;
    }
    void reset(){
        stop();free(preview.pcm);preview.pcm=nullptr;
        scope->active=hasProject;
        past.clear();future.clear();id=-1;a=b=0;dirty=false;userVoice=false;drawing(false);scope->view(0,duration());
        type->setCurrentIndex(0);driveFields();selectDefaultVoice(p.kind);tabs->setCurrentIndex(0);display();refresh();
    }
    void newProject(double seconds=10.0){
        if(!canLeave())return;
        stop();recording_close();
        file.clear();labels.clear();
        synthDuration=std::max(0.5,std::min(600.0,seconds));
        model_init(&p);
        hasProject=true;
        reset();
        say("New synthetic project ready (no WAV). Pick a Drive type, draw curves or add events, and press Space to audition.");
    }
    void openLabels(QString path){
        if(!canLeave())return;
        stop();
        bool resize=!wav.mono;
        if(!read(path,resize))return error(wav.mono?"Labels are invalid or exceed the recording duration.":"Labels file could not be loaded.");
        reset();say("Opened "+path);
    }
    void loadDialog(){
        QString path=QFileDialog::getOpenFileName(this,"Open labels",labels,"Drive labels (*.labels)");
        if(!path.isEmpty())openLabels(path);
    }
    void openDialog(){QString path=QFileDialog::getOpenFileName(this,"Open recording, labels or custom voice",file,"Drive files (*.wav *.labels *.voice);;Wave recordings (*.wav);;Drive labels (*.labels);;Custom voices (*.voice)");if(!path.isEmpty())open(path);}
    void open(QString path){
        if(path.endsWith(".voice",Qt::CaseInsensitive)){
            importVoiceFile(path);
            return;
        }
        if(path.endsWith(".labels",Qt::CaseInsensitive)){
            if(!canLeave())return;
            stop();recording_close();file.clear();
            if(!read(path,true))return error("Labels file could not be loaded.");
            reset();say("Opened "+path+" (without reference WAV).");
            return;
        }
        if(!canLeave())return;stop();
        if(!recording_open(path.toStdWString().c_str()))return error("Choose a PCM or floating-point WAV recording (or a .labels / .voice file).");
        file=QFileInfo(path).absoluteFilePath();labels=sidecar(file,".labels");model_init(&p);
        hasProject=true;
        bool invalid=QFile::exists(labels)&&!read(labels,false);
        if(invalid)labels.clear();
        reset();say(invalid?"The adjacent label file could not be loaded. Save to a different file.":"Drag to select a range, or select a curve point to adjust smoothing.");
    }
    void closeEvent(QCloseEvent *e)override{if(!canLeave())e->ignore();else stop();}
    void dragEnterEvent(QDragEnterEvent *e)override{if(e->mimeData()->hasUrls())e->acceptProposedAction();}
    void dropEvent(QDropEvent *e)override{auto urls=e->mimeData()->urls();if(!urls.empty())open(urls.first().toLocalFile());}
};

int main(int argc,char **argv){
    QApplication app(argc,argv);app.setApplicationName("Drive Labeler");
    auto ui=std::make_unique<Editor>();
    if(argc>1){
        QString arg=app.arguments()[1];
        if(arg=="--new")ui->newProject(10.0);
        else ui->open(arg);
    }
    if(app.arguments().mid(2).contains("--compare")&&ui->voice->count()&&wav.mono)
        ui->source->setCurrentIndex(2);
#ifdef LABELER_QA
#include "qt_smoke.inc"
#endif
    ui->show();int result=app.exec();recording_close();return result;
}
