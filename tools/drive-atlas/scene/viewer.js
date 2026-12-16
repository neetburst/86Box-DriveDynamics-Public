const canvas=$('view'),scene=new T.Scene(),camera=new T.PerspectiveCamera(29,1,.15,2000);camera.up.set(0,0,1);
let renderer,software=false,env,shadow;
try{
 let gl=canvas.getContext('webgl2',{alpha:true,antialias:true,preserveDrawingBuffer:true});if(!gl)throw Error('WebGL2 unavailable');
 renderer=new T.WebGLRenderer({canvas,context:gl,alpha:true,antialias:true,preserveDrawingBuffer:true});
 renderer.toneMapping=T.ACESFilmicToneMapping;renderer.toneMappingExposure=.68;renderer.shadowMap.enabled=true;renderer.shadowMap.type=T.PCFSoftShadowMap;
 let pm=new T.PMREMGenerator(renderer),room=new RoomEnvironment();env=pm.fromScene(room,.05);scene.environment=env.texture;scene.environmentIntensity=.73;pm.dispose();room.dispose();
 scene.add(new T.HemisphereLight(0xfffaf1,0xd7e9ff,.48));
 for(let [i,pos] of [[-92,-76,172],[70,90,90],[0,20,-90]].entries()){
 let l=new T.DirectionalLight([0xfff0de,0xd2eeff,0xd9e8ff][i],[2.37,1.03,1.33][i]);l.position.set(...pos);scene.add(l);
 if(i===0){shadow=l;l.castShadow=true;l.shadow.mapSize.set(2048,2048);l.shadow.bias=-.00016;l.shadow.normalBias=.09;Object.assign(l.shadow.camera,{left:-144,right:144,top:144,bottom:-144,near:1,far:425});l.shadow.camera.updateProjectionMatrix()}
 }
}catch(e){console.warn(e);software=true}
const modes=['Cutaway','Assembled','Exploded','Medium','Spindle','Heads','Rear ports','Underside'];
const descriptions=['Top cover removed. Select a component to frame it, or use the controls to isolate an assembly.','Outer cover, stamped panels, fasteners and enclosure. Orbit to check the front and mounting points.','Separated layers show how the assembly fits together. The offsets are for display only.','The recording medium and its hub, isolated from the drive.','The rotor is lifted off the stator to reveal its bearings and windings.','Head assembly, actuator and suspension, isolated from the recording surface.','','Component side of the control board, including packages, contacts and solder joints.'];
let params=new URLSearchParams(location.search),mode=clamp(parseInt(params.get('view'))||0,0,7),k=clamp(parseInt(params.get('k')??'3')||0,0,12),d,mo,opt,mag,h,ro,phaseChange,playing=false,t=0,previous=0;
let yaw=-.52,tilt=.86,dist=340,target=v(0,0,7),pins=false,focus=-1,drag=null,win=0,hei=0,dirty=true;
devices[4][0]='Zip 250 • ATAPI';devices[4][4]=2941;
 devices[4][5]='https://goughlui.com/2013/05/08/tech-flashback-iomega-zip-250-ideatapi-drive-teardown/';
 devices[2][2]='The spindle carries two platters. Three sliders move together on the rotary actuator.';
 devices[2][5]='https://www.seagate.com/content/dam/seagate/migrated-assets/staticfiles/support/disc/manuals/ata/100286645e.pdf#page=15';
 $('device').options[4].textContent=devices[4][0];$('device').value=k;
function release(){
 if(!rig)return;scene.remove(rig.root);rig.root.traverse(o=>{if(o.isMesh){o.geometry.dispose();o.material.map?.dispose();o.material.dispose()}});
}
function build(){
 release();cache={};geos={};labels=[];stats={parts:0};
 d=devices[k];opt=k>=6;mo=k===5;h=k===2||k===3;mag=!opt;ro=d[0].endsWith('ROM');phaseChange=/RW|RAM/.test(d[0]);
 const large=k===1||k===3||opt;
 rig={k,root:group(scene,'Drive'),W:large?146:101.6,D:opt?184:large?203:146,H:large?41.4:25.4,R:[42.9,65.1,47.5,65,43.2,43][k]??60,Y:[-14,-14,-21,-28,-19,-14][k]??-9,hdd:h,opt,name:d[0],layers:[],rotating:[]};
 chassis();if(h)hardDisk();else if(opt)optical();else removable();detailHardware();merge(rig.root);
 let elec=stage(rig.root,'Logic board',0,-55,'electronics');electronics(T,elec,rig);rig.elec=elec;
 label(elec,0,8,-3,'Logic board','Select Underside to inspect drive electronics and individual chips.');
 label(elec,0,rig.D/2,4,'Rear interfaces',elec.userData.rearLabel);
 for (const p of elec.userData.chips||[])label(elec,p.x,p.y,p.z,p.name,p.desc);
 let triangles=0;rig.root.traverse(o=>{if(o.isMesh)triangles+=(o.geometry.index?.count||o.geometry.attributes.position.count)/3});
 $('note').textContent=(software?'CPU rasterizer':'WebGL 2')+'  •  '+Math.round(triangles).toLocaleString('en-US')+' triangles';
 $('type').textContent=d[0];$('reference').href=d[5];$('micro').href='microscope.html?k='+k;

 $('bearingView').hidden=!rig.cage;$('channel').value='1';
 chooseMode(mode);updateLabelTools()
}
function arrange(){
 if(rig.bearingRoot)for(const child of rig.bearingRoot.parent.children)child.visible=true;
 const signalRibbon=rig.root.getObjectByName('Signal ribbon');if(signalRibbon)signalRibbon.visible=true;
 const {layers,section,whole,shutter}=rig;
 for(let o of layers){
 const {rest,role,explode}=o.userData;
 o.visible=[!['lid','shelltop','shutter','liner','clamp','yoke'].includes(role),true,true,['media','shelltop','shellbottom','liner','shutter'].includes(role),role==='motor',role==='head'||role==='yoke',true,true][mode];
 o.position.z=rest+(mode===2?explode:mode===4?role==="motor"?(k===1?explode:explode*2.5):0:mode===5&&role==='yoke'?15:0);
 }
 if(section){section.visible=mode===0;whole.visible=!section.visible}
 if(shutter)shutter.position.x=k===4?(mode===3?0:30):(mode===3?14:0);
}
function pose(s){
 const {rotating,slide,bias,arm,Y,L,lens}=rig;
 const spin=TAU*(s.turns * rotorScale() % 1);
 for(let o of rotating)o.rotation.z=spin;
 if(rig.cage){
  rig.race.rotation.z=spin;
  rig.cage.rotation.z=TAU*s.cage*rotorScale();
  for(const ball of rig.balls)ball.rotation.z=-TAU*s.ball*rotorScale();
 }
 if(rig.indicator)rig.indicator.emissiveIntensity=s.flags&(4|8|16)?1.7:.02;
 if(rig.section){rig.section.rotation.z=-spin;if(rig.section.visible)turnFace(spin)}
 if(slide)slide.position.y=Y+s.radius;
 if(rig.thread)rig.thread.rotation.y=TAU*(s.radius-rig.R)/rig.pitch;
 if(rig.pin)rig.pin.rotation.z=TAU*((s.turns*rotorScale()*26/7)%1);
 if(rig.beltShaft)rig.beltShaft.rotation.z=s.radius/5.8;

 if(bias)bias.position.y=Y+s.radius;
 if(lens){lens.position.z=4.73+s.axial*.001;lens.position.y=s.tracking*.001}
 if(arm){
 if(k===2){
 let px=arm.position.x,dy=arm.position.y-Y,D=hypot(px,dy);
 arm.rotation.z=atan2(-dy,-px)+Math.acos(clamp((D*D+L*L-s.radius*s.radius)/(2*D*L),-1,1))
 }else arm.position.y=Y+s.radius;
 }
 if(rig.tail)rig.tail(s);
}
function resize(){
 let rect=canvas.getBoundingClientRect();win=rect.width;hei=rect.height;if(!win||!hei)return;
 if(!software){renderer.setPixelRatio(Math.min(1.7,devicePixelRatio));renderer.setSize(win,hei,false)}
 else{canvas.width=Math.round(win);canvas.height=Math.round(hei)}
 camera.aspect=win/hei;camera.updateProjectionMatrix();dirty=true
}
function reset(){arrange();
 const {W,D,H,Y,R}=rig,a=win/hei;
 yaw=[-.48,-.62,-.54,-.22,.55,k===2?-.23:.4,PI+.115,PI][mode];
 tilt=[.98,.6,.43,1.22,.65,.77,.135,-1.47][mode];
 let span=[D*1.34,D*1.34,D*1.71,R*(k===0||k===4||k===5?3.13:2.96),k===1?116:63,Math.max(R*1.6,88),W*.78,D*1.18][mode];
 let width=[D*1.40,D*1.40,D*1.45,R*3.21,k===1?125:56,Math.max(R*1.88,94),W*1.16,W*1.25][mode];
 if(mode===6)span=H*1.77;
 if(mode===7)span=D*1.25;
 dist=Math.max(span,width/a)*1.98;
 target.set(0,0,H*.39);
 if((mode===0||mode===1)&&k>=6){dist*=1.108;target.y=-4.5}
 if(mode===2)target.z=H*.55+6;
 if(mode===3){target.set(0,Y,opt?24.2:H*.51);if(opt){yaw=0;tilt=1.38;dist=Math.max(283,283/a)}}
 if(mode===4){target.set(k===1?-15:0,Y+(k===1?12:0),k===1?4:(k>=6?-16:k===2?-27:-22));if(k===1)yaw=-.51}
 if(mode===5){target.set(k===2?9:k===1?-9:k===3?-17:0,k===2?19:k===3?46:Y+R*.87,H*.52);if(k===2)dist=Math.max(242,282/a);if(k===4){target.set(0,34,13);dist=Math.max(147,131/a)}if(k===3){target.set(4,45,19);dist=Math.max(292,308/a)}}
 if(mode===5&&k===1){target.set(-9,43,26);dist=Math.max(227,294/a)}
 if(mode===5&&k>=6){target.set(0,37,14.2);dist=Math.max(227,263/a)}
 if(mode===5&&k===5){target.set(0,21,13);dist=Math.max(159,182/a)}
 if(mode===5&&k===0){target.set(-3.5,29,15);dist=Math.max(169,177/a)}
 if(mode===6)target.set(0,D/2-2,7);
 if(mode===7)target.set(0,0,-.8);
 focus=-1;$('part').value=-1;
 $('info').textContent=mode===6?'Orbit toward the underside to follow the pins through to the board.':'Use the part list to zoom in. Double-click a surface to center the camera.';
 dirty=true
}
function active(o){while(o){if(!o.visible)return false;o=o.parent}return true}
const boardNames=['Mitsumi D359M3','Tandon TM100','Seagate 7200.7','Seagate ST-506','Iomega Zip 250','DEC RWZ21','LG CRD-8402B','LG GCE-8480B','LG GCE-8480B','LG GDR-8162B','LG GSA-4166B','LG GSA-4166B','LG GSA-4166B'];
const boardText=['Two separate boards carry the drive logic and spindle driver.','Through-hole drive logic and a separate belt motor servo.','PATA controller, 2 MiB SDRAM and spindle / voice-coil driver.','Differential I/O, read amplifiers and a separate spindle driver.','BRUNO logic, probable OTP firmware and discrete logic.','Two illustrative boards based on DEC’s SCSI and servo diagrams.','CD processor with 1 Mbit of internal memory and a separate MCU.','Recording processor, RF front end and external 2 MiB buffer.','Recording processor, RF front end and external 2 MiB buffer.','DVD decoder, RF front end, flash and motor driver.'];
function chooseMode(n){
 if($('channel').value==='21')$('channel').value='1';
 mode=n;arrange();resize();reset();
 [...$('views').children].forEach((el,i)=>el.classList.toggle('on',i===mode));
 $('title').textContent=[d[1],d[0]+' exterior','Assembly layers',d[0],k===1?'Belt drive':'Spindle motor',opt?'Laser pickup':mo?'Optical and field heads':'Positioning stage','Rear interfaces','Control board'][mode];
 $('desc').textContent=mode===0?d[2]:mode===3?(h?'Platter stack with a separator ring and bolted clamp.':opt?'Recording annulus, hub, centre opening and lead-in. Orbit to see the data face.':k===1?'Jacket, hub ring, write notch and elongated head opening.':k===4?'A sliding edge door protects the flexible disk. Orbit below to see the hub.':'Closed cartridge. Orbit below it to inspect the hub and shutter.'):mode===6?rig.elec.userData.rearLabel:mode===4&&k===1?'Belt path between the offset motor and the driven spindle.':descriptions[mode];
 if(mode===7){
   $('title').textContent=boardNames[k];
   $('desc').textContent=(boardText[k]||'DVD recording controller, RF front end, 2 MiB SDRAM and NOR flash.')+' Layout and routing are reconstructed.';
 }
 $('part').replaceChildren(new Option('Inspect a component…',-1));$('markers').replaceChildren();
 labels.forEach((l,i)=>{l.btn=null;if(!active(l.g)||(mode===7&&l.g!==rig.elec)||(mode!==7&&l.g===rig.elec&&!['Logic board','Rear interfaces'].includes(l.name)))return;
 $('part').add(new Option(l.name,i));let b=document.createElement('button');b.textContent=$('part').length-1;b.title=l.name;b.onclick=()=>inspect(i);$('markers').appendChild(b);l.btn=b});
 dirty=true
}
function inspect(i){if(i<0){reset();return}let l=labels[i];arrange();
 let part=l.g;while(part.parent!==rig.root&&part.parent)part=part.parent;
 if(['motor','head','media','liner'].includes(part.userData.role))for(let g of rig.layers)g.visible=g===part;
 else if(part.userData.role!=='lid')for(let g of rig.layers)if(g.userData.role==='lid')g.visible=false;
 focus=i;target.copy(l.g.localToWorld(l.p.clone()));dist=66;
 if(l.name==='Bearing race'){
  if(rig.bearingRoot)for(const child of rig.bearingRoot.parent.children)child.visible=child===rig.bearingRoot;
  tilt=1.23;yaw=0;dist=Math.max(47,48/camera.aspect)
 }
 if(l.name==='Rear interfaces'){yaw=PI;tilt=.04;dist=rig.W*2.17/camera.aspect}
 if(l.name==='Logic board'||l.name==='Objective lens'&&mode===3){yaw=PI;tilt=-1.24;dist=130}
 if(l.name==='Platter 1'||l.name==='Platter 2'||l.name==='Optical medium'||l.name==='Flexible magnetic film'){target.copy(l.g.localToWorld(v()));dist=rig.R*5.45}
 if(l.g===rig.elec&&!['Rear interfaces','Logic board'].includes(l.name)){yaw=PI;tilt=-1.38;dist=Math.max(87,87/camera.aspect);for(let g of rig.layers)g.visible=g===rig.elec}
 if(l.name==='Head preamplifier'){yaw=rig.arm.rotation.z;tilt=.12;dist=Math.max(32,32/camera.aspect)}
 if(l.name==='Carriage electronics'){yaw=PI*.5;tilt=.26;dist=48}
 if(l.g.name==='Pickup electronics'){rig.root.getObjectByName('Signal ribbon').visible=false;yaw=PI;tilt=-1.24;dist=Math.max(39,44/camera.aspect)}
 if(l.name==='Chassis'){yaw=1.29;tilt=.3}
 if(l.name==='Stator'||l.name==='Voice coil')tilt=.46;
 $('part').value=i;$('info').textContent=l.desc;dirty=true
}
function updateLabels(){
 $('markers').hidden=!pins;if(!pins)return;
 for(let [i,l] of labels.entries())if(l.btn){let p=l.g.localToWorld(l.p.clone()).project(camera);
 l.btn.hidden=!active(l.g)||abs(p.x)>.96||abs(p.y)>.83||abs(p.z)>1;
 l.btn.style.display=l.btn.hidden?'none':'grid';l.btn.style.left=(p.x+1)*50+'%';l.btn.style.top=(1-p.y)*50+'%';l.btn.classList.toggle('selected',focus===i)}
}
function draw(){
 if(!win||!hei)return;
 let s=mechanicalSample(t);pose(s);
 const selected=labels[focus];
 if(selected&&['Pickup electronics','Head flex','Head carriage','Suspension stack','Two-axis lens'].includes(selected.g.name)){
   target.copy(selected.g.localToWorld(selected.p.clone()))
 }
 camera.position.copy(target).addScaledVector(v(sin(yaw)*cos(tilt),-cos(yaw)*cos(tilt),sin(tilt)),dist);
 camera.near=Math.max(.15,dist*.035);camera.updateProjectionMatrix();camera.lookAt(target);camera.updateMatrixWorld();scene.updateMatrixWorld();
 if(software)raster(canvas,camera,rig.root);else renderer.render(scene,camera);
 updateLabels();instrument(s);dirty=false
}
$('part').onchange=()=>inspect(+$('part').value);
$('pins').onclick=()=>{pins=!pins;$('pins').classList.toggle('on',pins);dirty=true};
$('reset').onclick=()=>chooseMode(mode);$('top').onclick=()=>{chooseMode(mode);tilt=(mode===7?-1:1)*1.569;yaw=mode===7?PI:0;dist=Math.max(dist,mode===6?rig.D*2.1:0);if(mode===6)target.y=0};
function zoom(z){dist=clamp(dist*z,4,1850);dirty=true}
$('minus').onclick=()=>zoom(1.28);$('plus').onclick=()=>zoom(.78);
canvas.onpointerdown=e=>{drag=e;canvas.setPointerCapture(e.pointerId)};
canvas.oncontextmenu=e=>e.preventDefault();
canvas.onpointermove=e=>{if(!drag)return;
 const x=e.clientX-drag.clientX,y=e.clientY-drag.clientY;
 if(e.shiftKey||e.buttons&6){focus=-1;
 const s=dist*Math.tan(camera.fov*PI/360)*2/hei;
 target.addScaledVector(v(1,0,0).applyQuaternion(camera.quaternion),-x*s);target.addScaledVector(v(0,1,0).applyQuaternion(camera.quaternion),y*s)
 }else{yaw-=x*.008;tilt=clamp(tilt+y*.008,-1.569,1.569)}
 drag=e;dirty=true
};
canvas.onlostpointercapture=()=>drag=null;canvas.onwheel=e=>{e.preventDefault();zoom(Math.exp(e.deltaY*.0011))};
canvas.ondblclick=e=>{let b=canvas.getBoundingClientRect(),ray=new T.Raycaster();ray.setFromCamera({x:(e.clientX-b.left)/win*2-1,y:1-(e.clientY-b.top)/hei*2},camera);let hit=ray.intersectObject(rig.root,true).find(it=>active(it.object));if(hit){focus=-1;target.copy(hit.point);zoom(.51)}};
function tick(){advanceClock();if(dirty)draw();requestAnimationFrame(tick)}
modes.forEach((m,i)=>{let b=document.createElement('button');b.textContent=m;b.onclick=()=>chooseMode(i);$('views').appendChild(b)});
const bb=document.createElement('button');bb.id='bearingView';bb.textContent='Bearing';bb.onclick=bearingView;$('views').appendChild(bb);
new ResizeObserver(resize).observe(canvas);connect().catch(fail);
