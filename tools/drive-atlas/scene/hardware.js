function detailHardware(){
 const {root,k,W,D,H,R,Y,hdd,opt}=rig,w=W/2,d=D/2,by=name=>root.getObjectByName(name),b=by('Base casting'),lid=by('Upper cover'),drive=by('Rotor'),stator=by('Fixed windings');
 // Formed sheet metal, recesses, cable strain relief and folded rear flange.
 for(let i of [-1,1]){
 const mat=hdd?'case':'steel';
 box(b,mat,i*(w-1.42),-2,H-1.95,2.78,D-5,1.34,.37);
 box(b,hdd?'lube':'alloy',i*(w-1.42),-2,H-1.22,.84,D-8,.21,.08);
 for(let y of [-d+16,-3,d-21]){
 let x=i*(w-1.75);disk(b,mat,x,y,H-1.62,1.68,.78);ring(b,'iron',x,y,H-1.18,1.31,.64,.15);disk(b,'black',x,y,H-1.16,.62,.12);
 }
 if(hdd){
 for(let q=0;q<6;q++){
 let y=-d+19+q*(D-39)/5;
 box(b,'iron',i*(w+.06),y,6.6,.64,4,10.6,.3);box(b,'case',i*(w+.34),y,6.7,.26,2,8,.12)
 }
 }
 }
 const tab=rect(0,0,W-6.2,12.9,1.2);
 for(let i=0;i<4;i++)tab.holes.push(rect((i-1.5)*(W-8)/4,0,(W-8)/4-7,5.3,1.53));
 extrude(b,hdd?'iron':'steel',0,d-8,H-3,1.2,tab,.19,7);
 for(let i of [-1,1]){
 screw(b,i*(w-6),d-8,H-2.25,1.23,hdd?'torx':'cross');box(b,'iron',i*(w-4),d-8,H*.65,2.65,11.6,H*.45,.45);
 }
 if(hdd){
 let gasket=rect(0,0,W-1.85,D-1.84,3.8);gasket.holes.push(rect(0,0,W-3.57,D-3.55,3.15));extrude(b,'rubber',0,0,H-1.07,.15,gasket,0,9);
 let stiffener=rect(0,0,W-7.9,D-8,6.8);stiffener.holes.push(rect(0,0,W-10,D-10.1,6.7));extrude(lid,'nickel',0,0,H+.05,.24,stiffener,.07,12);
 let labelX=-w+14;
 disk(lid,'steel',labelX,-d+20,H+.25,4.2,.88);disk(lid,'iron',labelX,-d+20,H+.79,.81,.21);
 badge(lid,'BREATHER',labelX+4,-d+11,H+.94,14,2.3,'#c7cbd0','#3d4243','z');
 const block=by('Head actuator');
 for(let i=0;i<3;i++){
 let x=-w+8+i*6,y=d-24;
 disk(block,'lube',x,y,3.7,2.7,2.6);screw(block,x,y,5.19,1.39)
 }
 let rest=group(block,'Travel stops');
 for(let i of [-1,1]){
 let x=k===2?27+i*13:17*i,y=k===2?37:39;
 disk(rest,'steel',x,y,8.5,2.15,12);disk(rest,'rubber',x,y,13.3,2.7,4.5);screw(rest,x,y,15.65,1.25)
 }
 // Breather and recirculation filter pocket.
 for(let j=0;j<2;j++){
 let path=rect(0,0,10.7,18.3,1.55);path.holes.push(rect(0,0,8.34,15.4,1.1));let o=extrude(b,'black',-w+10,Y+R-6,H*(.31+.44*j),.65,path,.17,6);o.rotation.z=-.24
 }
 label(b,-w+10,Y+R-7,H*.78,'Air filter','Pleated recirculation element with retaining frame');
 const cap=by('Spindle clamp'),bore=k===2?12.5:17;
 for(let j=0;j<6;j++){
 let a=(j+.5)*TAU/6;
 ring(cap,'lube',0,0,.943,bore-.95,bore-4.9,.18,12,a-.18,a+.18);
 let x=(bore-3)*cos(a),y=(bore-3)*sin(a);
 disk(cap,'iron',x,y,1.07,1.26,.19);disk(cap,'alloy',x,y,1.17,.77,.16)
 }
 for(let i=0;i<3;i++)torus(cap,'lube',0,0,1.88,2.74+i*.39,.065);
 if(k===2){
 let arm=rig.arm;
 for(let j=0;j<2;j++){
 let z=16.78-j*4.97;
 for(let i of [-1,1])rod(arm,'steel',[7,i*5.58,z+.78],[32,i*2.52],.55,.18,.064);
 screw(arm,32,0,z+.76,.89);ring(arm,'steel',11,0,z+.78,3.8,3.19,.13,24);
 }
 for(let j=0;j<7;j++)box(arm,'gold',-.7-j*.79,-5.78,14.4,.51,1.35,.61);
 let hook=group(block,'Parking ramp',w-5,Y+21,0);
 for(let j=0;j<3;j++)box(hook,'nylon',0,0,10.48+j*2.71,5,7,.87,.23,-.52);
 box(hook,'cream',2,1.8,12.1,2.4,6,9,.5,-.52);screw(hook,2,1.8,16.88,1.41,'cross');
 label(hook,0,0,17,'Parking ramp','Stationary unloading support next to the rim')
 }
 }
 if(k!==1){
 const r=opt?14:hdd?(k===2?15:19):16,z=opt?15.7:hdd?(k===2?5.4:9):k===4?7.23:8.7;
 let bearing=group(stator,'Bearing and race',0,0,z-.32);
 const bearingSpec=inventory.find(row=>row[0]===$('profile').value);
 if(+bearingSpec?.[4]>0)rollingAssembly(bearing,bearingSpec);
 else{
  ring(bearing,'steel',0,0,0,6.49,4.85,1.5);ring(bearing,'lube',0,0,.64,5.99,5.41,.63);
  for(let i=0;i<13;i++){
   let a=TAU*i/13;mesh(bearing,new T.SphereGeometry(.54,10,7),'nickel',5.63*cos(a),5.63*sin(a),1.01)
  }
 }
 for(let j=0;j<3;j++){
 let c=TAU*j/3;let x=r*cos(c),y=r*sin(c);
 curve(stator,['red','blue','black'][j],[[x,y,z-4],[x*1.1,y*1.1,z-5],[r*.71,(j-1)*1.1,z-5.01],[3,(j-1)*1.1,z-5.4]],.37,16)
 }
 label(bearing,0,0,1,'Bearing race',rig.cage?'The inner race follows the shaft. The DLL supplies cage orbit and ball spin. Brass dots mark the moving parts.':'Schematic ball-bearing variant');
 let cap=group(drive,'Hub trim',0,0,z+1.23);
 for(let rr of [r*.34,r*.42,r*.84])torus(cap,'lube',0,0,0,rr,.081,56);
 for(let i=0;i<30;i++){let a=TAU*i/30;box(cap,'iron',(r-.33)*cos(a),(r-.33)*sin(a),-.19,.76,.35,.17,0,a)}
 }
 if(!hdd&&!opt){
 let large=k===1,z=large?24:k===4?15.75:13.6,deck=stage(root,'Lifting deck',0,25,'deck'),sx=large?w-4.7:w-3.48;
 for(let i of [-1,1]){
 let x=sx*i;
 box(deck,'steel',x,-8,z-1,3.6,D-34,6.5,.4);
 box(deck,'alloy',x,-10,z+2,4.08,D-41,1.77,.25);
 for(let q=0;q<3;q++){
 let y=-d+22+(D-62)*q/2;
 box(deck,'iron',x,y,z+3.01,2.45,11,.16,.08);
 disk(deck,'nickel',x,y+3,z+3.38,1.35,.57);
 screw(deck,x,y+3,z+3.62,.92,'cross')
 }
 box(deck,'steel',x-i*3.4,-d+12,z+3.05,9,13,1.29,.35);
 disk(deck,'iron',x-i*3.4,-d+12,z+3.89,3.13,.77);
 screw(deck,x-i*3.4,-d+12,z+4.37,1.75,'cross');
 helix(deck,'steel',[x,-d+25,z+4.55],[x,-d+49,z+4.55],1.22,.19,18);
 for(let y of [-d+24,-d+50]){disk(deck,'alloy',x,y,z+4.23,.71,2.54);torus(deck,'nickel',x,y,z+4.7,.89,.23)}
 }
 let x=-w+19,y=d-23;
 box(deck,'pcb',x,y,z-6,21,13,1.4,.46);box(deck,'black',x-4,y,z-3.57,8.6,5.6,3.8,.47);
 for(let i=0;i<5;i++)box(deck,'gold',x+2+i*1.3,y-3,z-4.98,.8,4,.8);
 for(let i=0;i<4;i++){
 let f=[0xda4537,0x423e38,0xedc344,0x3077ae][i];
 curve(deck,f,[[x+i*1.32,y,z-4],[x+5+i*1.2,y-2,z+2],[x+8+i*1.42,y-6,z+3],[-15+i*.9,y-4,z+5.6]],.49,23)
 }
 label(deck,sx,-d+34,z+4.6,'Ejection spring','Return spring and side lift rail');
 if(large){
 let cap=by('Conical clamp');
 box(cap,'iron',-62,0,4.5,7.3,19,4.34,.41);
 for(let j of [-1,1])screw(cap,-62,j*6.92,7.1,1.63,'cross');
 for(let j=0;j<9;j++)box(cap,'lube',-16-j*4.2,0,7.19,1.91,6,.22,.11);
 helix(cap,'nickel',[-58,3,7],[-46,3,7],1.53,.27,11);
 torus(cap,'steel',0,0,3.64,8,.47);
 label(cap,-36,0,7.6,'Hub clamp','Stamped arm, pivot and preload spring')
 }else if(k!==4){
 let j=by('Upper jacket'),xx=W/2-5.8,yy=k===4?48:47;
 let guide=rect(-.8,31,58.4,31.9,1.8);guide.holes.push(rect(-.8,31,57.4,31,1.54));extrude(j,'navy',0,0,.45,.12,guide,0,8);
 for(let a of [-1,1]){
 box(j,'navy',a*(xx-3),1,.47,1.4,8,.23,.09);
 for(let q=0;q<8;q++)box(j,'navy',a*(xx-5.6),-27+q*1.84,.49,4.91,.73,.28,.14);
 }
 extrude(j,'navy',-33,0,.49,.31,poly([[-8,32],[-3,38],[2,32],[-1,32],[-1,28],[-5,28],[-5,32]]),.04,5);
 badge(j,k===0?'HD':'MO',-36,23,.59,12,6,'#233d55','#afc6ce','z');
 box(j,'navy',0,-yy+1.2,.47,61,.64,.26,.12);
 let s=by('Sliding shutter');
 for(let n=0;n<11;n++)box(s,'steel',10.22,21+n*1.68,k===5?3.32:2.08,5,.24,.051);
 }
 }
 if(opt){
 let tray=by('Loading tray'),surface=22.96;
 for(let i of [-1,1]){
 for(let j of [-1,1]){
 let x=i*53,y=Y+j*56;ring(tray,'black',x,y,surface,5.15,3.4,.6);
 disk(tray,'iron',x,y,surface-.31,3.22,.74);screw(tray,x,y,surface+.01,1.59,'cross');
 for(let q=0;q<4;q++)box(tray,'iron',i*(40+q*4.25),Y+j*(63-q*1.25),surface+.04,2,6,.37,.09,i*j*.43);
 }
 box(tray,'iron',i*64,Y,23.14,1.63,81,.5,.18);
 for(let j=0;j<8;j++)box(tray,'black',i*64,Y-22+j*6,23.45,2,3.88,.21,.09)
 }
 let deck=stage(root,'Optical deck mounts',0,-15,'base');
 for(let i of [-1,1]){
 box(deck,'steel',i*29,Y+28,7.54,8.6,66,2.6,.61);
 for(let y of [Y+2,Y+52]){disk(deck,'rubber',i*29,y,9.23,4.34,1.68);screw(deck,i*29,y,10.2,2.12,'cross')}
 }
 let pickup=by('Optical sled');
 for(let j=0;j<5;j++)box(pickup,'gold',-8+j*1.1,-8.4,2.76,.63,2.4,.38);
 box(pickup,'amber',0,-8.4,3.35,6.4,1.1,1.02,.16);
 label(tray,53,Y-56,surface,'Loading tray','Moulded support and fixing boss');
 }
}
