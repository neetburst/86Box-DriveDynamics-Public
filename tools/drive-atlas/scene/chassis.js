function chassis(){
 const {W,D,H,k,hdd,opt,root,Y,R}=rig,w=W/2,d=D/2;
 let body=stage(root,'Base casting',0,-32,'base'),lid=stage(root,'Upper cover',0,69,'lid'),front=stage(root,'Front panel',0,-28,'base');
 let shell=hdd?'case':'shell',edge=hdd?'iron':'steel',f=-d-1;
 const base=rect(0,-7.7,W-1,D-16,3);for(let i of [-1,1])for(let j of [-1,1])base.holes.push(hole(i*(w-5),j*(d-25),1.8));
 extrude(body,shell,0,0,1.15,2.25,base,.18,6);
 for(let i of [-1,1]){
 box(body,shell,i*(w-1.08),-5,H*.48,1.94,D-10,H*.94,.48);
 for(let j=0;j<3;j++){
 let y=-d+16+j*(D-36)/2,z=H*.37;
 let o=ring(body,edge,i*(w+.15),y,z,3.8,1.54,.48,30);o.rotation.y=PI/2;
 let s=disk(body,'black',i*(w+.18),y,z,1.57,.16);s.rotation.y=PI/2;
 if(!hdd){for(let q=0;q<4;q++)box(body,'iron',i*(w+.04),y-6+q*3,H*.76,.12,1,4.4,.05)}
 }
 for(let y of [-d+8,d-21]){
 disk(body,edge,i*(w-5),y,(H-2)*.5,3.45,H-2);
 disk(body,'dark',i*(w-5),y,H-1.98,1.62,.28);
 ring(body,'nickel',i*(w-5),y,H-1.86,2.2,1.55,.24)
 }
 }
 box(body,shell,0,d-15.5,7.3,W-3,1.2,10.5,.4);
 box(body,edge,0,d-8,11.87,W-3,15.5,1.35,.35);
 box(body,shell,0,d-1.6,(H+10.7)/2,W-2,2.4,H-12.1,.38);
 box(body,shell,0,d-14.9,(H+10.7)/2,W-3,1.86,H-12.1,.32);
 for(let i of [-1,1]){
 box(body,shell,i*(w-1),d-4,H*.47,1.78,8.52,H*.942,.33);
 let bolt=disk(body,'lube',i*(w-6.7),d-.3,15.35,2.01,.71);bolt.rotation.x=PI/2;
 for(let j=0;j<2;j++){let slot=box(body,'black',i*(w-6.7),d+.09,15.35,2.62,.23,.47);slot.rotation.y=1.57*j-.2}
 }
 if(hdd){box(body,'iron',0,d-.45,13.2,W-5,.38,1.25,.12);
 badge(body,'J1    •    '+(k===2?'ATA    /    AT BUS':'CONTROL  /  DATA'),0,d-.28,17.4,36,4.4,'#272d30','#c4c6bc','front').rotation.set(PI/2,0,PI,'ZYX')
 }else{for(let i=-5;i<=5;i++)box(body,'iron',i*5.25,d-.31,H*.53+5.4,3.8,.24,2.77,.12)}

 if(hdd){
 box(body,'case',0,-d+1.4,H*.49,W-1,2.5,H*.95,.55);
 // A contoured wall wraps around the recording surface
 const r=R+1.1;
 for(let a of [[.02,.52],[2.5,1.65],[4.32,1.9]])ring(body,'iron',0,Y,(H-1)*.5,r+1.2,r,H-2.5,50,...a);
 for(let [x,y,rr] of [[-w+12,-d+12,7],[w-12,-d+12,7],[-w+12,d-31,7]]){
 disk(body,'iron',x,y,H*.43,rr,H*.73);ring(body,'case',x,y,H*.83,rr-1,rr-2,2);
 screw(body,x,y,H*.84,2.8)}
 // Recirculation filter and flexible circuit feedthrough
 box(body,'nylon',-w+10,Y+R-6,H*.45,9,18,H*.56,1.25,-.24);
 for(let j=-4;j<=4;j++)box(body,'cream',-w+10+j*.36,Y+R-6+j*1.52,H*.739,8,.56,.4,0,-.24);
 let floor=rect(0,0,W-6,D-5,6);floor.holes.push(rect(0,0,W-9,D-8,5));
 extrude(lid,'rubber',0,0,H-1.62,.83,floor,.1,8)
 }
 const sheet=rect(0,0,W-1,D-1.2,hdd?4.6:1.55);
 extrude(lid,hdd?'alloy':'steel',0,0,H-.72,1.1,sheet,.22,10);
 if(hdd){
 disk(lid,'steel',0,Y,H+.06,R-.88,.37);disk(lid,'alloy',0,Y,H+.41,R-2.1,.54);
 ring(lid,'nickel',0,Y,H+.77,R-1.6,R-2.5,.29);disk(lid,'steel',0,Y,H+.83,9,.44);
 screw(lid,0,Y,H+1.1,2.5);
 for(let j=0;j<3;j++)box(lid,'steel',w-12,d-36+j*3,H+.08,11,1.5,.55,.3,-.24);
 driveLabel(lid,0,d*.28,H+1.6,W*.72,W*.59,k===2?'HARD DISK':'FIXED DISK',k===2?'7200.7 • PATA':'ST • BAND',k===2?'120 GB':'20 MB')
 }else{
 for(let i of [-1,1]){
 box(lid,'shell',i*(w-8),0,H+.05,6,D-26,.9,.42);
 for(let j=0;j<6;j++)box(lid,'iron',i*(w-18),d-22-j*3,H+.01,9.5,1,.28,.13)
 }
 disk(lid,'shell',0,Y,H+.03,opt?19:12,.62);ring(lid,'steel',0,Y,H+.4,opt?16:9,opt?15:8,.25);
 driveLabel(lid,0,d*.38,H+.74,W*.52,W*.427,opt?'OPTICAL':k===4?'REMOVABLE':k===5?'MO DRIVE':'DISKETTE',opt?'PICKUP / '+k:'SERIES '+k,rig.name)
 }
 for(let i of [-1,1])for(let y of [-d+8,-7,d-21])screw(lid,i*(w-5),y,H+.13,1.8,hdd?'torx':'cross');
 label(lid,-w*.44,d*.3,H+1,'Upper cover',hdd?'Stamped lid and perimeter seal':'Pressed sheet with folded edges');
 label(body,w,-d+16,H*.37,'Chassis','Side mounting boss and threaded hole');
 if(hdd)return;
 const face=k===4?'navy':'cream',slot=opt?H*.65:k===1?H*.63:H*.54;
 box(front,face,0,f,H*.5,W+1,4.5,H-.6,1);
 if(opt){
 box(front,'dark',0,f-2.24,slot,W-10,1,H*.44,.4);
 box(front,'nylon',0,f-2.72,slot,W-11,1.65,H*.40,.65);
 box(front,'cream',0,f-3.21,slot,W-12,1,H*.38,.44);
 badge(front,rig.name,-w*.65,f-3.76,slot,30,7);
 badge(front,k===6||k===9?'READ':'REWRITABLE',w*.63,f-3.76,slot,26,4.5);
 let y=f-2.27;
 for(let [x,r,col] of [[-w+12,3,'iron'],[-w+12,2.4,'black'],[w*.42,.82,'dark']]){let o=disk(front,col,x,y-(3.1-r)*.2,8,r,.4);o.rotation.x=PI/2}
 box(front,'iron',-w+28,y,8,15,1,3.6,.4);
 for(let j=-5;j<=5;j++)box(front,'lube',-w+28+j*1.2,y-.6,8,.48,.8,2.9,.13)
 }else{
 const width=k===0?94:k===1?137:97;
 box(front,'dark',0,f-2.3,slot,width,.9,k===1?4:k===0?6.6:8,.38);
 if(k!==1)box(front,k===4?'navy':'nylon',0,f-2.83,slot+.58,width-2,.6,k===0?4.15:5.6,.22);
 if(k===1){
 let o=disk(front,'iron',w-16,f-3.6,slot,5.9,3.6);o.rotation.x=PI/2;
 box(front,'case',w-16,f-6.1,slot-7,6,5,21,1);
 for(let j=0;j<4;j++)box(front,'iron',w-16,f-8.6,slot-8-j*1.7,5,.36,.78)
 }
 }
 if(k!==1){
 box(front,'iron',w-17,f-2.26,5.6,17,1,5.3,.44);
 box(front,face,w-17,f-3.6,5.6,15.7,3.6,4.3,.53);
 badge(front,'▲',w-17,f-5.46,5.6,5,2.9,k===4?'#263f67':'#ddd8c5')
 }
 let x=opt?-w+49:-w+13;
 box(front,'iron',x,f-2.26,5.6,7,1,3.2,.45);
 rig.indicator=mat('teal').clone();rig.indicator.emissive.setHex(0x20ee8a);
 box(front,rig.indicator,x,f-2.84,5.6,5.6,.69,2,.29);
 label(front,w-17,f-5,6,k===1?'Door latch':'Eject control',k===1?'Quarter-turn clamp':'Front panel release');
}
function spindle(z,r=17){
 const {root,Y,k,hdd,opt}=rig;
 let g=stage(root,'Spindle motor',0,-16,'motor'),s=group(g,'Fixed windings',0,Y,0),rot=stage(root,'Rotor',0,-9,'motor');rot.position.y=Y;rig.rotating.push(rot);
 let h=z-2.6;
 if(k===1){
 const x=-50,y=34,large=26,small=7;
 disk(s,'steel',x,y,h-3,12,12);disk(s,'iron',x,y,h+3.1,11,1);let pulley=group(s,'Offset motor pulley',x,y,0);rig.pin=pulley;
 disk(pulley,'alloy',0,0,h+4.4,small,2.8);disk(pulley,'iron',0,0,h+6.1,3,1);
 box(pulley,'black',3.4,0,h+5.88,3.8,.51,.17);screw(pulley,0,0,h+6.63,1.53,'cross');
 disk(rot,'steel',0,0,h+4.4,large,2.8);ring(rot,'alloy',0,0,h+5.9,large-1,large-4,.66);
 const off=atan2(y,x),a=Math.acos((large-small)/hypot(x,y));
 for(let b of [off-a,off+a])rod(s,'rubber',[large*cos(b),large*sin(b),h+4.4],[x+small*cos(b),y+small*sin(b)],1.2,2.38);
 ring(s,'rubber',0,0,h+4.4,large+.6,large-.6,2.36,80,off+a,TAU-2*a);
 ring(s,'rubber',x,y,h+4.4,small+.6,small-.6,2.36,42,off-a,2*a);
 for(let i=0;i<60;i++){let b=i*TAU/60;box(rot,'dark',24*cos(b),24*sin(b),h+6.29,1.7,.54,.07,0,b)}
 label(s,x,y,h+7,'Motor pulley','Offset motor with a flexible belt');
 z+=6
 }else{
 disk(s,'iron',0,0,h-.84,r+1,1.6);disk(s,'pcb',0,0,h+.04,r-.34,.32);
 for(let i=0;i<12;i++){
 let a=i*TAU/12,x=r*.64*cos(a),y=r*.64*sin(a);
 box(s,'steel',x,y,h+1.24,r*.54,r*.22,2.25,.25,a);
 for(let j=0;j<6;j++){
 const u=r*(.44+j*.076);
 let p=torus(s,j%3===0?'flex':'coil',u*cos(a),u*sin(a),h+1.64,r*.118,r*.022,16);
 p.rotation.set(0,PI/2,a,'ZYX');p.scale.x=.71
 }
 box(s,'steel',r*.92*cos(a),r*.92*sin(a),h+1.5,r*.09,r*.32,2.5,.24,a);
 }
 ring(rot,'steel',0,0,h+3.38,r+.2,4.2,.53);
 ring(rot,'iron',0,0,h+1.9,r+.5,r-.15,3.4);
 ring(rot,'nickel',0,0,h+3.7,r-.6,r-1.4,.25);
 for(let i=0;i<5;i++){let a=i*TAU/5;disk(rot,'dark',.66*r*cos(a),.66*r*sin(a),h+3.68,r*.055,.08)}
 label(s,r*.66,0,h+1.2,'Stator','Copper windings and iron teeth');
 label(rot,-r*.77,0,h+3.81,'Rotor cup','This bell rotates with the hub');
 }
 disk(s,'steel',0,0,h*.53,5.7,h*.85);
 disk(rot,'nickel',0,0,z+1.35,4.7,4.1);
 disk(rot,'iron',0,0,z+2.6,3.1,3.2);
 for(let j=0;j<3;j++){let a=TAU*j/3;let x=(r+3)*cos(a),y=(r+3)*sin(a);
 rod(s,'steel',[(r-2)*cos(a),(r-2)*sin(a),h-1.2],[x,y],4.7,1);disk(s,'steel',x,y,h-1.2,3.2,1);screw(s,x,y,h-.68,1.23,'cross')}
 return rot
}
function hardDisk(){
 const {root,Y,R,k,H,D,W}=rig,old=k===3;
 let z=old?22:14.5,delta=old?7.4:5.4,n=old?2:2,th=old?1.95:1.18,bore=old?17:12.5;
 const rotor=spindle(old?9:5.4,old?19:15),media=stage(root,'Stack hub',0,2,'media');media.position.y=Y;rig.rotating.push(media);
 ring(media,'steel',0,0,z-delta*.5,bore-.12,3,delta+th+.5);
 const finish=gloss(.5,'metal','');
 for(let i=0;i<n;i++){
 let pz=z-i*delta,plate=stage(root,'Platter '+i,pz,14-16*i,'media');plate.position.y=Y;rig.rotating.push(plate);
 ring(plate,'mirror',0,0,0,R,bore,th,208);torus(plate,'nickel',0,0,.39*th,R-.12,.13,144);
 for(let s of [-1,1])radial(plate,null,0,0,s*(th*.5+.013),R-.39,bore+.5,finish);
 for(let r of [R-.65,R-1.12,bore+4,bore+4.5,bore+5.1])ring(plate,'alloy',0,0,th/2+.033,r,r-.16,.02);
 if(i===1){const spacer=stage(root,'Separator ring',pz+delta*.5,6,'media');spacer.position.y=Y;ring(spacer,'steel',0,0,0,bore+3.3,bore,delta-th);torus(spacer,'alloy',0,0,1.2,bore+3.3,.17,64)}
 label(plate,R*.47,-R*.69,th,'Platter '+(i+1),'Polished recording surface with a chamfered rim');
 }
 let cap=stage(root,'Spindle clamp',z+th/2+.89,25,'media');cap.position.y=Y;rig.rotating.push(cap);
 ring(cap,'steel',0,0,0,bore+3,4,1.7);ring(cap,'alloy',0,0,.91,bore+1.8,bore+.88,.36);
 disk(cap,'iron',0,0,1,4.52,1.36);disk(cap,'alloy',0,0,1.68,3.75,.41);disk(cap,'dark',0,0,1.94,1.15,.29);
 for(let i=0;i<6;i++){let a=i*TAU/6;screw(cap,(bore-3)*cos(a),(bore-3)*sin(a),.91,1.64)}
 label(cap,0,0,2,'Clamp ring','Six fasteners retain the stack');
 let base=stage(root,'Head actuator',0,34,'head'),px=old?0:28,py=old?Y+R*.66:32;
 let arm=group(base,'Suspension stack',px,py,0);rig.arm=arm;
 if(!old){
 const L=50.4;rig.L=L;
 // Head stack pivot and bearing
 disk(arm,'steel',0,0,11,6.7,16.3);disk(arm,'nickel',0,0,19.5,5.9,1.1);disk(arm,'iron',0,0,20.1,4.7,.45);screw(arm,0,0,20.34,2.32);
 for(let i=0;i<2;i++){
 let sh=poly([[1,-6.2],[11,-6.1],[34,-2.8],[36,-2],[36,2],[34,2.8],[11,6.1],[1,6.2]]);
 sh.holes.push(hole(11,0,3.1));sh.holes.push(hole(20,0,2.32));sh.holes.push(hole(28,0,1.44));
 extrude(arm,'alloy',0,0,z+2.25-i*delta*.92,1.2,sh,.16,8);
 }
 for(let j=0;j<2;j++)for(let side of [-1,1]){
 if(j===1&&side===-1)continue;
 let zz=z-j*delta+side*(th/2+.78);
 disk(arm,'alloy',33,0,zz+side*.48,1.56,1.03,20);
 let tab=poly([[32,-2.45],[39,-2.15],[48,-1.28],[51,-.82],[51,.82],[48,1.28],[39,2.15],[32,2.45]]);tab.holes.push(hole(36.8,0,.97));
 extrude(arm,'nickel',0,0,zz,.24,tab,.06,7);
 for(let s of [-1,1])rod(arm,'steel',[37,1.95*s,zz+.15],[48,s*1.09],.21,.27);
 box(arm,'nylon',L,0,zz-side*.441,2.1,1.45,.614,.1);box(arm,'gold',L+.87,0,zz-side*.46,.2,1.28,.54);
 curve(arm,'amber',[[47,-.5,zz+.19],[36,-1.6,zz+.23],[20,-4.76,zz+.28],[3,-6.3,zz+.5]],.23,18)
 }
 // Moving coil and stationary magnet pack
 let coil=poly([[-1,-5],[-13,-11],[-19,-7],[-21,0],[-19,7],[-13,11],[-1,5]]);coil.holes.push(poly([[-6,-3],[-13,-7],[-16,0],[-13,7],[-6,3]]));
 extrude(arm,'case',0,0,12,3.8,coil,.31,5);
 for(let i=0;i<8;i++){
 let a=PI-.48+i*.003,b=PI+.48-i*.003,r=18.9-i*.39;
 ring(arm,'coil',0,0,14.2,r,r-.31,.46,24,a,b-a);
 for(let t of [a,b])rod(arm,'coil',[r*cos(t),r*sin(t),14.2],[-5,(t>PI?-1:1)*(5-i*.36)],.28,.4)
 }
 let steel=stage(root,'Magnet yoke',0,46,'yoke');
 for(let j of [0,1]){
 let side=j?steel:base;let pz=j?18.4:6.25,mag=rect(0,0,34,18,4);
 mag.holes.push(hole(-13.2,4.9,1.48));mag.holes.push(hole(13.2,4.9,1.48));
 extrude(side,'steel',26.5,47,pz,2.25,mag,.4,9);
 box(side,'iron',26.5,46,pz+(j?-2.02:2.02),24,13,1.8,.65);
 for(let x of [13.3,39.7]){if(j)screw(side,x,51.9,pz+1.5,1.7);else disk(side,'steel',x,51.9,11.9,2.76,10.7)}
 }
 label(arm,46,0,z+2,'Head suspension','Spring beam, signal traces and ceramic slider');
 label(arm,-16,0,14.6,'Voice coil','Copper windings pivot inside the fixed yoke');
 label(steel,26,46,20,'Magnet yoke','Fixed pole pieces and permanent magnets');
 label(arm,0,0,21,'Actuator pivot','Three suspensions share one rotary pivot');
 }else{
 for(let i of [-1,1])pipe(base,'steel',[i*12,38,14],[i*12,79,14],1.6);
 box(arm,'iron',0,36,19,29,16,17,.6);
 for(let i of [-1,1]){
 for(let y of [39,78]){box(base,'steel',i*12,y,9.3,6,6,10,.41);screw(base,i*12,y,14.57,1.58)}
 pipe(arm,'alloy',[12*i,27,14],[12*i,45,14],2.55,24);
 pipe(arm,'nickel',[12*i,28,21],[12*i,43,21],1.61,18);
 for(let q of [31,41])screw(arm,9*i,q,27.56,1.64,'cross')
 }
 box(arm,'steel',0,36,27.7,12.7,11,1.44,.35);
 for(let i=0;i<4;i++)box(arm,'lube',0,32+i*2.7,28.5,9,.78,.28,.13);
 box(arm,'pcb',14.84,36,20,1.23,11,11,.17);box(arm,'black',15.74,36,20,.98,8,7.63,.19);
 for(let j=0;j<2;j++)for(let s of [-1,1]){
 let zz=z-j*delta+s*2;
 let sh=poly([[-1.88,-1.7],[1.88,-1.7],[4.92,28],[4.8,31],[-4.8,31],[-4.92,28]]);
 sh.holes.push(hole(0,21,2.51));sh.holes.push(hole(0,13,1.75));sh.holes.push(hole(0,7,1.05));
 extrude(arm,'alloy',0,0,zz,1.04,sh,.11,10);
 box(arm,'nylon',0,0,zz-s*.54,3.33,3.01,.81,.19);
 curve(arm,'amber',[[1.5,0,zz],[2.5,11,zz],[4.77,27,zz],[15,34,zz]],.25,15);
 for(let i of [-1,1])box(arm,'gold',i*1.69,7,zz+.69,.44,13,.19)
 }
 disk(base,'iron',-33,61,17,15,19);disk(base,'steel',-33,61,27,13.4,2.4);let capstan=group(base,'Band capstan',-33,61,30);rig.beltShaft=capstan;disk(capstan,'nickel',0,0,0,5.83,6);ring(capstan,'steel',0,0,0,6.11,5.83,4.52);screw(capstan,0,0,3.1,2.1,'cross');
 followBand(base,'Band to forward link',-27,61,29,25,2);
 followBand(base,'Band to return link',-27,61,31,52,1.6);
 for(let [y,zz] of [[25,29],[52,31]]){
 box(arm,'steel',-19,y,zz,16,2,2,.19);
 screw(arm,-25,y,zz+1.12,1.23,'cross')
 }
 box(arm,'alloy',-12,38.52,28.55,3.65,29,3.2,.19);
 label(base,-33,61,32,'Stepper motor','Capstan with a simplified tension band');label(arm,0,0,z+2,'Head stack','Shared carriage on two guide rods')
 }
 let feed=old?W*.27:-W*.27;
 box(base,'pcb',feed,D/2-29,5.9,24,13,2,.4);box(base,'case',feed,D/2-30,7.9,13,8,2.3,.4);
 for(let i=-6;i<=6;i++)box(base,'gold',feed+i,D/2-30,6.99,.48,10,.5);
 box(base,'iron',feed+8,D/2-30,10.36,3.47,11,7.2,.32);
 if(old)flexLead(base,'Read signal cable',6.7,s=>[[feed+9,D/2-30,10.4],[feed+15,D/2-35,12.2],[feed+9,D/2-48,16.3],[24,Y+s.radius+33,19.1],[16,Y+s.radius+36,20]]);
 else flexLead(base,'Actuator signal cable',5.88,s=>{
 let a=arm.rotation.z,endX=px+6.38*sin(a),endY=py-6.38*cos(a);
 return [[feed+9,D/2-30,10.4],[feed+14,D/2-39,10.65],[1,31,10.8],[13,33,11.02],[endX,endY,11.3]]
 });
 label(base,feed,D/2-30,8,'Head feedthrough','Flexible tail and sealed contact block')
 if(old){
   label(arm,16.3,36,20,'Carriage electronics','Head connections on the moving carriage. The two NE592 read amplifiers are on the main board.')
 }else{
   const pre=group(arm,'Head flex',4.4,-7.12,12.41);
   box(pre,'amber',0,0,0,11.38,.29,5.9,.12);
   box(pre,'black',.2,-.55,0,4.35,.76,4.1,.14);
   for(let side of [-1,1])for(let i=0;i<8;i++){
     let z=(i-3.5)*.49;
     box(pre,'gold',.2+side*2.51,-.22,z,.83,.16,.22);
     box(pre,'nickel',.2+side*2.21,-.37,z,.71,.22,.21);
     box(pre,'coil',.2+side*4.02,-.16,z,2.4,.046,.16)
   }
   for(let i=0;i<3;i++){
     box(pre,'cream',-4.17+i*1.35,-.4,2.3,.96,.46,.53);
     for(let q of [-1,1])box(pre,'nickel',-4.17+i*1.35+q*.46,-.4,2.3,.21,.47,.54)
   }
   label(pre,.21,-.8,0,'Head preamplifier','Amplifies the selected slider’s weak read signal and switches write current. Flex placement and package are illustrative. The part number is unknown.')
 }
}
