// Optical label editor. UI-owned art, local to the selected medium.
const artwork=new Map();
function labelOptions(){
 if(!artwork.has(k))artwork.set(k,{style:k===6||k===9?'ink':k===7||k===10?'wave':'grid',image:null,scale:100,opacity:100,dx:0,dy:0,angle:0});
 return artwork.get(k)
}
function paintLabel(){
 if(!rig.labelMat)return;
 const m=rig.labelMat,cv=m.map.image,c=cv.getContext('2d'),o=labelOptions();
 c.save();c.setTransform(cv.width/1200,0,0,cv.height/1200,0,0);
 c.drawImage(rig.foil,0,0,1200,1200);
 const dvd=k>=9,rw=k===8||k===11,rom=k===6||k===9,ram=k===12;
 const capacity=dvd?'4.7 GB':'700 MB',rate=rom?'DATA':ram?'3×':rw?(dvd?'4×':'12×'):(dvd?'16×':'52×');
 const spec=rom?'READ ONLY':ram?'RANDOM ACCESS':rw?'REWRITABLE':'RECORDABLE';
 function print(msg,x,y,size,color,weight=600,align='center',face='Arial'){
   c.font=weight+' '+size+'px '+face+', sans-serif';c.textAlign=align;c.fillStyle=color;c.fillText(msg,x,y)
 }
 function line(x,y,w,h,ink){c.fillStyle=ink;c.fillRect(x,y,w,h)}
 const navy='#102549',pearl='#f0f3f1',orange='#ea511f';
 if(o.style!=='foil'){
   c.fillStyle=o.style==='grid'?'rgba(234,237,233,.92)':'rgba(242,243,235,.96)';c.fillRect(0,0,1200,1200);
   if(o.style==='wave'){
     // Offset colour bands, screen-printed logo and ruled write-in panel.
     c.save();c.beginPath();c.moveTo(0,0);c.lineTo(1200,0);c.lineTo(1200,417);
     c.bezierCurveTo(670,96,454,575,0,420);c.closePath();c.fillStyle=navy;c.fill();
     c.strokeStyle=orange;c.lineWidth=28;c.stroke();c.restore();
     c.beginPath();c.moveTo(30,320);c.bezierCurveTo(441,443,817,81,1180,246);c.lineWidth=12;c.strokeStyle='#4b80ab';c.stroke();
     print('Meridian',600,201,87,pearl,'italic 900');print('O P T I C A L    M E D I A',600,237,20,pearl,500);
     print(d[0],185,579,d[0].length>5?55:76,navy,900);print(spec,185,621,23,orange,700);
     print(rate,1010,570,rate.length>=4?55:84,orange,900);print(capacity,1010,617,35,navy,700);
     for(let i=0;i<3;i++)line(214,878+i*66,772,2,'#839298');
     print((dvd?'120 mm':'80 MIN')+'     /     '+spec,600,1082,25,navy,600);
   }else if(o.style==='grid'){
     const green=rw?'#05685f':'#70344f',mint=rw?'#8be2c0':'#fac490';
     for(let i=0;i<60;i++)line(0,i*20,1200,.9,'#a1aca977');
     line(0,0,1200,335,green);line(0,344,1200,10,green);line(0,955,1200,245,green);
     for(let i=0;i<8;i++){c.beginPath();c.arc(600,600,548-i*6,3.8,5.63);c.strokeStyle=mint;c.lineWidth=1.6;c.stroke()}
     print('FORMA',600,235,96,'#fff',900);print('M U L T I    S E R I E S',600,290,24,mint,700);
     print(d[0],184,559,d[0].length>5?54:69,green,900);print(spec,184,610,23,navy);
     print(capacity,1016,544,42,green,800);print(rate,1016,610,52,navy,700);
     line(120,676,200,2,green);line(880,676,200,2,green);
     print('01',184,710,22,green,600);print('02',1016,710,22,green,600);
     line(260,895,680,3,green);
     print(dvd?'DVD    /    120 mm':'80 MIN    /    120 mm',600,1045,36,'#fff',700);
     print('PRECISION   OPTICAL   MEDIA',600,1093,20,mint);
   }else{
     for(let i=0;i<38;i++){c.beginPath();c.arc(600,600,577-i*4,PI*.95,PI*2.35);c.strokeStyle=i%6?'#19487c':'#88aece';c.lineWidth=4;c.stroke()}
     print('ARCHIVE',600,266,82,navy,800);
     print(d[0],183,588,d[0].length>5?49:66,navy,900);print(spec,183,640,22,navy);
     print(capacity,1016,588,42,navy,700);print('VOL. 01',1016,638,26,navy);
     for(let i=0;i<3;i++)line(300,870+i*55,600,2,navy);
     print('DIGITAL   •   OPTICAL',600,1053,24,navy,700)
   }
 }
 if(o.image){
    let u=o.image,scale=(o.scale/100)*Math.max(1200/u.width,1200/u.height);
    c.globalAlpha=o.opacity/100;c.translate(600+o.dx*6,600+o.dy*6);c.rotate(o.angle*PI/180);
    c.scale(scale,scale);c.drawImage(u,-u.width/2,-u.height/2)
 }
 c.restore();delete cv.cpu;m.map.needsUpdate=true;dirty=true
}
function editFace(){
 if(!opt)return;
 pause(true);chooseMode(3);tilt=1.569;yaw=0;
 target.set(0,rig.Y,24.2);dist=Math.max(269,269/camera.aspect);
 dirty=true
}
function updateLabelTools(){
 $('printing').hidden=!opt;if(!opt)return;
 const o=labelOptions();$('design').value=o.style;$('adjust').hidden=!o.image;
 for(let name of ['scale','opacity','dx','dy','angle'])$(name).value=o[name];
 $('status').textContent=o.image?'Local image • '+o.image.width+' × '+o.image.height:'';
 paintLabel()
}
$('design').onchange=e=>{labelOptions().style=e.target.value;paintLabel();editFace()};
$('face').onclick=editFace;
$('upload').onclick=()=>$('artFile').click();
$('artFile').onchange=async e=>{
 const file=e.target.files[0];e.target.value='';if(!file)return;
 const slot=k,o=labelOptions(),serial=o.request=(o.request||0)+1;
 try {
   if(!/^image\/(png|jpeg|webp)$/.test(file.type))throw Error();
   const picture=await createImageBitmap(file);
   if(!picture.width||!picture.height||serial!==o.request){picture.close();return}
   const fit=Math.min(1,3072/Math.max(picture.width,picture.height)),u=document.createElement('canvas');
   u.width=Math.max(1,Math.round(picture.width*fit));u.height=Math.max(1,Math.round(picture.height*fit));
   u.getContext('2d').drawImage(picture,0,0,u.width,u.height);picture.close();
   Object.assign(o,{image:u,scale:100,opacity:100,dx:0,dy:0,angle:0});
   if(k===slot){updateLabelTools();editFace()}
 }catch{if(k===slot)$('status').textContent='Choose a readable PNG, JPEG or WebP.'}
};
$('clearArt').onclick=()=>{let o=labelOptions();o.image=null;o.request=(o.request||0)+1;updateLabelTools()};
for(let name of ['scale','opacity','dx','dy','angle'])$(name).oninput=e=>{labelOptions()[name]=+e.target.value;paintLabel()};
// The fixed cutaway mesh receives UVs in the rotating disc's local frame.
// This also works for the software renderer and for an exported static GLB.
function turnFace(angle){
 for(const mesh of rig.sectors){
  const pos=mesh.geometry.attributes.position,uv=mesh.geometry.attributes.uv;
  const c=Math.cos(angle)/118.3,s=Math.sin(angle)/118.3;
  for(let i=0;i<pos.count;i++){
    let x=pos.getX(i),y=pos.getY(i);uv.setXY(i,.5+c*x+s*y,.5-s*x+c*y)
  }
  uv.needsUpdate=true
 }
}
