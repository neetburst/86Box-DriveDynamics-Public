const PI=Math.PI,TAU=PI*2,{cos,sin,abs,atan2,hypot,sqrt}=Math,clamp=(n,a,b)=>Math.max(a,Math.min(n,b)),v=(x=0,y=0,z=0)=>new T.Vector3(x,y,z);
const colors={
 shell:[0xc8ced0,.45,.45],alloy:[0xc3cdd2,.78,.26],steel:[0x939fa7,.76,.31],nickel:[0xd9dfe1,.9,.20],mirror:[0xd4dfeb,.98,.14],lube:[0x5b6468,.69,.22],iron:[0x363b3e,.64,.44],case:[0x24292d,.38,.55],dark:[0x141719,.19,.52],pcb:[0x114f43,.21,.56],black:[0x101215,.06,.55],rubber:[0x171719,.01,.88],cream:[0xddd8c5,.025,.59],nylon:[0xc6b59b,.08,.51],white:[0xeee9df,.05,.59],amber:[0xac4716,.39,.33],flex:[0xe09529,.4,.36],gold:[0xffcb70,.7,.21],coil:[0xcd6731,.65,.29],red:[0xae2525,.02,.4],blue:[0x275782,.12,.43],navy:[0x233d55,.14,.53],oxide:[0x463537,.32,.4],glass:[0x346ab0,.65,.09],teal:[0x3ac9ac,.28,.36],stripe:[0x23282d,.14,.42],oxide2:[0x272324,.45,.35]
};
let cache={},geos={},stats,labels,rig;
function mat(key){
 if(key?.isMaterial)return key;
 if(cache[key])return cache[key];
 let [color,metalness,roughness]=colors[key]||[key,.08,.55];
 return cache[key]=new T.MeshStandardMaterial({color,metalness,roughness,side:T.DoubleSide});
}
function tex(w,h,paint,metalness=.04,roughness=.5){
 let c=document.createElement('canvas');c.width=w;c.height=h;paint(c.getContext('2d'),w,h);
 let map=new T.CanvasTexture(c);map.colorSpace=T.SRGBColorSpace;map.anisotropy=4;
 return new T.MeshStandardMaterial({map,metalness,roughness,side:T.DoubleSide});
}
function mesh(g,geo,m,x=0,y=0,z=0){
 let o=new T.Mesh(geo,mat(m));o.position.set(x,y,z);o.castShadow=o.receiveShadow=true;g.add(o);stats.parts++;return o
}
function group(g,name,x=0,y=0,z=0){
 let o=new T.Group();o.name=name;o.position.set(x,y,z);g.add(o);return o
}
function box(g,m,x,y,z,w,l,h,r=0,a=0){
 let key=r?[w,l,h,r].join('/'):'cube';
 let shape=geos[key]??=(r?new RoundedBoxGeometry(w,l,h,1,Math.min(r,w/2,l/2,h/2)):new T.BoxGeometry(1,1,1));
 let o=mesh(g,shape,m,x,y,z);if(!r)o.scale.set(w,l,h);o.rotation.z=a;return o
}
function disk(g,m,x,y,z,r,h,n=0){
 n=n||(r>=18?128:r>=5?64:r>=2?32:16);
 let geo=geos['c'+n]??=new T.CylinderGeometry(1,1,1,n).rotateX(PI/2);
 let o=mesh(g,geo,m,x,y,z);o.scale.set(r,r,h);return o
}
function pipe(g,m,A,B,r,n=16){
 let a=v(...A),b=v(...B),d=b.clone().sub(a);
 let o=disk(g,m,...a.add(b).multiplyScalar(.5).toArray(),r,d.length(),n);o.quaternion.setFromUnitVectors(v(0,0,1),d.normalize());return o
}
function rod(g,m,A,B,w,h,r=0){
 return box(g,m,(A[0]+B[0])/2,(A[1]+B[1])/2,A[2],hypot(B[0]-A[0],B[1]-A[1]),w,h,r,atan2(B[1]-A[1],B[0]-A[0]))
}
function ring(g,m,x,y,z,R,r,h,n=0,start=0,len=TAU){
 n=n||(R>=15?128:R>4?48:20);
 let shape=new T.Shape();shape.absarc(0,0,R,start,start+len,false);
 if(len>=TAU-.0001){if(r)shape.holes.push(hole(0,0,r))}
 else{if(r)shape.absarc(0,0,r,start+len,start,true);else shape.lineTo(0,0);shape.closePath()}
 return extrude(g,m,x,y,z,h,shape,0,Math.ceil(n/2));
}
function torus(g,m,x,y,z,R,r,n=0){
 let key='t'+[R,r,n],geo=geos[key]??=new T.TorusGeometry(R,r,6,n||(R>12?96:R>3?48:18));
 return mesh(g,geo,m,x,y,z)
}
function hole(x,y,r){let p=new T.Path();p.absarc(x,y,r,0,TAU,true);return p}
function rect(x,y,w,h,r=0){
 let p=new T.Shape();let a=x-w/2,b=x+w/2,c=y-h/2,d=y+h/2;
 r=Math.min(w/2,h/2,r);p.moveTo(a+r,c);p.lineTo(b-r,c);p.quadraticCurveTo(b,c,b,c+r);p.lineTo(b,d-r);p.quadraticCurveTo(b,d,b-r,d);p.lineTo(a+r,d);p.quadraticCurveTo(a,d,a,d-r);p.lineTo(a,c+r);p.quadraticCurveTo(a,c,a+r,c);p.closePath();return p
}
function poly(pts){let s=new T.Shape(pts.map(([x,y])=>new T.Vector2(x,y)));s.closePath();return s}
function extrude(g,m,x,y,z,h,s,b=0,n=12){
 let geo=new T.ExtrudeGeometry(s,{depth:h,bevelEnabled:!!b,bevelThickness:b,bevelSize:b,bevelSegments:2,curveSegments:n,steps:1});
 return mesh(g,geo,m,x,y,z-h/2)
}
function curve(g,m,pts,r,n=22,z=6){
 let shape=new T.CatmullRomCurve3(pts.map(p=>v(...p)));
 return mesh(g,new T.TubeGeometry(shape,n,r,z,false),m)
}
function helix(g,m,A,B,R,r,turns){
 let length=hypot(...B.map((x,i)=>x-A[i])),n=Math.ceil(turns*10),pts=[];
 for(let i=0;i<=n;i++){let a=turns*TAU*i/n;pts.push([R*cos(a),R*sin(a),i*length/n])}
 let o=curve(g,m,pts,r,n,5);o.quaternion.setFromUnitVectors(v(0,0,1),v(...B).sub(v(...A)).normalize());o.position.set(...A);return o
}
function screw(g,x,y,z,r=1.55,head='torx',m='steel'){
 disk(g,'dark',x,y,z+.04,r*1.14,.11);disk(g,m,x,y,z+.19,r,.32,24);torus(g,m,x,y,z+.34,r*.89,.099);
 if(head==='torx'){
 disk(g,'iron',x,y,z+.361,r*.37,.02,6);
 for(let i=0;i<3;i++)box(g,'dark',x,y,z+.39,r*.94,r*.19,.02,0,PI*i/3+.21)
 }else for(let i=0;i<2;i++)box(g,'dark',x,y,z+.38,r*1.35,r*.26,.03,0,PI*i/2+.24)
}
function sticker(g,m,x,y,z,w,h,axis='z'){
 let o=mesh(g,new T.PlaneGeometry(w,h),m,x,y,z);if(axis==='front')o.rotation.x=PI/2;return o
}
function badge(g,text,x,y,z,w,h,bg='#d6d3c7',fg='#323a3e',axis='front'){
 let m=tex(512,Math.max(32,Math.round(512*h/w)),(c,W,H)=>{c.fillStyle=bg;c.fillRect(0,0,W,H);c.font='bold '+Math.min(H*.72,W/(text.length*.62))+'px Arial';c.fillStyle=fg;c.textAlign='center';c.textBaseline='middle';c.fillText(text,W/2,H*.54,W*.96)});
 return sticker(g,m,x,y,z,w,h,axis)
}
function barcode(c,x,y,w,h){let j=x;for(let i=1;j<x+w-5;i++){let t=2+((i*149)^i)%5;c.fillRect(j,y,t,h);j+=t+2+(i*89)%4}}
function driveLabel(g,x,y,z,w,h,title,model,capacity){
 let m=tex(1024,840,(c,W,H)=>{
 c.fillStyle='#eeeae1';c.fillRect(0,0,W,H);c.fillStyle='#18232f';c.fillRect(0,0,W,126);c.font='bold 75px Arial';c.fillStyle='#fff';c.fillText(title,35,90,760);c.fillStyle='#f9ab44';c.fillRect(870,32,115,53);
 c.fillStyle='#1b262f';c.font='bold 46px Consolas';c.fillText(model,36,202);c.font='bold 56px Arial';c.textAlign='right';c.fillText(capacity,984,204);c.textAlign='left';barcode(c,38,235,945,59);
 c.font='27px Consolas';c.fillText('S/N   A86 0219 3147      •      REV 02',38,336);
 c.fillRect(38,365,944,3);c.font='bold 25px Arial';c.fillText('MECHANICAL ASSEMBLY',40,410);c.fillText('INTERFACE',605,410);c.font='24px Consolas';
 for(let [i,s] of ['Designed for horizontal mounting','Protect against static discharge','Keep airflow passages clear','Handle by the base casting'].entries())c.fillText(s,40,460+i*38);
 c.fillText('1    3    5    7',610,463);for(let i=0;i<8;i++){c.fillRect(623+(i%4)*69,481+Math.floor(i/4)*24,12,12)}c.strokeStyle='#18232f';c.lineWidth=5;c.strokeRect(613,475,32,52);c.fillText('2    4    6    8',610,562);
 c.fillRect(38,625,944,3);barcode(c,38,666,500,66);c.fillText('ATLAS • CUTAWAY STUDY',38,786);c.font='bold 33px Arial';c.fillText('86Box   /   '+('0'+rig.k).slice(-2),660,716);c.font='22px Arial';c.fillText('Illustrative hardware label',660,770)
 });sticker(g,m,x,y,z,w,h)
}
function merge(g){
 // Each direct mesh is static in its immediate frame. Preserve child pivots and timeline transforms.
 for(let c of [...g.children])if(c.isGroup)merge(c);
 let buckets=new Map();
 for(let o of [...g.children])if(o.isMesh&&!o.userData.dynamic&&!Array.isArray(o.material)){
 let a=buckets.get(o.material)||[];a.push(o);buckets.set(o.material,a)}
 for(let [m,a] of buckets){if(a.length<2)continue;
 let count=0,ic=0;for(let o of a){let geo=o.geometry;count+=geo.attributes.position.count;ic+=geo.index?.count||geo.attributes.position.count}
 let geo=new T.BufferGeometry(),pos=new Float32Array(count*3),nor=new Float32Array(count*3),uv=new Float32Array(count*2),idx=new Uint32Array(ic),p=0,b=0;
 let temp=v(),normal=new T.Matrix3();
 for(let o of a){o.updateMatrix();normal.getNormalMatrix(o.matrix);let {position:P,normal:N,uv:U}=o.geometry.attributes,I=o.geometry.index;
 for(let j=0;j<(I?I.count:P.count);j++)idx[b++]=p+(I?I.getX(j):j);
 for(let j=0;j<P.count;j++,p++){temp.fromBufferAttribute(P,j).applyMatrix4(o.matrix).toArray(pos,p*3);
 if(N)temp.fromBufferAttribute(N,j).applyNormalMatrix(normal).toArray(nor,p*3);
 if(U){uv[p*2]=U.getX(j);uv[p*2+1]=U.getY(j)}}
 g.remove(o)}
 geo.setAttribute('position',new T.BufferAttribute(pos,3));geo.setAttribute('normal',new T.BufferAttribute(nor,3));geo.setAttribute('uv',new T.BufferAttribute(uv,2));geo.setIndex(new T.BufferAttribute(idx,1));let o=new T.Mesh(geo,m);o.castShadow=o.receiveShadow=true;g.add(o)}
}
function label(g,x,y,z,name,desc){labels.push({g,p:v(x,y,z),name,desc})}
function stage(g,name,z,explode,role){
 const o=group(g,name,0,0,z);o.userData={rest:z,explode,role};rig.layers.push(o);return o
}
function radial(g,m,x,y,z,R,ri,fn,from=0,len=TAU){
 let n=144,a=new T.RingGeometry(ri,R,n,1,from,len),P=a.attributes.position,U=a.attributes.uv;
 for(let i=0;i<P.count;i++)U.setXY(i,.5+P.getX(i)/(2*R),.5+P.getY(i)/(2*R));
 return mesh(g,a,fn||m,x,y,z)
}
function gloss(omega,type,idx){
 let optical=type==='optical';
 return tex(1024,1024,(c,W,H)=>{
 let img=c.createImageData(W,H),q=img.data;
 for(let y=0;y<H;y++)for(let x=0;x<W;x++){
 let r=hypot(x-512,y-512),a=atan2(y-512,x-512),base=(type==='oxide'?61:optical?154:159)+sin(r*.88)*3+sin(r*2.9)*3+sin(a*3+omega)*10+cos(a*5)*6+cos(a*2-1.6)*27;
 let i=(y*W+x)*4;
 for(let j=0;j<3;j++){
 let hue=optical?sin(a*5+j*2+r*.011)*51+cos(9*a-j*2)*16:type==='oxide'?(j? -8:8):j*5;
 q[i+j]=base+hue}q[i+3]=255}
 c.putImageData(img,0,0);

 },type==='oxide'?.3:optical?.53:.84,type==='oxide'?.37:.2)
}


// A flat polyimide ribbon follows its two real end anchors. Reuse the
// vertices on seeks and keep the motion out of the static mesh batches.
function flexLead(g,name,width,path,axis=2,finish='amber'){
 const n=28,geo=new T.BufferGeometry(),pts=new Float32Array((n+1)*6),uv=[],idx=[];
 for(let i=0;i<=n;i++){
 let k=i*2;uv.push(i/n,0,i/n,1);if(i<n)idx.push(k,k+1,k+3,k,k+3,k+2)
 }
 let c=tex(32,192,(c,w,h)=>{
 c.fillStyle=finish==='amber'?'#9a4716':'#dbdac9';c.fillRect(0,0,w,h);
 for(let i=0;i<12;i++){c.fillStyle=finish==='amber'?'#f2a64e':'#888b8a';c.fillRect(0,i*16+3,w,8)}
 });
 geo.setIndex(idx);geo.setAttribute('position',new T.BufferAttribute(pts,3));geo.setAttribute('uv',new T.Float32BufferAttribute(uv,2));
 let o=mesh(g,geo,c);o.name=name;o.userData.dynamic=true;o.frustumCulled=false;
 let lastY=null;
 function update(s){
 if(lastY===s.radius)return;lastY=s.radius;
 let curve=new T.CatmullRomCurve3(path(s).map(p=>v(...p)));
 for(let i=0;i<=n;i++){
 let pt=curve.getPoint(i/n);pt.toArray(pts,6*i);pt.toArray(pts,6*i+3);pts[i*6+axis]-=width/2;pts[i*6+3+axis]+=width/2
 }
 geo.attributes.position.needsUpdate=true;geo.computeVertexNormals();geo.computeBoundingSphere()
 }
 update({radius:rig.R*.8});let prev=rig.tail;rig.tail=s=>{if(prev)prev(s);update(s)}
}
function followBand(g,name,x,y,z,offset,width){
 let band=box(g,'nickel',x,y,z,.31,1,width);band.userData.dynamic=true;band.name=name;
 let prev=rig.tail;rig.tail=s=>{
 if(prev)prev(s);let endpoint=rig.Y+s.radius+offset;
 band.position.y=(y+endpoint)/2;band.scale.y=Math.max(.08,abs(y-endpoint))
 }
}
