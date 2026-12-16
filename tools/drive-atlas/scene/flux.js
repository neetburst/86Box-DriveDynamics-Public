// Separate rated-speed test fixture. One recorded stimulus per native drive.
let scopeSeq=0, scopeWritten=false, scopePending=false;
const scopeUnits={ma:' mA',travel:'%',offset:' tracks',gap:' nm',age:' yr'};
function scopeLabels(){
 for(const [id,u] of Object.entries(scopeUnits))
  $(id+'Val').value=(id==='offset'?(+$(id).value/100).toFixed(2):$(id).value)+u;
}
function initScope(){
 scopeSeq++;scopeWritten=false;scopePending=false;
 const fmt=+inventory.find(row=>row[0]===$('profile').value)?.[7]||((k===3&&$('profile').value==='0')?1:0);
 $('flux').hidden=!fmt;
 $('fluxTitle').textContent=fmt===2?'RLL (2,7) · estimated zones':'MFM / RLL (2,7)';
 $('format').value=String(fmt);$('format').disabled=fmt===2;
 $('record').textContent='Record test sector';
 scopeLabels();if(fmt&&$('flux').open)scanScope(true);
}
function plotScope(a){
 const c=$('wave'),w=c.width,h=c.height,g=c.getContext('2d'),left=118,width=w-left-18;
 g.fillStyle='#0c161e';g.fillRect(0,0,w,h);
 g.font='22px Consolas, monospace';g.lineWidth=1.5;
 for(let j=0;j<=48;j++){
  const x=left+j*width/48;
  g.fillStyle=j%4?'#172734':'#2a414f';g.fillRect(x,10,1.5,h-52);
  if(j%8===0){g.fillStyle='#92adbf';g.fillText((j*1e6/a[6]).toFixed(2)+(j===0?' µs':''),x-((j===48)?58:15),h-10)}
 }
 for(let n=0;n<2;n++){
  const y=98+181*n,full=n?Math.max(1,Math.ceil(a[4])):60;
  g.fillStyle='#405663';g.fillRect(left,y,width,2);
  g.strokeStyle=g.fillStyle=n?'#ffbf6a':'#83ead0';
  g.fillText('+'+full,20,y-52);g.fillText(n?'mV':'mA',20,y+6);g.fillText('−'+full,20,y+65);
  g.beginPath();
  for(let i=0;i<768;i++)g.lineTo(left+i*width/768,y-79*a[12+i+n*768]/full);
  g.stroke();
 }
}
async function scanScope(record){
 if($('flux').hidden||!$('flux').open)return;
 const seq=++scopeSeq;
 const args=[$('format').value,+record,$('ma').value,10*$('travel').value,$('offset').value,$('gap').value,$('age').value];
 try{
  const res=await fetch('scope?'+args.join(','),{method:'POST'});
  if(!res.ok)throw Error('Channel unavailable');
  const a=new Float32Array(await res.arrayBuffer());
  if(seq!==scopeSeq)return;
  scopeWritten=true;
  if(record){scopePending=false;$('record').textContent='Record test sector'}
  $('verdict').textContent=a[0]?'CRC verified':'Unreadable';
  $('verdict').style.color=a[0]?'#83ead0':'#ffb48e';
  $('measures').replaceChildren(...[
   a[3].toFixed(2)+' mA RMS',a[4].toFixed(3)+' mV peak',a[2]+' detected / '+a[1]+' written',
   (a[6]/1e6).toFixed(1)+' MHz',a[7].toFixed(1)+' mm radius',a[5]+' ns precomp',a[8].toFixed(1)+' ns max shift'
  ].map(v=>{const el=document.createElement('output');el.textContent=v;return el}));
  plotScope(a);
 }catch(e){if(seq===scopeSeq)$('verdict').textContent=e.message}
}
$('flux').ontoggle=()=>{if(!scopeWritten)scanScope(true)};
$('record').onclick=()=>scanScope(true);
$('format').onchange=()=>scanScope(true);
for(const id of Object.keys(scopeUnits))$(id).oninput=()=>{
 scopeLabels();
 if(id==='ma'||id==='travel'){
  scopePending=true;$('record').textContent='Record with new settings';
 }else scanScope(!scopeWritten);
};
