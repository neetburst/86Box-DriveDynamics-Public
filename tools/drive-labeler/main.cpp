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
static QString fmt(double v,int places=3){return QString::number(v,'f',places);}
static const char *names[]={
    "spinup","steady","point","mode","tone","seek","track0","headbang","selftest","spindown","noise","ignore","trace",
    "insert","eject","tray_open","tray_close","clamp","headload","focus","step","read","write","speedstep","click"
};
static QStringList titles={
    "Spin-up","Steady speed","Curve point","Mode change","Tone","Seek","Track zero","Head bang","Startup test","Spin-down","Noise","Ignore","Traced point",
    "Media insert","Media eject","Tray open","Tray close","Clamp / latch","Head load / park","Focus / track lock","Step burst","Read / transfer","Write / format","Speed change","Click / retry"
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
            b.drawText(rect(),Qt::AlignCenter,"Drop a WAV or .labels file here, double-click to open,\nor press Ctrl+N to create a new drive profile without a WAV");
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
    QTimer tick;
    QComboBox *source=choices({"Recording","Synthesized","A/B compare"}),*voice=new QComboBox;
    QThread *worker=nullptr;
    Audition preview{};
    bool synthHalf=false;
    std::deque<Snapshot> past,future;
    bool busy=false,dirty=false,sliding=false,userVoice=false,hasProject=false;
    QString file,labels;
    Editor(){
        setWindowIcon(icon("hard_disk"));setAcceptDrops(true);resize(1260,820);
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
        make(help,"&Editing controls",{},QKeySequence::HelpContents,[this]{
            QMessageBox::information(this,"Editing controls",
            "Open a WAV recording, open a .labels file directly, or press Ctrl+N to create a new drive profile from scratch without a WAV.\n\n"
            "Drag across the timeline to select time. Use the wheel to zoom and right-drag to pan.\n\n"
            "Draw curve adds points. Drag a marker to edit it. With a WAV loaded, hold Ctrl to snap to a local peak or double-click outside drawing mode.\n\n"
            "Choose a Drive type (HDD, ST-506, Floppy, CD/DVD, Iomega Zip/Jaz, MO, Removable, Tape) on the Drive tab. Space plays a selection (Synthesized works even without a WAV). Ctrl+S saves labels and Ctrl+E exports the fitted profile.");});
        make(help,"About Drive Labeler",icon("hard_disk"),{},[this]{QMessageBox::about(this,"Drive Labeler","Standalone Qt recording and synthetic profile editor for the 86Box physical storage model (HDD, ST-506, Floppy, CD/DVD, Iomega Zip/Jaz, MO, Removable and Tape).\n\nGPL-2.0-or-later");});
        auto *split=new QSplitter;setCentralWidget(split);
        auto *left=new QSplitter(Qt::Vertical);split->addWidget(left);
        auto *top=new QWidget;auto *v=new QVBoxLayout(top);v->setContentsMargins(6,5,4,0);
        auto *opts=new QHBoxLayout;
        opts->addWidget(new QLabel("Frequency range"));
        for(int i:{400,800,1600,3200,6400,12000,24000})band->addItem(QString::number(i)+" Hz",i);
        band->setCurrentIndex(2);opts->addWidget(band);opts->addSpacing(10);
        opts->addWidget(fftLabel);
        for(int i:{1024,2048,4096,8192})fft->addItem(QString::number(i),i);
        fft->setCurrentIndex(2);opts->addWidget(fft);
        synthLen->setRange(0.5,600.0);synthLen->setSingleStep(1.0);synthLen->setValue(synthDuration);synthLen->setMinimumWidth(72);
        synthLen->setToolTip("Duration of the synthetic timeline when editing without a reference WAV.");
        opts->addWidget(synthLenLabel);opts->addWidget(synthLen);
        synthLenLabel->setVisible(false);synthLen->setVisible(false);
        opts->addSpacing(10);
        auto dll=QCoreApplication::applicationDirPath()+"/drivedynamics.dll";
        if(audition_load(dll.toStdWString().c_str())){
            for(int i=0;const char *nm=audition_profile(i);i++){
                int dk=audition_profile_kind(nm);
                voice->addItem(kindIcon(dk),nm,dk);
            }
            for(int i=0;const char *cn=audition_case(i);i++)enclosure->addItem(cn);
            int n=voice->findText("st3120a",Qt::MatchContains);
            if(n>=0)voice->setCurrentIndex(n);
        }
        if(!enclosure->count())enclosure->addItem("bench");
        source->setEnabled(voice->count()>0);voice->setEnabled(false);
        enclosure->setEnabled(voice->count()>0);
        source->setToolTip(voice->count()?"Synthesized auditions your profile through drivedynamics.dll (works with or without a WAV). A/B compares the recording against synthesis.":"Install a matching drivedynamics.dll beside Drive Labeler for preview.");
        voice->setToolTip("Base DriveDynamics mechanism for detailed synthesis (HDD, ST-506, Floppy, Zip, MO, CD, DVD). Spin ramps need at least two curve points; seeks, steps, tray/media loading and read/write labels drive the model.");
        opts->addWidget(new QLabel("Play"));opts->addWidget(source);opts->addWidget(voice);opts->addStretch();
        connect(source,&QComboBox::currentIndexChanged,this,[this](int i){stop();voice->setEnabled(i!=0&&voice->count()>0);});
        connect(voice,&QComboBox::activated,this,[this]{userVoice=true;stop();});
        connect(voice,&QComboBox::currentIndexChanged,this,[this]{stop();});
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
        auto *row=new QHBoxLayout;row->addWidget(new QLabel("Labels"));row->addStretch();row->addWidget(ranges);
        v->addLayout(row);v->addWidget(list);
        list->setColumnCount(7);
        list->setHorizontalHeaderLabels({"Event","Start (s)","End (s)","Length (ms)","Value / From","Aux / To","Smooth"});
        list->setSelectionBehavior(QAbstractItemView::SelectRows);list->setSelectionMode(QAbstractItemView::SingleSelection);
        list->setEditTriggers(QAbstractItemView::NoEditTriggers);list->setAlternatingRowColors(true);
        list->verticalHeader()->setDefaultSectionSize(24);list->verticalHeader()->setVisible(false);
        list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);list->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        left->addWidget(bottom);
        left->setSizes({465,227});left->setChildrenCollapsible(false);
        split->addWidget(tabs);split->setChildrenCollapsible(false);
        split->setStretchFactor(0,1);split->setSizes({896,352});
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
        auto *hardware=new QWidget;v=new QVBoxLayout(hardware);
        box=new QGroupBox("Mechanical design");form=new QFormLayout(box);
        form->addRow("Actuator",act);form->addRow("Spindle drive",belt);form->addRow("Housing / load",housing);
        poles->setMaximum(2048);poles->setSpecialValueText("Unknown");form->addRow("Pole pairs",poles);
        form->addRow("Audition case",enclosure);
        v->addWidget(box);auto *set2=new QPushButton("Apply design");v->addWidget(set2);v->addStretch();
        tabs->addTab(hardware,icon("machine"),"Design");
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
        driveFields();refresh();fieldType();statusBar()->showMessage("Open a WAV, open a .labels file, or press Ctrl+N to start without a WAV.");
    }

    void syncSourceModes(){
        bool hasWav=wav.mono!=nullptr;
        bool hasDll=voice->count()>0;
        if(auto *m=qobject_cast<QStandardItemModel*>(source->model())){
            if(auto *it=m->item(0))it->setEnabled(hasWav);
            if(auto *it=m->item(1))it->setEnabled(hasDll);
            if(auto *it=m->item(2))it->setEnabled(hasWav&&hasDll);
        }
        source->setEnabled(hasDll&&(hasWav||hasProject));
        if(!hasWav&&hasProject&&hasDll&&source->currentIndex()!=1){
            QSignalBlocker bl(source);
            source->setCurrentIndex(1);
        } else if(hasWav&&!hasDll&&source->currentIndex()!=0){
            QSignalBlocker bl(source);
            source->setCurrentIndex(0);
        }
        voice->setEnabled(hasDll&&source->currentIndex()!=0);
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
                if(voice->itemData(i).toInt()==dk){idx=i;break;}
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
        play->setEnabled(wav.mono||(hasProject&&voice->count()>0));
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
            value->setValue(0);aux->setValue(0);
        } else if(rw){
            valueLabel->setText(opt?"Speed (x) / LBA":"Track / speed");
            auxLabel->setText("End / rate (0 = none)");
            value->setValue(0);aux->setValue(0);
        } else {
            valueLabel->setText("Frequency (Hz)");
            auxLabel->setText("Order (0 = drive)");
            value->setValue(0);aux->setValue(0);
        }
    }
    void select(int i){
        if(i<0||i>=p.count)return;
        id=i;const Label &l=p.labels[i];a=l.start;b=l.end;
        if(b<scope->lo||a>scope->hi){double w=scope->hi-scope->lo;scope->view(a-.15*w,a+.85*w);}
        int k=kind(l);
        if(k>=0)type->setCurrentIndex(k);
        setTimes();value->setValue(l.value);aux->setValue(l.aux);
        QSignalBlocker block(list);list->clearSelection();
        for(int r=0;r<list->rowCount();r++)if(list->item(r,0)->data(Qt::UserRole).toInt()==id){
            list->setCurrentCell(r,0);list->selectRow(r);break;
        }
        tabs->setCurrentIndex(0);state();smoothing();scope->update();
    }
    void refresh(){
        busy=true;scope->prepare();
        QVector<int> order;
        for(int i=0;i<p.count;i++)if(!ranges->isChecked()||!point(kind(p.labels[i])))order<<i;
        std::stable_sort(order.begin(),order.end(),[this](int i,int j){return p.labels[i].start<p.labels[j].start;});
        list->setUpdatesEnabled(false);list->clearContents();list->setRowCount(order.size());
        for(int row=0;row<order.size();row++){
            int i=order[row];const auto &l=p.labels[i];int k=kind(l);
            bool nums=hasNumbers(k),auxn=hasAux(k);
            QStringList s={k>=0?titles.value(k):QString::fromUtf8(l.type),fmt(l.start,5),point(k)?"":fmt(l.end,5),point(k)?"":fmt((l.end-l.start)*1000,2),
                           nums?QString::number(l.value,'g',7):"",auxn?QString::number(l.aux,'g',6):"",
                           point(k)?QString::number(l.smooth)+"%":""};
            for(int col=0;col<7;col++){
                auto *it=new QTableWidgetItem(s[col]);list->setItem(row,col,it);
                if(col)it->setTextAlignment(Qt::AlignRight|Qt::AlignVCenter);
                else {it->setData(Qt::UserRole,i);QPixmap tag(9,12);tag.fill(color(k));it->setIcon(QIcon(tag));}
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
        for(int i=0;i<list->rowCount();i++)if(target(list->item(i,0)->data(Qt::UserRole).toInt()))
            list->item(i,6)->setText(QString::number(n)+"%");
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
        if(!voice->count()){say("Install a matching drivedynamics.dll beside Drive Labeler to audition without a WAV.");return;}
        if(!driveApply())return;
        double end=b>a?b:duration();
        QByteArray base=voice->currentText().toUtf8();
        QByteArray enc=enclosure->currentText().toUtf8();
        if(preview.pcm&&preview.begin==a&&preview.end==end&&base==preview.base&&enc==preview.enclosure&&
           !memcmp(&p,&preview.project,sizeof(p)))return startAudio(!wav.mono||source->currentIndex()==1);
        free(preview.pcm);preview.pcm=nullptr;
        preview.project=p;preview.begin=a;preview.end=end;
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
    bool read(const QString &path,bool allowResize){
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
    void openDialog(){QString path=QFileDialog::getOpenFileName(this,"Open recording or labels",file,"Drive recordings and labels (*.wav *.labels);;Wave recordings (*.wav);;Drive labels (*.labels)");if(!path.isEmpty())open(path);}
    void open(QString path){
        if(path.endsWith(".labels",Qt::CaseInsensitive)){
            if(!canLeave())return;
            stop();recording_close();file.clear();
            if(!read(path,true))return error("Labels file could not be loaded.");
            reset();say("Opened "+path+" (without reference WAV).");
            return;
        }
        if(!canLeave())return;stop();
        if(!recording_open(path.toStdWString().c_str()))return error("Choose a PCM or floating-point WAV recording (or a .labels file).");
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
