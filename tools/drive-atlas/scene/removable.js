function removable(){
 if(rig.k===4){zipDrive();return}
 const {k,W,D,H,Y,R,root,name}=rig,large=k===1,zip=k===4,mo=k===5,z=large?24:13.6,hw=large?66.65:zip?48:45,hl=large?66.65:zip?48:47;
 const film=stage(root,'Recording sheet',z,8,'media');film.position.y=Y;rig.rotating.push(film);
 let h=large?.7:zip?2.8:mo?2.5:1.28;
 for(let side of [-1,1]){
 let j=stage(root,side>0?'Upper jacket':'Lower jacket',z+side*h,8+side*17,side>0?'shelltop':'shellbottom');j.position.y=Y;
 const shape=large?poly([[-hw,-hl],[hw,-hl],[hw,-33.225],[hw-3.8,-33.225],[hw-3.8,-26.875],[hw,-26.875],[hw,hl],[-hw,hl]]):poly([[-hw,-hl],[hw,-hl],[hw,hl-4],[hw-4,hl],[-hw+2,hl],[-hw,hl-2]]);
 const slot=large?rect(0,45.85,12.7,35,6.35):rect(0,30,zip?20:12.4,28.8,1.3);
 shape.holes.push(slot);
 if(side<0||large)shape.holes.push(hole(0,0,large?19.85:12.8));
 if(large)shape.holes.push(hole(-24.55,6.65,3.175));
 else{for(let i of [-1,1])shape.holes.push(rect(i*(hw-6),-hl+8,4.2,6.8,.4))}
 extrude(j,large?'black':zip?'navy':mo?'case':'blue',0,0,0,large?.32:.76,shape,.06,14);
 if(!large){
 for(let i of [-1,1]){
 for(let y of [-hl+3,hl-5])disk(j,'case',i*(hw-3.3),y,side*.44,1,.08);
 box(j,'navy',i*(hw-1.6),0,-side*h*.46,.96,2*hl-9,h-.36);
 for(let y of [-hl+17,hl-10])disk(j,'navy',i*(hw-4.1),y,side*.44,1.8,.1);
 box(j,'case',i*(hw-6),-hl+8,side*.43,5.1,.38,.16);
 }
 if(side<0)box(j,'black',-hw+6,-hl+8,-.4,4.15,5.94,.5,.13);
 }else{
 for(let i of [-1,1])box(j,'case',i*(hw-3.1),0,-side*.27,5,hl*2-3,.22);
 box(j,'dark',0,hl-2,side*.22,121,3.2,.23,.09);
 for(let a of [-1,1])box(j,'iron',a*16,-hl+.72,side*.19,2,2,.19)
 }
 if(side>0){
 const m=tex(768,334,(c,w,h)=>{
 c.fillStyle=large?'#f2e7cb':'#f1efe6';c.fillRect(0,0,w,h);c.fillStyle=large?'#ce7545':zip?'#28569d':mo?'#424653':'#236688';c.fillRect(0,0,w,81);
 c.fillStyle='#fff';c.font='bold 47px Arial';c.fillText(zip?'100 MB':mo?'640 MB':large?'DS / DD':'2HD',23,57);c.font='bold 26px Consolas';c.fillText('86    /    STORAGE',476,50);
 c.fillStyle='#394451';c.font='italic 49px Georgia';c.fillText(large?'System  •  Disk 1':'Archive 01',32,164);
 for(let yy of [183,242,300])c.fillRect(24,yy,w-48,2)
 });
 sticker(j,m,large?-22:0,large?-44:-23.5,large?.247:.5,large?72:68,large?30:29.5);
 if(!large)for(let i of [-1,1])box(j,'navy',i*35,-24,.43,.63,37,.21)
 }
 label(j,-hw*.78,-hl*.73,side*.6,large?'Folded jacket':'Cartridge shell',large?'Access window, index aperture and write notch':'Two moulded halves and a media window');
 }
 if(!mo){
 for(let s of [-1,1]){
 let liner=stage(root,'Cleaning liner',z+s*(large?.31:.64),8+s*8,'liner');liner.position.y=Y;
 let angle=large?.34:.45;
 let cloth=new T.Shape();cloth.absarc(0,0,R-.38,0,TAU,false);
 cloth.holes.push(hole(0,0,large?19.96:13));
 if(large){cloth.holes.push(hole(-24.55,6.65,3.32));cloth.holes.push(rect(0,45.85,13.1,35.42,6.51))}else{cloth=new T.Shape();cloth.absarc(0,0,R-.38,PI/2+angle,TAU+PI/2-angle,false);cloth.absarc(0,0,13,TAU+PI/2-angle,PI/2+angle,true);cloth.closePath()}
 extrude(liner,'nylon',0,0,0,.18,cloth,0,54);
 for(let n=0;n<12;n++){let r=R-.85-n*1.35;ring(liner,'cream',0,0,s*.118,r,r-.16,.045,70,PI/2+angle,TAU-2*angle)}
 label(liner,-R*.69,0,.2,'Liner','Nonwoven cleaning layer')
 }
 }
 const sheet=new T.Shape();sheet.absarc(0,0,R,0,TAU,false);
 sheet.holes.push(hole(0,0,large?14.285:10));
 if(large)sheet.holes.push(hole(-24.52,6.63,1.27));
 extrude(film,mo?'mirror':zip?'oxide2':'oxide',0,0,0,mo?1:large?.08:.09,sheet,0,70);
 if(large){ring(film,'nylon',0,0,.12,18.3,14.4,.15);ring(film,'cream',0,0,.21,17.4,17.16,.06)}
 else{
 const hub=new T.Shape();hub.absarc(0,0,11.86,0,TAU,false);
 if(mo){hub.holes.push(hole(0,0,2.1));ring(film,'steel',0,0,-.7,8.5,2.25,.84);ring(film,'lube',0,0,.57,9.3,6,.22)}
 else{hub.holes.push(rect(0,0,4.2,4.2,.26));hub.holes.push(rect(7,1,3.5,4.9,.45));ring(film,'steel',0,0,-.5,5.13,3.64,.21);ring(film,'nickel',0,0,-.64,4.56,4.36,.18)}
 extrude(film,'alloy',0,0,-.04,.92,hub,.035,28);
 for(let side of [-1,1]){
 ring(film,'steel',0,0,side*.42,11.8,10.64,.53);
 torus(film,'nickel',0,0,side*.64,10.95,.15)
 }
 }
 label(film,0,-R*.78,.24,mo?'MO recording layer':'Flexible magnetic film',large?'Hub ring and punched index hole':'Spins inside a stationary cartridge');
 if(!large){
 let shutter=stage(root,'Sliding shutter',z,35,'shutter');shutter.position.y=Y;rig.shutter=shutter;
 let sh=rect(-8,31.3,44,31.5,1.2);sh.holes.push(rect(0,30.6,13.2,29.4,.46));
 for(let s of [-1,1]){
 extrude(shutter,zip?'dark':'alloy',0,0,s*(h+.62),.26,sh,.048,8);
 for(let n=0;n<3;n++)box(shutter,'steel',-23+n*2.7,31,s*(h+.802),.49,22,.097);
 }
 box(shutter,'steel',-8,47.23,0,43.7,.45,2*h+1.5,.18);
 label(shutter,-17,35,h+1,'Shutter','Metal bridge across the head window')
 }
 let motor=spindle(large?12.75:8.7,16);
 disk(motor,'steel',0,0,z-2.7,large?16.8:11.5,3.2);
 disk(motor,'nickel',0,0,z-1.5,large?13.9:2,2.4);
 if(!large&&!mo)disk(motor,'steel',7,1,z-.89,1.2,1.8);
 if(large){let cap=stage(root,'Conical clamp',z+4.4,41,'deck');cap.position.y=Y;
 disk(cap,'iron',0,0,0,15,5);disk(cap,'alloy',0,0,2.6,10,1.7);screw(cap,0,0,3.6,2.8,'cross');box(cap,'steel',-29,0,6,63,10,2.2,.68)}
 if(mo){pickup(z);return}
 let head=stage(root,'Carriage and guide rods',0,45,'head'),rail=Y+.44*R,last=D/2-16.5;
 const slide=group(head,'Head carriage',0,0,z);rig.slide=slide;
 for(let i of [-1,1]){
 pipe(head,'nickel',[i*9.67,rail,z+4.4],[i*9.67,last,z+4.4],1.22,24);
 for(let y of [rail,last-3]){
 box(head,'iron',i*9.67,y,z+4.44,6,4.4,4.5,.4);screw(head,i*9.67,y,z+6.84,1.25,'cross')}
 box(slide,'dark',i*8.83,10,3.9,4.4,11.8,5.1,.65)
 }
 box(slide,'iron',0,13,1.7,18,11,8.5,.65);
 for(let s of [-1,1]){
 box(slide,'black',0,5,s*2.45,8.4,15,2.65,.53);
 box(slide,'cream',0,0,s*.83,6.6,4.33,1.45,.31);
 box(slide,'lube',0,0,s*.103,2.3,3.28,.062);
 for(let x of [-.56,0,.56])box(slide,x?'steel':'dark',x,0,s*.064,.14,2.63,.036);
 box(slide,'steel',0,6,s*3.93,6.87,14.8,.26,.092);
 for(let i of [-1,1])screw(slide,i*1.7,9,s*4.11,.71,'cross')
 }
 for(let x of [-1,1])curve(slide,'nickel',[[x*4,15,7],[x*4,10,6.1],[x*1.9,1,4.3]],.31,13);
 helix(slide,'steel',[-4,13,6.4],[4,13,6.4],1.27,.23,9);
 for(let i=0;i<6;i++)curve(slide,i%2?'flex':'amber',[[3,3,2+i*.43],[5.3,9,3+i*.42],[13,10,4+i*.44],[17,14,1+i*.46],[15,19,-6+i*.49]],.25,18);
 if(k===0){
 let step=group(head,'Lead screw stepper',-15,last-9,z+4);
 pipe(step,'steel',[0,-2.5,0],[0,9,0],7.28,40);pipe(step,'iron',[0,-3.3,0],[0,-2,0],7.5,40);
 pipe(step,'steel',[0,-4,0],[0,rail-last+10,0],1.2,20);
 let thread=group(step,'Helical lead');rig.thread=thread;rig.pitch=(last-14-rail)/16;
 helix(thread,'nickel',[0,-4,0],[0,rail-last+10,0],1.32,.32,16);
 box(slide,'nylon',-12.7,8,4.3,6,2.8,3,.32);
 label(step,0,1,7.44,'Stepper motor','Threaded shaft converts phase steps into travel')
 }else if(zip){
 for(let i of [-1,1])box(head,'case',6*i,last-12,z+3.1,5,21,6,.45);
 for(let i=0;i<7;i++)torus(slide,'coil',0,18,1.4+i*.53,5,.3,32);
 label(slide,0,18,5,'Linear voice coil','A translating coil moves the two heads')
 }else{
 disk(head,'iron',-26,last-16,z+1,13.6,15.2);disk(head,'steel',-26,last-16,z+8.84,13,1);
 let capstan=group(head,'Band drive',-26,last-16,z+11);rig.beltShaft=capstan;disk(capstan,'alloy',0,0,0,5.8,4.3);screw(capstan,0,0,2.25,1.58,'cross');
 followBand(head,'Carriage band',-20.2,last-16,z+11,11,3.6);
 box(slide,'alloy',-14,11,10.2,12.3,3,2.15);
 label(head,-26,last-16,z+14,'Carriage motor','Capstan with steel band linkage')
 }
 label(slide,0,0,4.2,'Read / write heads','Opposing ceramic shoes and spring-loaded upper arm');
}
function pickup(z){
 const {root,Y,R,k}=rig,mo=k===5;
 let fixed=stage(root,'Optical deck',0,-8,'head'),g=group(fixed,'Optical sled',0,0,z-7.3);rig.slide=g;
 let y0=Y+14.9,end=Y+R+6;
 if(!mo){
   // Compact pickup board on the moving sled. Local negative Z faces the deck.
   let daughter=group(g,'Pickup electronics',0,0,-3.87);
   const p=(x,n,leadPitch,body)=>{
      box(daughter,'black',x,0,-.56,body,leadPitch*n+.46,.95,.1);
      for(let d of [-1,1])for(let i=0;i<n;i++){
        let y=leadPitch*(i-(n-1)/2);
        box(daughter,'gold',x+d*(body*.5+.6),y,-.06,1.24,leadPitch*.58,.114);
        box(daughter,'nickel',x+d*(body*.5+.6),y,-.16,1.02,leadPitch*.46,.155);
        box(daughter,'nickel',x+d*(body*.5+.19),y,-.32,.19,leadPitch*.45,.45);
        box(daughter,'nickel',x+d*(body*.5+.07),y,-.52,.39,leadPitch*.45,.12)
      }
      disk(daughter,'iron',x-body*.37,leadPitch*(n/2-.91),-1.04,.26,.048,16);
   };
   p(5.2,k>=10?12:8,.54,4.75);
   p(-4.3,8,.62,4.22);
   for(let i=0;i<5;i++){
     const x=-6.1+i*3.46;
     box(daughter,'cream',x,-5.27,-.32,1.58,.81,.61,.07);
     for(let side of [-1,1])box(daughter,'nickel',x+side*.79,-5.27,-.33,.4,.85,.66);
   }
   const contacts=k>=10?45:24,spacing=9.7/(contacts-1);
   function via(x,y){
     disk(daughter,'gold',x,y,-.066,.153,.045,12);
     disk(daughter,'black',x,y,-.098,.089,.036,10)
   }
   for(let i=0;i<contacts;i++){
     const x=(i-(contacts-1)/2)*spacing,stop=4.23+(i%2)*.58;
     box(daughter,'gold',x,7.36,-.87,spacing*.56,1.16,.11);
     box(daughter,'nickel',x,6.53,-.42,spacing*.48,.18,.79);
     box(daughter,'coil',x,(stop+6.53)/2,-.035,spacing*.4,6.53-stop,.048);
     via(x,stop)
   }
   for(let [x,n,step,b] of [[5.2,k>=10?12:8,.54,4.75],[-4.3,8,.62,4.22]]){
     for(let i=0;i<n;i++)for(let d of [-1,1]){
       let y=step*(i-(n-1)/2),len=.45+.21*(i%2),a=x+d*(b/2+1.17);
       box(daughter,'coil',a+d*len*.5,y,-.035,len,.15,.048);via(a+d*len,y)
     }
   }
   label(daughter,5.2,0,-1,'Laser drive stage',k>=10?'LPC-812R pickup. The diagram shows a 24-pin laser driver and three differential write channels. Device marking and package geometry are unresolved.':k===9?'The SF-HD67 pickup uses CD and DVD sources. Q102 and Q104 select the laser. Package shown schematically.':k===6?'CD read laser control includes Q101. This package is illustrative.':'KRS-340B pickup. The MT1516 handles power feedback. The laser driver marking is unknown.');
   label(daughter,-4.3,0,-1,'Detector electronics',k>=10?'CXA2694N detector on the LPC-812R pickup. The main board AN22113A processes its RF and servo signals. Footprint approximate.':k===7||k===8?'CXA2660N is shown in the KRS-340B pickup diagram. Package geometry is approximate.':'Photodiode signals feed the RF front end. Package and location are illustrative.');
 }
 for(let s of [-1,1]){
 pipe(fixed,'nickel',[s*13,y0,z-8],[s*13,end,z-8],1.67,24);
 for(let y of [y0,end]){box(fixed,'iron',s*13,y,z-8,6,5,6,.75);screw(fixed,s*13,y,z-4.89,1.34,'cross')}
 pipe(g,'steel',[s*13,-7,-.7],[s*13,7,-.7],2.65,24);
 box(g,'case',s*10,0,-1,4.8,15.4,4,.63)
 }
 if(!mo){
 pipe(fixed,'steel',[-19,y0,z-9],[-19,end,z-9],1.41,22);
 let thread=group(fixed,'Sled drive screw',-19,y0,z-9);rig.thread=thread;rig.pitch=(end-y0)/21;
 helix(thread,'nickel',[0,0,0],[0,end-y0,0],1.56,.37,21);
 pipe(fixed,'steel',[-19,end,z-9],[-19,end+15,z-9],7.6,38);pipe(fixed,'dark',[-19,end,z-9],[-19,end+1,z-9],7.88,38);
 box(g,'nylon',-16,3,-1.7,8.6,5,3.5,.41);
 label(fixed,-19,end+6,z-1,'Sled motor','Lead screw and travelling nut')
 }
 box(g,'iron',0,.2,-.44,20,19,5.8,.93);box(g,'pcb',1,1,-3.49,21,17,.75,.19);
 box(g,'black',0,0,2.36,14.6,15.1,1.67,.67);
 for(let s of [-1,1]){
 box(g,'steel',s*6,0,3.72,2.37,11,3.4,.36);
 box(g,'iron',s*4.67,0,3.79,1.1,9,2.6,.24);
 for(let i=0;i<4;i++){let p=torus(g,'coil',s*(3.52+i*.24),0,3.77,2.25,.148,22);p.rotation.y=PI/2;p.scale.x=.51}
 for(let i of [3.4,4.28])pipe(g,'gold',[s*4.37,-2,i],[s*4.37,7.2,i],.086,8)
 }
 const lens=group(g,'Two-axis lens',0,0,4.73);rig.lens=lens;
 ring(lens,'dark',0,0,0,3.85,2.52,1.73);ring(lens,'lube',0,0,.9,3.14,2.57,.22);
 let glass=mesh(lens,new T.SphereGeometry(2.64,40,18),'glass',0,0,.57);glass.scale.z=.45;
 torus(lens,'teal',0,0,1.15,2.25,.095,40);
 for(let x of [-6.5,6.5])for(let y of [-7.82,7.82])screw(g,x,y,2.58,.74,'cross');
 pipe(g,'nickel',[5,-6,0],[12,-6,0],2.43);
 if(mo){
 box(g,'cream',0,8,-3.54,10,3.4,1.22,.19);
 flexLead(fixed,'Signal ribbon',9.4,s=>[[0,Y+s.radius+9,z-10.62],[0,Y+s.radius+11.5,4.39],[0,Y+s.radius+16,6.99],[0,49,6.12],[0,52,3.74]],0,'white');
 box(fixed,'iron',0,52,3.48,13,4,1.7,.26)
 }else{
 box(g,'cream',0,8,-3.54,11,3.3,1.47,.29);
 flexLead(fixed,'Signal ribbon',9.4,s=>[[0,Y+s.radius+8,z-10.67],[0,Y+s.radius+14,z-11.9],[0,Y+s.radius+17.4,z-16],[0,Y+s.radius+11,4.7],[0,8,4.12],[0,3,3.1]],0,'white');
 box(fixed,'iron',0,3,3.18,13,4,1.8,.26)
 }
 if(mo){let top=group(fixed,'Bias magnet');rig.bias=top;box(top,'iron',0,11,z+5.9,7,26,2.3,.51);disk(top,'coil',0,0,z+4.5,4,2.7);disk(top,'dark',0,0,z+2.55,3.6,1.44);label(top,0,0,z+7,'Field head','Opposes the optical spot')}
 label(lens,0,0,1.5,'Objective lens','Focus and tracking coils on the suspended carrier');
 label(g,11,-5,1,'Optical pickup','Laser package, sled guide and flexible lead')
}
function optical(){
 const {root,Y,R,H,k,name}=rig,z=24.2;
 let deck=stage(root,'Loading tray',0,-26,'base');
 let tray=rect(0,Y,132,142,4);tray.holes.push(hole(0,Y,61.1));
 extrude(deck,'case',0,0,z-2.49,2.7,tray,.28,32);
 ring(deck,'dark',0,Y,z-3.35,61.38,56.74,2.3,152,PI*.67,PI*1.66);
 for(let i of [-1,1]){
 box(deck,'black',i*65,Y,z-6.44,5,129,5,.64);
 for(let j=0;j<39;j++)box(deck,'lube',i*63.9,Y-55+j*2.5,z-8.74,3.4,1.23,1,.3)
 }
 for(let [x,y,r] of [[-45,Y-51,10],[-29,Y-55,6.87],[-19,Y-58,4.5]]){
 disk(deck,'nylon',x,y,12,r,3.3);disk(deck,'steel',x,y,14,2,1.4);
 for(let j=0;j<r*3.6;j++){let a=TAU*j/Math.floor(r*3.6);box(deck,'cream',x+r*cos(a),y+r*sin(a),12,2,1,3.24,0,a)}
 }
 const rot=spindle(15.7,14);disk(rot,'dark',0,0,20.72,14.64,4.65);ring(rot,'rubber',0,0,23.28,13.85,8.3,.67);disk(rot,'steel',0,0,23.85,7.3,3.1);
 let cap=stage(root,'Floating clamp',z+2.42,41,'clamp');cap.position.y=Y;rig.rotating.push(cap);
 let bridge=stage(root,'Clamp bridge',z+7,51,'clamp');
 let clamp=rect(0,Y,135,39,4);clamp.holes.push(hole(0,Y,14.61));
 for(let x of [-1,1])clamp.holes.push(rect(38*x,Y,31,25,5.2));
 extrude(bridge,'alloy',0,0,0,1.1,clamp,.21,15);
 ring(bridge,'steel',0,Y,-1.08,17.41,14.21,1.57,96);
 for(let x of [-1,1]){
 box(bridge,'steel',65*x,Y,1.1,8,36,2.1,.69);
 for(let y of [-12,12])screw(bridge,65*x,Y+y,2.28,1.64,'cross')
 }
 label(bridge,-26,Y,.62,'Clamp bridge','Retains the magnetic upper puck');
 disk(cap,'cream',0,0,0,16.3,3.56);ring(cap,'steel',0,0,2.13,13.5,8,1.4);disk(cap,'dark',0,0,2.16,7.9,1.56);screw(cap,0,0,3.15,2.21);
 label(cap,0,0,3.28,'Upper puck','Magnetic centering clamp');
 pickup(z);
 rig.labelAngle=0;rig.sectors=[];
 let medium=stage(root,'Optical medium',z,26,'media');medium.position.y=Y;rig.rotating.push(medium);
 let texture=tex(1536,1536,()=>{},.12,.42),dvd=k>8,reverse=gloss(.7,'optical','');
 rig.labelMat=texture;rig.foil=reverse.map.image;
 for(let section of [false,true]){
 let part=group(medium,section?'Section through data zone':'Complete disc');if(section)rig.section=part;else rig.whole=part;
 let alpha=section?PI*.67:0,len=section?PI*1.66:TAU;
 ring(part,'steel',0,0,-.05,R,7.5,1.11,198,alpha,len);
 ring(part,'alloy',0,0,.55,R-.26,7.62,.08,180,alpha,len);
 const print=radial(part,null,0,0,.667,59.15,23,texture,alpha,len);
 const read=radial(part,null,0,0,-.636,59.15,dvd?23.4:24,reverse,alpha,len);
 if(section){rig.sectors.push(print,read);print.userData.dynamic=read.userData.dynamic=true}
 ring(part,'nickel',0,0,.62,22.94,21.32,.05,142,alpha,len);
 ring(part,'lube',0,0,.62,19.41,18.96,.06,142,alpha,len);
 ring(part,'mirror',0,0,.62,16,15,.07,132,alpha,len);
 if(!section){ring(part,'nickel',0,0,-.625,15.8,15.48,.21,140);ring(part,'lube',0,0,-.629,21.14,20.72,.09,140)}
 if(dvd)ring(part,'dark',0,0,0,R+.02,R-.32,.089,150,alpha,len);
 for(let i=0;i<67;i++){let a=PI*1.2+i*.018;ring(part,'iron',0,0,.636,21,20,.059,3,a,i%4?.005:.012)}
 }
 label(medium,-32,-25,.7,'Optical medium','120 mm diameter and 15 mm centre hole');
}


// The Zip carriage enters through an end aperture. Its arm pair runs
// between the liners, so the top of the cassette has no head window.
function zipDrive(){
 const {root,Y,R,D}=rig,z=13.1;
 let film=stage(root,'Recording sheet',z,8,'media');film.position.y=Y;rig.rotating.push(film);
 ring(film,'oxide2',0,0,0,R,11,.10,156);
 ring(film,'lube',0,0,-.7,12.6,4.2,1.56,80);ring(film,'alloy',0,0,-1.62,11.44,4.7,.35,88);
 ring(film,'steel',0,0,-1.86,8.5,5,.3,60);disk(film,'dark',0,0,-.3,4.2,.72);
 for(let i=0;i<6;i++)disk(film,'iron',9.7*cos(TAU*i/6),9.7*sin(TAU*i/6),-1.89,.59,.19);
 label(film,26,10,.23,'Flexible magnetic film','Rotating film and centre boss between the liners');
 for(let s of [-1,1]){
 let g=stage(root,s>0?'Upper jacket':'Lower jacket',z+s*3.13,8+s*17,s>0?'shelltop':'shellbottom');g.position.y=Y;
 let panel=rect(0,0,94.4,96.5,5.64);
 if(s<0)panel.holes.push(hole(0,0,14.18));
 for(let x of [-1,1])panel.holes.push(rect(42*x,-38.9,3.8,5.58,1.55));
 extrude(g,0x263344,0,0,0,.81,panel,.16,12);
 for(let x of [-1,1]){
 box(g,'case',46.1*x,0,-s*1.65,1.53,88,3.03,.22);
 box(g,'dark',x*40.9,0,s*.49,1.17,64,.28,.14);
 for(let i=0;i<9;i++)box(g,0x1b2532,x*43.36,-23+i*2.35,s*.57,3.21,1,.28,.12);
 for(let y of [-44,44]){disk(g,'dark',x*42,y,s*.53,1.36,.16);disk(g,'iron',x*42,y,s*.62,.84,.13)}
 box(g,0x253243,x*27,46.6,-s*1.65,31,2,3.03,.18)
 }
 box(g,'case',0,-47.1,-s*1.65,84,1.33,3.03,.19);
 if(s>0){
 const m=tex(768,632,(c,w,h)=>{
 c.fillStyle='#efece6';c.fillRect(0,0,w,h);c.fillStyle='#25436b';c.fillRect(0,0,w,123);
 c.fillStyle='#fff';c.font='bold 67px Arial';c.fillText('250 MB',31,86);c.font='bold 28px Consolas';c.fillText('MAGNETIC   04',505,76);
 c.fillStyle='#394451';c.font='italic 49px Georgia';c.fillText('Archive 01',32,212);
 for(let yy=244;yy<=585;yy+=69)c.fillRect(27,yy,w-54,2);
 c.fillStyle='#4a6695';c.fillRect(0,h-34,w,34)});
 sticker(g,m,0,-4,.64,75,61.8);
 extrude(g,'black',0,35,.58,.21,poly([[-5,0],[0,6],[5,0],[2,0],[2,-3],[-2,-3],[-2,0]]));
 }else{
 ring(g,'black',0,0,-.62,15.87,14.18,.28);
 for(let x of [-1,1])for(let n=0;n<3;n++)box(g,'dark',x*29,23+n*3,-.56,13,1.05,.26,.12);
 let tag=tex(524,108,(c)=>{c.fillStyle='#eee';c.fillRect(0,0,524,108);c.fillStyle='#111';barcode(c,20,10,480,63);c.font='18px Consolas';c.fillText('86   •    R E M O V A B L E    /    100 MB',20,97)});
 sticker(g,tag,0,-32,-.64,55,11).rotation.x=PI
 }
 label(g,-30,-24,s*.7,s>0?'Cartridge cover':'Cartridge base','Head access is through the narrow leading edge');
 let liner=stage(root,'Cleaning liner',z+s*2.12,8+s*8,'liner');liner.position.y=Y;
 ring(liner,'nylon',0,0,0,R+1,14.47,.18,108,PI/2+.24,TAU-.48);
 label(liner,-21,-25,.3,'Liner','Thin internal cleaning layer')
 }
 let gate=stage(root,'Edge door',z,35,'shutter');gate.position.y=Y+47.8;rig.shutter=gate;
 box(gate,'steel',0,0,0,24,.82,5.77,.24);for(let s of [-1,1])box(gate,'iron',0,-1.35,s*2.6,23,2.4,.4,.12);
 label(gate,0,0,3,'Edge door','The drive moves this shutter aside to admit the heads');
 let rotor=spindle(7.23,15.4);
 disk(rotor,'dark',0,0,z-3.68,12.7,2.76);disk(rotor,'nickel',0,0,z-2.85,4.03,3.31);ring(rotor,'lube',0,0,z-2.1,10.6,4.26,.4);label(rotor,8,0,z-2,'Ring magnet','Magnetic coupling to cartridge hub');
 let head=stage(root,'Linear actuator',0,43,'head'),g=group(head,'Head carriage',0,0,z);rig.slide=g;
 for(let s of [-1,1]){
 pipe(head,'steel',[s*8.6,29,z],[s*8.6,56,z],1.28,24);
 box(head,'iron',s*12,43,z,4.89,25.9,11,.76);
 box(head,'steel',s*8.6,54.8,z,4.58,2,6,.45);
 box(g,'case',s*7.7,28.59,0,3.4,6.16,6.22,.44);
 let tab=poly([[-4.5,25],[-3,13],[-1.4,-1],[1.4,-1],[3,13],[4.5,25]]);
 tab.holes.push(hole(0,16,1.43));tab.holes.push(hole(0,8,.99));
 extrude(g,'nickel',0,0,s*1.12,.28,tab,.05,12);
 box(g,'cream',0,0,s*.53,2.28,2.55,.86,.07);
 box(g,'iron',0,-.73,s*.123,1.32,.42,.09);
 for(let i of [-1,1])rod(g,'amber',[1.04*i,1,s*1.33],[i*3.76,23],.22,.13)
 }
 box(g,'dark',0,27,0,16,6.49,5.7,.57);
 for(let j=0;j<12;j++){let o=torus(g,'coil',0,33,0,4,.26,28);o.rotation.x=PI/2;o.position.y=30+j*.51;o.scale.x=1.36}
 for(let i of [-1,1])box(head,'steel',i*2.23,43,z,3.8,25,2.79,.44);
 box(head,'case',0,56,z,24,1.78,10,.46);
 let shield=stage(root,'Zip actuator shield',0,56,'yoke');
 for(let s of [-1,1]){
 let g=s>0?shield:head;
 box(g,'iron',0,43,z+s*6.92,27,26,.88,.36);
 for(let i of [-1,1]){
 box(g,'amber',i*3.54,44,z+s*5.61,5,20,1.52,.23);screw(g,i*10.6,51,z+s*7.42,1.12,'cross');
 }
 }
 box(head,'blue',18,46,z,5.1,19,2.7,.58,-.26);
 disk(head,'steel',19.4,39,z+1.6,2.4,1.1);screw(head,19.4,39,z+2.21,1.1,'cross');
 helix(head,'nickel',[21,41,z],[22,54,z],1.22,.15,18);
 pipe(head,'coil',[26,37,z],[26,47,z],3.7,28);
 for(let y of [37,47])box(head,'steel',26,y,z,8,1,7,.39);
 pipe(head,'alloy',[26,46,z],[26,52,z],1.45);
 let detector=stage(root,'Cartridge detector',0,-8,'base');box(detector,'pcb',-29,31.7,6.32,20,9,1.21,.35);for(let n=0;n<3;n++){let x=-34+5.1*n;box(detector,'black',x,31,9.12,4.14,4.9,4.78,.53);disk(detector,'glass',x,31,11.67,1.1,.68)}
 label(head,26,41,z+4,'Release solenoid','Return spring and carriage latch');
 label(shield,0,43,z+7,'Actuator shield','Support plate and two upper bar magnets');
 label(g,0,0,1.5,'Flexure pair','Heads enter through the open edge of the cartridge');
 label(g,0,32,4,'Linear voice coil','Copper winding translates along the magnetic core')
}
