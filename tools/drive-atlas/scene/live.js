// SPDX-License-Identifier: GPL-2.0-or-later
// Native packet: 101 engineering samples followed by 100 ms of 48 kHz mono.
// History retains 90 seconds of both. No separate animation or sound loop.
const BLOCK=100, STRIDE=24, PCM=(BLOCK+1)*STRIDE, blocks=new Map(), voices=new Set();
let inventory=[],startState=null,front=0,epoch=0,loading=false,queue=[],initial=true,finished=false;
let context,bus,origin=0,scheduled=0,muted=false,ending=Infinity,wasPower=false;
const rate=()=>Number($('speed').value),rotorScale=()=>$('strobe').checked?1/60:1;
const clock=()=>context?context.currentTime*1000:performance.now();
const matchKind=()=>Math.min(k,6)+(k>=9?1:0);
function fail(err){
 console.error(err);pause(true);$('error').hidden=false;
 $('error').textContent=location.protocol==='file:'?'Open DriveAtlas.exe to run the native engine.':'Connection interrupted. Reopen DriveAtlas.exe to reconnect. '+err.message;
}
function fillProfiles(){
 const chosen=['epson-sd800','epson-sd700','seagate-st3120a','seagate-st225'][k];
 const sel=$('profile');sel.replaceChildren();
 for(const [id,kind,name,rpm] of inventory)if(+kind===matchKind()){
  let label=name.replace('seagate-st','Seagate ST-').replace('miniscribe-','MiniScribe ').replace('quantum-bigfoot','Quantum Bigfoot').replace('epson-','Epson ').replace('alps-','Alps ').replace('panasonic-','Panasonic ').replace('a-early','A early');
  label=label.replace(/\b(st-|df|sd|ju)?\d+[a-z]*/gi,s=>s.toUpperCase());
  sel.add(new Option(label+' · '+rpm+' rpm',id,false,name===chosen));
 }
 sel.add(new Option('Generic mechanism','0'));sel.hidden=sel.length===1;
 $('optical').hidden=k<6;$('gate').options[1].disabled=k===6||k===9;
 if($('gate').value==='2'&&$('gate').options[1].disabled)$('gate').value='1';
 $('strobe').checked=k>1;
 $('hint').textContent=k===3?'ST-506 family geometry. Run cycle follows the selected controller’s startup and coast.':'Run cycle starts the spindle, moves the heads and powers down.';
}
function point(ms,i){
 if(!front)return startState?.[i]||0;
 const x=clamp(Math.floor(ms),Math.max(0,front-90000),front);
 const base=Math.floor(Math.min(x,front-1)/BLOCK)*BLOCK;
 return blocks.get(base)?.[(x-base)*STRIDE+i]||0;
}
function mechanicalSample(ms){
 const at=i=>point(ms,i),f=at(5),frac=ms-Math.floor(ms);
 const blend=i=>at(i)+(point(ms+1,i)-at(i))*frac;
 const turns=blend(4)+blend(0),phase=turns%1;
 const rotary=i=>at(i)+((point(ms+1,i)-at(i)+60)%60)*frac;
 return {turns,phase,rpm:blend(1),radius:blend(2),current:blend(3),flags:f,velocity:blend(6),
  coil:blend(7),goal:at(8),temp:blend(9),track:at(10),steps:at(11),host:at(12),source:at(13),
  axial:blend(14),tracking:blend(15),focusA:blend(16),trackA:blend(17),stage:at(18),
  cage:rotary(19),ball:rotary(20),bearing:at(21),torque:blend(22)};
}
function status(s){
 const f=s.flags;
 if(!(f&1))return s.rpm>.01?'COASTING':'STOPPED';
 if(k===3&&s.source>=0&&!(f&64)&&s.rpm>s.goal*.985)return 'CALIBRATING';
 if(s.rpm<s.goal*.97)return 'SPIN UP';
 if(opt&&!(f&256))return 'FOCUS SEARCH';
 if(Math.abs(s.velocity)>.5)return 'SEEKING';
 if(opt&&!(f&512))return 'TRACK SEARCH';
 if(f&4)return 'SETTLING';
 if(f&16)return 'WRITING';
 if(f&8)return 'READING';
 return f&2?'READY':'ACQUIRING';
}
const channels={1:'Spindle speed',2:'Head radius',3:'Motor current',21:'Bearing load'};
function scopePlot(){
 const field=+$('channel').value||1;
 $('channel').textContent=channels[field]+' ↻';
 const el=$('strip'),c=el.getContext('2d'),n=el.width=Math.round(el.clientWidth*1.5);
 el.height=86;c.fillStyle='#0d171e';c.fillRect(0,0,n,86);
 let span=Math.min(90000,Math.max(12000,Math.ceil(t/12000)*12000));
 let left=Math.max(0,front-90000,t-span),max=1;
 for(let i=0;i<n;++i)max=Math.max(max,Math.abs(point(left+i*span/n,field)),field===1?point(left+i*span/n,8):0);
 c.lineWidth=1;c.strokeStyle='#273843';c.beginPath();
 for(let j=1;j<6;j++){c.moveTo(n*j/6,0);c.lineTo(n*j/6,86)}c.stroke();
 c.lineWidth=2.5;c.strokeStyle='#80e1cb';c.beginPath();
 for(let i=0;i<n;++i){
  const u=left+i*span/n;if(u>t)break;
  c.lineTo(i,field===3?43-37*point(u,field)/max:81-74*point(u,field)/max);
 }
 c.stroke();
 $('window').textContent=(left/1000).toFixed(0)+' – '+((left+span)/1000).toFixed(0)+' s';
}
function instrument(s){
 const f=s.flags, mfm=k===3&&s.source>=0;
 $('state').textContent=status(s);
 let values=[['Spindle',Math.round(s.rpm)+' rpm'],['Shaft angle',(s.phase*360).toFixed(1)+'°'],
  ['Head radius',s.radius.toFixed(2)+' mm'],['Motor current',s.current.toFixed(0)+' mA']];
 if(mfm)values.push(['Cylinder',s.track],['Controller',['Reduced','PROM','ROM','Fallback'][s.source]],['ROM / host steps',s.steps+' / '+s.host]);
 else if(opt)values.push(['Focus',s.axial.toFixed(2)+' µm'],['Tracking',s.tracking.toFixed(2)+' µm'],['Speed stage',s.stage+' / 4']);
 else if(k<2)values.push(['Cylinder',Math.round(s.track)],['Step pulses',s.steps],['Head current',s.coil.toFixed(0)+' mA']);
 else values.push(['Head speed',s.velocity.toFixed(1)+' mm/s'],['Actuator',s.coil.toFixed(0)+' mA'],['Torque',s.torque.toFixed(2)+' mN·m']);
 $('readout').innerHTML=values.map(([a,z])=>'<dt>'+a+'</dt><dd>'+z+'</dd>').join('');
 let signals=opt?[[256,'FOCUS'],[512,'TRACK']]:h?[[64,'READY'],[128,'SEEK COMPLETE']]:[[2,'LOCK'],[4,'SEEK']];
 if(k<2||k===3)signals.push([32,'TRK 0']);
 signals.push([8,'RD'],[16,'WR']);
 $('signal').innerHTML=signals.map(([mask,x])=>'<span class="'+(f&mask?'lit':'')+'">'+x+'</span>').join('');
 $('power').classList.toggle('on',!!(f&1));$('power').textContent=f&1?'Power off':'Power on';
 $('sweep').textContent=f&2048?'End sweep':'Butterfly';$('sweep').classList.toggle('on',!!(f&2048));
 $('cycle').textContent=f&1024?'End cycle':'Run cycle';
 $('seek').textContent=f&4096?'Queued':'Seek';
 $('time').textContent=(t/1000).toFixed(3)+' s';
 $('scrub').min=Math.max(0,front-90000);$('scrub').max=front;$('scrub').value=Math.round(t);
 $('live').classList.toggle('on',playing&&front-t<550);scopePlot();
}
function silence(){
 for(const n of voices)n.stop();voices.clear();
}
function volume(){
 if(bus)bus.gain.setTargetAtTime(muted||rate()!==1?0:1.55,context.currentTime,.008);
 $('listen').textContent=rate()!==1?'Slow · muted':muted?'Sound off':'Sound on';
 $('listen').classList.toggle('on',!muted&&rate()===1);
 $('listen').setAttribute('aria-pressed',String(!muted&&rate()===1));
}
function unlock(){
 if(!context){
  context=new AudioContext({sampleRate:48000,latencyHint:'interactive'});
  bus=context.createGain();bus.connect(context.destination);volume();
 }
 if(context.state!=='running')context.resume().catch(fail);
}
function pause(stop){
 if(stop){
  playing=false;silence();
 }else{
  unlock();playing=true;origin=clock()+45-t/rate();scheduled=t;
 }
 $('play').textContent=playing?'Pause':'Play';dirty=true;
 if(playing)pump();
}
function schedule(){
 if(!playing||!context||rate()!==1)return;
 while(scheduled<front&&scheduled<t+460){
  const base=Math.floor(scheduled/BLOCK)*BLOCK,packet=blocks.get(base);
  if(!packet)break;
  const start=(origin+scheduled)*.001,offset=(scheduled-base)*.001;
  if(start<context.currentTime+.006)origin+=(context.currentTime+.022-start)*1000;
  let buf=context.createBuffer(1,48*BLOCK,48000);
  buf.copyToChannel(packet.subarray(PCM),0);
  const node=context.createBufferSource();node.buffer=buf;node.connect(bus);voices.add(node);
  node.onended=()=>{voices.delete(node);node.disconnect()};
  node.start((origin+scheduled)*.001,offset);scheduled=base+BLOCK;
 }
}
function advanceClock(){
 if(!playing)return;
 const cursor=Math.min(front,(clock()-origin)*rate());
 if(cursor>t){t=cursor;dirty=true}
 if(t>=ending){t=ending;finished=true;pause(true)}
}
async function request(action,ms){
 const args=[action,k,+$('profile').value,+$('quality').value,+$('position').value,+$('multiple').value,+$('gate').value,ms];
 const response=await fetch('run?'+args.join(','),{method:'POST'});
 if(!response.ok)throw Error('Engine error '+response.status);
 const a=new Float32Array(await response.arrayBuffer());
 if(a.length!==(ms+1)*STRIDE+ms*48)throw Error('Incomplete state packet');
 return a;
}
let serial=Promise.resolve();
function fetchBlock(action,ms){
 const task=serial.then(()=>request(action,ms));serial=task.catch(()=>{});return task;
}
async function pump(){
 if(!playing||loading||!startState)return;
 advanceClock();
 if(!playing)return;
 schedule();
 if(front>=ending||front-t>(rate()===1?290:120))return;
 const id=epoch;
 loading=true;
 try{
  const action=queue.shift()||0,packet=await fetchBlock(action,BLOCK);
  if(id!==epoch)return;
  if(packet[23]!==front)throw Error('Drive time changed. Use one viewer per process.');
  if(action)ending=Infinity;
  blocks.set(front,packet);front+=BLOCK;blocks.delete(front-90000-BLOCK);
  if(point(front,5)&1)wasPower=true;
  if(wasPower&&!(point(front,5)&1)&&point(front,1)===0&&ending===Infinity)ending=front+800;
  schedule();
 }catch(e){if(id===epoch)fail(e)}
 finally{if(id===epoch)loading=false}
}
async function resetDrive(run=false,model=false){
 const id=++epoch;
 pause(true);initial=!run;finished=wasPower=loading=false;front=t=0;ending=Infinity;queue=[];blocks.clear();startState=null;
 if(run)unlock();
 const fresh=await fetchBlock(run?6:1,0);if(epoch!==id)return;
 startState=fresh;
   initScope();
 if(model)build();
 dirty=true;if(run)pause(false);
}
function sendDrive(action){
 unlock();
 if(!startState)return;
 if(t<front-500||rate()!==1||finished){pause(true);t=front}
 queue=[action];ending=Infinity;finished=initial=false;
 if(!playing)pause(false);else pump();
}
async function singleStep(){
 pause(true);
 if(t>=front){
  const id=epoch;
  if(loading||!startState)return;
  loading=true;
  const packet=await fetchBlock(initial?2:queue.shift()||0,BLOCK);
  if(epoch!==id)return;
  blocks.set(front,packet);front+=BLOCK;blocks.delete(front-90000-BLOCK);
  initial=false;loading=false;
 }
 t=Math.floor(t)+1;dirty=true;
}
async function connect(){
 const inv=await fetch('inventory');if(!inv.ok)throw Error('DLL inventory unavailable');
 inventory=(await inv.text()).trim().split('\n').map(line=>line.split(' '));
 fillProfiles();
 await resetDrive(false,true);
 resize();draw();requestAnimationFrame(tick);
 setInterval(pump,18);setInterval(()=>fetch('ping').catch(()=>{}),25000);
 $('device').onchange=()=>{k=+$('device').value;fillProfiles();resetDrive(false,true).catch(fail)};
 $('quality').onchange=()=>resetDrive().catch(fail);
 $('profile').onchange=()=>resetDrive(false,true).catch(fail);
 $('channel').onclick=()=>{
  const keys=rig.cage?[1,2,3,21]:[1,2,3];
  $('channel').value=keys[(keys.indexOf(+$('channel').value||1)+1)%keys.length];dirty=true;
 };
 $('position').oninput=()=>$('goal').textContent=(+$('position').value/10).toFixed(1)+'%';
 $('play').onclick=()=>{if(initial||finished)resetDrive(true).catch(fail);else pause(playing)};
 $('step').onclick=()=>singleStep().catch(fail);
 $('power').onclick=()=>sendDrive(point(t,5)&1?3:2);
 $('sweep').onclick=()=>sendDrive(point(t,5)&2048?7:5);
 $('cycle').onclick=()=>{if(point(t,5)&1024)sendDrive(7);else resetDrive(true).catch(fail)};
 $('seek').onclick=()=>sendDrive(4);
 $('multiple').onchange=()=>{if(point(t,5)&1)sendDrive(4)};
 $('listen').onclick=()=>{unlock();if(rate()!==1){$('speed').value='1';muted=false;changeRate()}else muted=!muted;volume()};
 $('strobe').onchange=()=>dirty=true;
 $('scrub').oninput=()=>{pause(true);finished=false;t=+$('scrub').value;dirty=true};
 $('live').onclick=()=>{pause(true);t=front;if(!finished&&!initial&&front<ending)pause(false)};
 function changeRate(){const resume=playing;pause(true);volume();if(resume)pause(false)}
 $('speed').onchange=changeRate;
 document.addEventListener('visibilitychange',()=>{if(document.hidden&&playing)pause(true)});
}
