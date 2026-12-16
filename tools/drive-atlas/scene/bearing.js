// SPDX-License-Identifier: GPL-2.0-or-later
// Effective pitch radius for the existing MFM motor envelope, in mm.
// Ball count, ball/pitch diameter ratio and contact angle come from the DLL.
function rollingAssembly(root,spec){
 const count=+spec[4],pitch=6.3,rb=pitch*spec[5],angle=+spec[6];
 const inner=pitch-rb,outer=pitch+rb,h=rb*2+.28,z=1.05,step=TAU/count;
 rig.bearingRoot=root;
 rig.race=group(root,'Inner race',0,0,z);
 rig.cage=group(root,'Brass cage',0,0,z);
 rig.balls=[];
 ring(root,'steel',0,0,z,outer+1.36,outer,h,96);
 ring(root,'alloy',0,0,z+h/2,outer+1.18,outer+.27,.09,96);
 torus(root,'nickel',0,0,z+h/2,outer+.16,.09,80);
 torus(root,'iron',0,0,z+h/2,outer+1.27,.064,80);
 ring(rig.race,'steel',0,0,0,inner,3.16,h,96);
 ring(rig.race,'alloy',0,0,h/2,inner-.14,3.27,.10,96);
 torus(rig.race,'iron',0,0,h/2,3.28,.054,80);
 disk(rig.race,'gold',.5*(inner+3.16),0,h/2+.065,.18,.035);
 disk(rig.race,'iron',0,0,-.24,3.14,h+.25,64);
 ring(rig.race,'steel',0,0,h/2-.07,3.10,1.79,.16,64);
 screw(rig.race,0,0,h/2-.02,1.5,'cross');
 const gap=Math.asin((rb+.06)/pitch);
 for(let i=0;i<count;i++){
  const a=i*step,b=a+step/2;
  const axis=group(rig.cage,'Rolling axis '+(i+1),pitch*cos(a),pitch*sin(a),0);
  axis.rotation.set(0,angle,a,'ZYX');
  const ball=group(axis,'Ball '+(i+1));rig.balls.push(ball);
  mesh(ball,new T.SphereGeometry(rb,32,20),'nickel');
  const witness=group(ball,'Spin witness');
  witness.rotation.y=.72;
  disk(witness,'gold',0,0,rb*.99,rb*.135,rb*.022,16);
  for(const sign of [-1,1]){
   const zz=sign*rb*.53;
   ring(rig.cage,'gold',0,0,zz,pitch+.72*rb,pitch-.72*rb,.14,20,a+gap,step-2*gap);
   ring(rig.cage,'coil',0,0,zz,pitch+.92*rb,pitch+.76*rb,.14,16,a-gap,2*gap);
   ring(rig.cage,'coil',0,0,zz,pitch-.76*rb,pitch-.92*rb,.14,16,a-gap,2*gap);
  }
  const x=pitch*cos(b),y=pitch*sin(b);
  disk(rig.cage,'coil',x,y,0,.26,1.22*rb);
  disk(rig.cage,'alloy',x,y,.63*rb,.20,.11);
  disk(rig.cage,'iron',x,y,.63*rb+.06,.087,.024);
 }
}
function bearingView(){
 chooseMode(4);inspect(labels.findIndex(l=>l.name==='Bearing race'));
 for(const button of $('views').children)button.classList.toggle('on',button.id==='bearingView');
 $('title').textContent='Rolling bearing';
 $('desc').textContent='The outer ring stays fixed. The inner race turns with the spindle, and each ball spins as the cage orbits.';
 $('channel').value='21';dirty=true;
}
