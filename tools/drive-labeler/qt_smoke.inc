/* SPDX-License-Identifier: GPL-2.0-or-later */
if(app.arguments().mid(2).contains("--compare")&&ui->source->currentIndex()!=2)return 26;
if(argc>=3&&app.arguments()[2]=="--audio-check"){
    if(!ui->voice->count()||!wav.mono||!ui->p.count)return 20;
    ui->select(0);ui->source->setCurrentIndex(2);
    ui->playback();if(!ui->worker)return 21;
    ui->stop();if(ui->worker||ui->preview.pcm)return 22;
    ui->a=1.5;ui->b=1.7;ui->loop->setChecked(false);ui->playback();
    QElapsedTimer clock;clock.start();bool first=false,second=false;
    while(clock.elapsed()<15000&&(ui->worker||ui->tick.isActive())){
        app.processEvents();QThread::msleep(5);
        if(ui->tick.isActive()){
            if(ui->synthHalf)second=true;else first=true;
        }
    }
    if(!ui->preview.pcm||ui->preview.count!=9600){qWarning("%s",ui->preview.error);return 23;}
    double sum=0;
    for(int i=0;i<9600;i++)sum+=fabs(ui->preview.pcm[i]);
    if(!(sum>0))return 24;
    if(!first||!second||ui->tick.isActive())return 25;
    recording_close();return 0;
}
if(argc>=4&&app.arguments()[2]=="--screenshot"){
    ui->setAttribute(Qt::WA_DontShowOnScreen);ui->show();app.processEvents();
    if(ui->p.count<16)return 4;
    int j=13;
    ui->select(j);
    double time=ui->p.labels[j].start,old=ui->p.labels[j].value;
    ui->amount->setValue(65);app.processEvents();
    double y=model_sample(&ui->scope->fitted,time);
    if(ui->p.labels[j].smooth!=65||ui->p.labels[j].value!=old||fabs(y-old)<.01)return 5;
    if(!ui->grab().save(app.arguments()[3]))return 6;
    ui->history(false);if(ui->p.labels[j].smooth!=0)return 7;
    ui->history(true);if(ui->p.labels[j].smooth!=65)return 8;
    ui->select(0);ui->runTrace();
    if(ui->p.count<=22)return 9;
    ui->slider->setValue(82);
    for(int i=0;i<ui->p.count;i++){
        auto &l=ui->p.labels[i];
        if(kind(l)==12&&l.smooth!=82)return 10;
        if(kind(l)==2&&l.start==time&&l.smooth!=65)return 11;
    }
    char msg[512];
    if(!model_export("qt-test.profile",&ui->p,wav.mono,wav.rate,wav.frames,msg,512))return 12;
    ui->labels="qt-test.labels";if(!ui->write(false)||!ui->read("qt-test.labels"))return 13;
    ui->history(false);ui->history(false);
    if(ui->p.count!=22)return 14;
    ui->tabs->setCurrentIndex(1);app.processEvents();ui->grab().save("drive.png");
    ui->tabs->setCurrentIndex(2);app.processEvents();ui->grab().save("design.png");
    recording_close();return 0;
}
