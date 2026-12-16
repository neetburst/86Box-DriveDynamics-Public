/* Geometry in mm. Board underside is the populated face. Rear is +Y.
   Small components are batched by finish, independent of drive motion. */
export function electronics(T, group, {k,W,D,H,pcbZ=-1}) {
  const B = new T.Group(), R = new T.Group();
  B.name='Logic board'; R.name='Rear connectors'; group.add(B,R);
  const old = k===1||k===3, opt=k>=6, floppy=k===0, mo=k===5;
  const edge=D/2, w=W-5;

  const bottom=pcbZ-(floppy?1:1.58), pi=Math.PI;
  const solder=0xb9c2c2,tin=0xe3e0d9,gold=0xd9a549,mold=0x20242a,lip=0x393e43,
    socket=0x14191c,cer=0xbd8f61,ivory=0xe3ddc8,mask=old?0x365335:0x155345;
  let parent=B, geometries=new Map();
  const white = new T.Color();
  // Position and normal channels are baked once and grouped into three finishes.
  const batch=[[],[],[]],scratch=new T.Matrix4(), normal=new T.Matrix3(),point=new T.Vector3(),nv=new T.Vector3();
  function src(key,fn) {
    if(!geometries.has(key)){let g=fn();geometries.set(key,g.index?g.toNonIndexed():g)}
    return geometries.get(key);
  }
  function put(g,x,y,z,sx,sy,sz,col,finish=0,rx=0,ry=0,rz=0){
    let target=batch[finish],p=g.attributes.position,n=g.attributes.normal;
    scratch.makeRotationFromEuler(new T.Euler(rx,ry,rz,'ZYX')).scale(point.set(sx,sy,sz)).setPosition(x,y,z);
    normal.getNormalMatrix(scratch);white.setHex(col);
    for(let i=0;i<p.count;i++){
      point.fromBufferAttribute(p,i).applyMatrix4(scratch);
      nv.fromBufferAttribute(n,i).applyNormalMatrix(normal);
      target.push(point.x,point.y,point.z,nv.x,nv.y,nv.z,white.r,white.g,white.b);
    }
  }
  function finish(){
    batch.forEach((v,i)=>{
      if(!v.length)return;
      const g=new T.BufferGeometry(),data=new T.InterleavedBuffer(new Float32Array(v),9);
      ['position','normal','color'].forEach((a,j)=>g.setAttribute(a,new T.InterleavedBufferAttribute(data,3,3*j)));
      const m=new T.MeshStandardMaterial({vertexColors:true,metalness:[.05,.6,.16][i],roughness:[.74,.32,.44][i]});
      let mesh=new T.Mesh(g,m);mesh.castShadow=mesh.receiveShadow=true;parent.add(mesh);v.length=0;
    });
  }
  const cube=src('b',()=>new T.BoxGeometry(1,1,1));
  function box(x,y,z,a,b,h,c,f=0,rx=0,ry=0,rz=0){put(cube,x,y,z,a,b,h,c,f,rx,ry,rz)}
  function drum(x,y,z,r,h,c,f=1,axisY=false,n=16,rt=1){
    const g=src('d'+n+'-'+rt,()=>new T.CylinderGeometry(rt,1,1,n));
    put(g,x,y,z,r,h,r,c,f,axisY?0:pi/2);
  }
  function flat(x,y,z,a,b,cv,rear=false){
    const map=new T.CanvasTexture(cv);
    map.colorSpace=T.SRGBColorSpace;map.anisotropy=8;
    const mesh=new T.Mesh(new T.PlaneGeometry(a,b),new T.MeshStandardMaterial({map,roughness:.72}));

    mesh.rotation.x=pi;
    if(rear)mesh.rotation.set(pi/2,0,pi,'ZYX');
    mesh.position.set(x,y,z);mesh.receiveShadow=true;parent.add(mesh);
  }
  function tile(a,b,p=16){
    let cv=document.createElement('canvas');cv.width=Math.ceil(a*p);cv.height=Math.ceil(b*p);
    let g=cv.getContext('2d');g.scale(cv.width/a,cv.height/b);return [cv,g]
  }
  function print(x,y,z,a,b,lines,base='#22262b',ink='#bbc1c0',rear=false){
    let [cv,ctx]=tile(a,b,24);ctx.fillStyle=base;ctx.fillRect(0,0,a,b);
    ctx.textAlign='center';ctx.textBaseline='middle';ctx.fillStyle=ink;
    let fs=Math.min((b/lines.length)*.73,a*.95/(.63*Math.max(...lines.map(s=>s.length))));
    ctx.font='bold '+fs+'px monospace';
    lines.forEach((s,i)=>ctx.fillText(s,a/2,(i+.5)*b/lines.length));
    flat(x,y,z,a,b,cv,rear)
  }
  // All locations in a board definition use physical mm. The route candidates
  // are indexed by actual contact centres, with a separate occupancy map per
  // board. These are illustrative connections, not an electrical netlist.
  group.userData.chips=[];
  const chips=group.userData.chips, stats=group.userData.routing=[];
  const rear=edge-11.4;
  function board(cx,cy,width,length,legend,populate,single=false) {
    const x0=cx-width/2, y0=cy-length/2, z=bottom;
    const darkMask=old?'#345732':k===4?'#104468':floppy?'#245647':opt?'#105142':'#103d37';
    const trace=old?'#678254':k===4?'#327391':floppy?'#509376':opt?'#348265':'#276f5a';
    const silk='#dfdfbf';
    const [cv,c]=tile(width,length,Math.min(24,2450/Math.max(width,length)));
    // Positions use the same local datum for the silkscreen, leads and copper.
    c.translate(width/2,0);
    c.fillStyle=darkMask;c.fillRect(-width/2,0,width,length);
    c.lineJoin='round';c.lineCap='round';
    const frame=[],names=[],pins=[],obstacles=[],pairs=[],parts={};

    function block(x,y,a,b){obstacles.push([x,y,a,b])}
    function pin(x,y,dx,dy,a=.36,b=.36,family='io'){
      let p={x,y,dx,dy,a,b,id:pins.length+1,family};pins.push(p);return p;
    }
    function mark(x,y,s,h=1.5){names.push([x,y,s,h])}
    function outline(x,y,a,b){frame.push([x,y,a,b])}
    function identify(x,y,title,desc,t=1.9){
      chips.push({name:title,desc,x:x+cx,y:y+y0,z:z-t});
    }
    function connects(a,b,n,offset=0){
      if(!a?.length||!b?.length)return;
      n=Math.min(n,a.length,b.length);
      const u=Math.floor((a.length-n)/2),v=Math.floor((b.length-n)/2);
      for(let j=0;j<n;j++){
        const p=a[u+j],q=b[Math.min(b.length-1,Math.max(0,v+j+offset))];
        if(p&&q)pairs.push([p,q]);
      }
    }
    function pad(x,y,a,b){
      box(cx+x,y0+y,z-.086,a,b,.155,solder,1)
    }
    function chipFace(x,y,a,b,name,small=false){
      const [m,pen]=tile(a,b,42);pen.translate(a/2,b/2);pen.rotate(pi);
      pen.fillStyle='#25282b';pen.fillRect(-a/2,-b/2,a,b);
      pen.fillStyle='#535457';pen.beginPath();pen.arc(-a*.4,-b*.385,Math.min(a,b)*.036,0,2*pi);pen.fill();
      pen.textAlign='center';pen.textBaseline='middle';
      const lines=name.split('|');
      let size=Math.min(b/(lines.length+1)*.86,a*1.41/Math.max(...lines.map(s=>s.length)),small?1.12:1.55);
      pen.font='bold '+size+'px Consolas, monospace';pen.fillStyle='#bdc0b9';
      lines.forEach((s,i)=>pen.fillText(s,0,(i-(lines.length-1)*.5)*size*1.27));
      flat(x,y,z-(small?1.46:1.89)-.035,a,b,m);
    }
    // A package can be a two-sided SOP/TSOP, a quad flat pack or a ball grid.
    // Pitch and body dimensions are model parameters, independent of pad count.
    function ic(id,name,role,x,y,a,b,n,m=0,pitch=.5,type='lead'){
      const X=cx+x,Y=y0+y,t=(a<7?1.46:1.89);
      let sides=parts[id]={R:[],D:[],L:[],U:[]};
      const hidden=type==='bga';
      block(x,y,a+.03,b+.03);
      box(X,Y,z-.85,a,b,1.22,mold);
      box(X,Y,z-(t+.84)/2,a-.32,b-.32,t-.84,0x25282b);
      if(hidden){
        box(X,Y,z-.25,a+.25,b+.25,.32,0x264836);
        for(let i=0;i<Math.floor(a/.85);i++)for(let d of [-1,1]){
          let q=i*.85-a*.5+.52;
          drum(X+q,Y+d*(b/2-.22),z-.115,.21,.23,tin,1,false,7);
          drum(X+d*(a/2-.22),Y+q,z-.115,.21,.23,tin,1,false,7);
        }
      }
      for(let [side,dx,dy,count] of [['L',-1,0,n],['R',1,0,n],['U',0,-1,m],['D',0,1,m]]){
        let step=Math.min(pitch,((dx?b:a)-.7)/Math.max(count-1,1));
        for(let i=0;i<count;i++){
          let o=(i-(count-1)*.5)*step,px=x+dx*(a/2+.8)+(dx?0:o),py=y+dy*(b/2+.8)+(dx?o:0);
          const p=Math.min(.48,step*.46),pa=dx?1.16:p+.08,pb=dx?p+.08:1.16;
          if(hidden){
            const h=pin(px,py,dx,dy,.31,.31,'bga');
            sides[side].push(h);continue;
          }
          sides[side].push(pin(px,py,dx,dy,pa,pb));
          pad(px,py,pa,pb);
          const u=cx+px,V=y0+py;
          box(u,V,z-.236,dx?.82:p,dx?p:.82,.19,tin,1);
          box(u-dx*.42,V-dy*.42,z-.55,dx?.78:p,dx?p:.78,.138,solder,1,dy*.96,-dx*.96);
          box(u-dx*.76,V-dy*.76,z-.86,dx?.48:p,dx?p:.48,.16,tin,1)
        }
      }
      chipFace(X,Y,a-.38,b-.38,name,a<7);
      outline(x,y,a+3.46,b+(m?3.46:.74));
      mark(x+a/2-2,y+b/2+(m?2.54:1.21),id,1.13);
      const marking=id==='U3'&&k===4?'Covered package':name.startsWith('ST|')?'100274360':name.startsWith('hynix|')?'HY57V161610DTC-6':name.startsWith('12P102')?'12P102 / 2329':name.startsWith('27LV520')?'27LV520 / 90XC':name.split('|').at(-1);
      identify(x,y,id+' · '+marking,role,t);
      return sides;
    }
    function dip(id,name,role,x,y,count,select=true){
      let n=count/2,l=n*2.54,X=x+cx,Y=y+y0;
      const sides=parts[id]={R:[],L:[],U:[],D:[]};
      block(x,y,6.45,l-.36);
      box(X,Y,z-2.36,6.66,l-.5,3.8,mold);
      box(X,Y,z-4.29,6.45,l-.72,.19,0x23252a);
      for(let dx of [-1,1])for(let i=0;i<n;i++){
        let py=y+(i-(n-1)*.5)*2.54,px=x+dx*3.81;
        sides[dx>0?'R':'L'].push(pin(px,py,dx,0,1.54,1.54,'dip'));
        drum(cx+px,y0+py,z-.11,.8,.2,solder,1,false,12);
        box(cx+px,y0+py,z-1.05,.34,1.06,2.2,solder,1);
        box(cx+px-dx*.27,y0+py,z-2.17,.92,1.1,.28,tin,1);
        drum(cx+px,y0+py,pcbZ+.13,.67,.42,solder,1,false,9,.56);
      }
      drum(X,Y+l/2-1,z-4.41,.84,.05,lip,0);
      let [tileIC,p]=tile(6.32,l-3.1,24);
      p.fillStyle='#22262b';p.fillRect(0,0,6.32,l-3.1);
      p.translate(3.16,(l-3.1)/2);p.rotate(pi/2);
      p.fillStyle='#c8c8b7';p.textAlign='center';p.textBaseline='middle';
      p.font='bold '+Math.min(1.71,(l-4)/(name.length*.62))+'px monospace';p.fillText(name,0,0);
      flat(X,Y,z-4.425,6.32,l-3.1,tileIC);
      outline(x,y,9.98,l+.27);mark(x,y+l/2+1.12,id,1.15);
      if(select)identify(x,y,id+' · '+name,role,4.42);
      return sides
    }
    function wirePad(x,y,dx,dy){
      drum(cx+x,y0+y,z-.105,.69,.19,solder,1,false,10);
      drum(cx+x,y0+y,pcbZ+.21,.69,.55,tin,1,false,10,.5);
      return pin(x,y,dx,dy,1.34,1.34,'dip')
    }
    function axial(x,y,j){
      let X=cx+x,Y=y0+y;
      block(x,y,1.96,6.1);
      drum(X,Y,z-1.42,.96,5.75,0xc3a77d,0,true,12);
      for(let d of [-1,1]){
        wirePad(x,y+d*4.31,0,d);
        drum(X,Y+d*3.47,z-1.42,.21,1.81,tin,1,true,9);
        drum(X,Y+d*4.31,z-.75,.21,1.54,tin,1,false,9)
      }
      const pigments=[0x342c28,0x672e1e,0xb63d26,0xcd7826,0xc2a83c,0x235b4c,0x2a4661];
      for(let [i,c] of [pigments[1+j%6],pigments[j%3],pigments[2+j%2],0xb29b52].entries()){
        drum(X,Y+[-1.88,-1.03,-.21,1.72][i],z-1.42,.98,.46,c,0,true,12)
      }
    }
    function discrete(x,y){
      const X=cx+x,Y=y0+y;
      block(x,y,4.7,4.4);
      drum(X,Y,z-4.1,2.24,4.11,mold,0,false,20);
      box(X,Y-1.49,z-4.1,3.98,1.6,4.14,0x262529);
      for(let j=-1;j<=1;j++){
        wirePad(x+j*1.9,y,j,0);
        drum(X+j*1.9,Y,z-1.35,.245,2.45,tin,1,false,8)
      }
    }
    function socketStrip(x,y,n){
      block(x,y,n*2.54+.7,3.8);
      box(cx+x,y0+y,z-1.12,n*2.54+.7,3.8,2.1,ivory);
      for(let i=0;i<n;i++){
        let xx=x+(i-(n-1)*.5)*2.54;
        wirePad(xx,y,0,1);
        box(cx+xx,y0+y,z-3.78,.65,.65,3.64,tin,1)
      }
    }
    function passive(x,y,j,vertical=false){
      if(old){let X=cx+x,Y=y0+y;
        block(x,y,2,4.28);
        wirePad(x,y-1.27,0,-1);wirePad(x,y+1.27,0,1);
        for(let d of [-1,1])drum(X,Y+d*1.27,z-1.18,.19,2.22,solder,1,false,8);
        box(X,Y,z-3.64,1.76,3.97,4.56,0xbe7938);
        drum(X,Y,z-5.8,.87,3.92,0xb9773a,0,true,10);return
      }
      let dx=vertical?0:1,dy=vertical?1:0,caps=j%3!==0;
      block(x,y,dx?1.33:.83,dy?1.33:.83);
      box(cx+x,y0+y,z-.395,dx?1.56:.82,dy?1.56:.82,caps?.66:.43,caps?cer:0x262625,0);
      for(let side of [-1,1]){
        let px=x+dx*side*.84,py=y+dy*side*.84;
        pad(px,py,dx?.91:1.04,dy?.91:1.04);
        box(cx+px,y0+py,z-.336,dx?.47:.87,dy?.47:.87,.58,solder,1);
        pin(px,py,dx*side,dy*side,dx?.91:1.04,dy?.91:1.04,'rc');
      }
    }
    function row(x,y,n,angle=0,pitch=2.06){
      for(let i=0;i<n;i++)passive(x+(angle?i*pitch:0),y+(angle?0:i*pitch),i,!!angle)
    }
    function can(x,y,r=3.12){
      const X=cx+x,Y=y0+y;
      block(x,y,r*2+.34,r*2+.34);
      box(X,Y,z-.44,2*r+.35,2*r+.35,.81,lip);
      drum(X,Y,z-2.83,r,4.34,solder,1,false,24);
      drum(X,Y,z-5.01,r-.18,.16,0xd1d2c9,1,false,24);
      for(let q=0;q<3;q++)box(X,Y,z-5.1,r*1.12,.116,.044,0x626765,1,0,0,q*pi/3);
      box(X-r*.74,Y,z-5.11,.48,2.21,.06,0x373733);
      for(let side of [-1,1]){
        pad(x+side*(r+.3),y,1.42,1.72);
        pin(x+side*(r+.3),y,side,0,1.42,1.72,'power');
      }
      mark(x+r+.46,y+2.35,'+',1.57)
    }
    function crystal(x,y,freq){
      let X=cx+x,Y=y0+y;
      block(x,y,12,4.85);
      box(X,Y,z-.45,11.8,4.8,.72,lip);box(X,Y,z-1.34,8.35,4.28,1.44,solder,1);
      for(let side of [-1,1]){
        drum(X+side*4.18,Y,z-1.34,2.14,1.44,solder,1);
        pin(x+side*6.5,y,side,0,1.27,1.45);pad(x+side*6.5,y,1.27,1.45);
      }
      const [m,pen]=tile(7.7,3.4,32);pen.translate(3.85,1.7);pen.rotate(pi);
      pen.fillStyle='#c5c6be';pen.fillRect(-4,-2,8,4);pen.fillStyle='#293035';pen.font='bold 1.24px monospace';pen.textAlign='center';pen.fillText(freq,0,.4);
      flat(X,Y,z-2.11,7.7,3.4,m);mark(x,y+3.43,'X1',1.14);
    }
    function flex(x,y,n,tag,pitch=.8,dir=1){
      let X=cx+x,Y=y0+y;
      block(x,y,n*pitch+2.6,4.2);
      box(X,Y,z-1.16,n*pitch+2.6,4.2,2.2,ivory);
      box(X,Y-dir*1.12,z-2.32,n*pitch+1.15,1.38,.6,lip);
      let contacts=[];
      for(let i=0;i<n;i++){
        let u=x+(i-(n-1)/2)*pitch;
        box(cx+u,Y+dir*.54,z-2.28,pitch*.45,2.01,.22,gold,1);
        pad(u,y+dir*2.34,pitch*.56,1.31);
        contacts.push(pin(u,y+dir*2.34,0,dir,pitch*.56,1.31));
      }
      mark(x,y-dir*3.27,tag,1.2);return contacts
    }
    function tails(x,n,p=2.54,slot=false){
      let out=[];
      for(let i=0;i<n;i++){
        let px=x+(i-(n-1)/2)*p;
        if(!slot){
          // The rear rank exits between the columns of the forward rank.
          let y=length-2.12;
          out.push(pin(px,y,0,-1,1.47,1.47,'bus'));
          if(!(n===20&&i===9)){
            let other=pin(px,length-3.85,0,-1,1.49,1.49,'bus');
            out[out.length-1]=other;
          }
        }else out.push(pin(px,length-1.67,0,-1,.54,.67,'edge'))
      }
      return out;
    }
    function screws(small=false){
      let r=small?1.62:2.33,margin=small?2.88:4;
      for(let x of [-width*.5+margin,width*.5-margin])for(let y of [margin,length-((k===2||k===4||mo)&&x<0?8.7:margin)]){
        let X=cx+x,Y=y0+y;block(x,y,2*r+1.63,2*r+1.63);
        drum(X,Y,z-.095,r+.63,.13,gold,1,false,28);
        drum(X,Y,z-.31,r,.46,solder,1,false,24);
        drum(X,Y,z-.56,r*.96,.14,0xa9b1b2,1,false,24,.92);
        for(let i=0;i<3;i++)box(X,Y,z-.65,r,r*.224,.06,0x353934,0,0,0,i*pi/3);
      }
    }
    screws(single);outline(0,length*.5,width-1.54,length-1.54);
    mark(0,2.53,legend,1.55);
    populate({axial,discrete,socketStrip,ic,dip,passive,row,can,crystal,flex,tails,connects,mark,identify,block,pad,pin,parts});

    if(!single&&Math.abs(cy+length*.5-rear)<.02){
      const powerX=(old?(k===3?-53:-52):opt?-55:mo?-36:-36.5)-cx;
      for(let i=0;i<4;i++)pin(powerX+(i-1.5)*5.08,length-2.5,0,-1,2.34,2.34,'power');
      const headers=opt?[[26,3],[43,4,1],[59,2,1]]:mo?[]:old?[[k===3?54:-18,k===3?4:6]]:[[-16.5,4]];
      for(let [x,n,a] of headers)for(let l=0;l<(a?1:2);l++)for(let j=0;j<n;j++)
        pin(x+(j-(n-1)*.5)*2.54,length-1.88-l*2.54,0,-1,1.27,1.27,'bus');
    }

    // Geometric routing. Reject a path if it crosses previously drawn copper
    // or a foreign pad. End unfinished fanouts at a via or test land.
    const S=10,nx=Math.ceil(width*S)+2,ny=Math.ceil(length*S)+2,occ=new Int16Array(nx*ny);
    const ix=x=>Math.round((x+width/2)*S)+1,iy=y=>Math.round(y*S)+1;
    function rect(x,y,a,b,id){
      let hi=Math.min(ny-1,iy(y+b/2)),xx=Math.max(0,ix(x-a/2)),end=Math.min(nx,ix(x+a/2)+1);
      for(let j=Math.max(0,iy(y-b/2));j<=hi;j++)occ.fill(id,j*nx+xx,j*nx+end)
    }
    for(let o of obstacles)rect(...o,-1);
    for(let p of pins)rect(p.x,p.y,p.a+.22,p.b+.22,p.id);
    let links=0,fanouts=0,points=[],used=new Set();
    function clear(x,y,p,q,r){
      let u=ix(x),v=iy(y);
      if(u<=6+r||u>=nx-6-r||v<=6+r||v>=ny-6-r)return false;
      for(let yy=v-r;yy<=v+r;yy++)for(let xx=u-r;xx<=u+r;xx++){
        let id=occ[yy*nx+xx];if(id!==0&&id!==p&&id!==q)return false;
      }
      return true
    }
    function route(p,q,corners,size=.18,land=false){
      let prev=p,tmp=[],radius=size>.27?2:1;
      for(let a of corners.concat(q)){
        let n=Math.max(1,Math.ceil(Math.hypot(a.x-prev.x,a.y-prev.y)*S*1.35));
        for(let i=1;i<=n;i++){
          let x=prev.x+(a.x-prev.x)*i/n,y=prev.y+(a.y-prev.y)*i/n;
          if(!clear(x,y,p.id,q.id,radius))return false;
          tmp.push(iy(y)*nx+ix(x));
        }
        prev=a
      }
      if(land&&!clear(q.x,q.y,p.id,0,3))return false;
      c.beginPath();c.moveTo(p.x,p.y);for(let a of corners)c.lineTo(a.x,a.y);
      c.lineTo(q.x,q.y);c.strokeStyle=trace;c.lineWidth=size;c.stroke();
      for(let a of tmp)for(let k=-radius;k<=radius;k++)occ.fill(-1,a+k*nx-radius,a+k*nx+radius+1);
      used.add(p.id);
      if(!land){used.add(q.id);links++}
      else {rect(q.x,q.y,.52,.52,-1);points.push(q);fanouts++}
      return true;
    }
    function link(p,q){
      if(!p||!q||used.has(p.id)||used.has(q.id))return;
      let dx=q.x-p.x,dy=q.y-p.y;
      if(p.dx*dx+p.dy*dy<0||q.dx*dx+q.dy*dy>0)return;
      const horiz=Math.abs(dx)>=Math.abs(dy),a=Math.abs(horiz?dx:dy),b=Math.abs(horiz?dy:dx);
      let thick=(p.family==='power'||q.family==='power')?.36:old?.29:single?.25:.19;
      if(b<.06){route(p,q,[],thick);return}
      if(a-b<1.6)return;
      for(let pivot of [.5,.26,.74,.12,.88]){
        let v=(a-b)*pivot;if(Math.min(v,a-b-v)<.69)continue;
        let r={x:p.x+(horiz?Math.sign(dx)*v:0),y:p.y+(horiz?0:Math.sign(dy)*v)};
        let t={x:r.x+Math.sign(dx)*b,y:r.y+Math.sign(dy)*b};
        if(route(p,q,[r,t],thick))return
      }
    }
    for(let [p,q] of pairs)link(p,q);
    // Give the through-hole passives a local path to their nearest IC bank.
    if(old)for(let p of pins){
      if(used.has(p.id)||p.family!=='dip'||!p.dy)continue;
      let pick=pins.filter(q=>q.family==='dip'&&q.dx&&!used.has(q.id)&&Math.hypot(q.x-p.x,q.y-p.y)<15);
      pick.sort((a,b)=>Math.hypot(p.x-a.x,p.y-a.y)-Math.hypot(p.x-b.x,p.y-b.y));
      for(let q of pick.slice(0,5))link(p,q);
    }
    // Feed local bypass parts, then terminate unassigned leads without
    // implying a connection across an IC, screw annulus or board edge.
    for(let p of pins){
      if(p.family!=='rc'||used.has(p.id))continue;
      let candidates=pins.filter(q=>q.family==='io'&&!used.has(q.id)&&p.dx===-q.dx&&p.dy===-q.dy&&Math.hypot(q.x-p.x,q.y-p.y)<9);
      candidates.sort((a,b)=>Math.hypot(a.x-p.x,a.y-p.y)-Math.hypot(b.x-p.x,b.y-p.y));
      for(let q of candidates.slice(0,3))link(p,q);
    }
    for(let p of pins){
      if(used.has(p.id))continue;
      if(!p.dx&&!p.dy)continue;
      let length=p.family==='dip'?4.8:p.family==='rc'?1.5:p.family==='power'?9.27:p.family==='bus'||p.family==='edge'?10.4:3.85;
      for(let l of [length,length*.72,length*.5,1.31]){
        if(l<1.05)continue;
        let u=l+((p.id&1)?.61:0);
        let q={x:p.x+p.dx*u,y:p.y+p.dy*u,id:0};
        if(route(p,q,[],p.family==='power'?.53:old?.31:single?.22:.175,true))break;
      }
    }
    for(let p of points){
      let r=old?.33:single?.266:.225;
      c.fillStyle=single?'#d7c899':old?'#ced7b4':'#81a488';c.beginPath();c.arc(p.x,p.y,r,0,Math.PI*2);c.fill();
      if(!single){c.fillStyle='#061d1e';c.beginPath();c.arc(p.x,p.y,r*.53,0,Math.PI*2);c.fill()}
    }
    for(let [x,y,a,b] of frame){
      c.strokeStyle=silk;c.lineWidth=.11;c.strokeRect(x-a/2,y-b/2,a,b);
    }
    for(let [x,y,s,h] of names){
      c.save();c.translate(x,y);c.rotate(pi);c.textAlign='center';c.textBaseline='middle';
      c.font='bold '+h+'px Consolas, monospace';c.fillStyle=silk;c.fillText(s,0,0);c.restore();
    }
    box(cx,cy,pcbZ-(pcbZ-bottom)/2,width,length,pcbZ-bottom,mask);
    box(cx,cy,pcbZ-(pcbZ-bottom)/2,width+.03,length+.03,(pcbZ-bottom)*.76,0xa38a5a);
    flat(cx,cy,z-.045,width,length,cv);
    stats.push({board:legend,pads:pins.length,links,fanouts});
  }

  function driveBoards(){
    if(floppy){
      board(12,rear-24,56,48,'69-8934A   •   D359M3',({ic,tails,flex,connects,row,mark,passive})=>{
        const ctl=ic('IC1','MITSUMI|NCL039','Mitsumi D359M3 drive controller. The host provides the floppy disk controller and data separator.',0,24,8.7,8.7,12,12,.65);
        const host=tails(0,17),head=flex(0,7,12,'HEAD',.83),carriage=flex(-19,9,6,'STEP',1.25);flex(-9,12,8,'MOTOR',.8,1);
        connects(ctl.D,host,12);connects(ctl.U,head,12);
        row(14.1,14,9);row(18.5,17.1,6);row(-15,19,6);row(-19.1,22.2,5);row(9.4,20,5);
        mark(16,12,'R1   C1');mark(-17,34,'CN3');
      },true);
      board(0,-22.3,89,68,'69-8741B   •   SPINDLE',({ic,flex,row,can,mark,block,pad,pin,connects})=>{
        let driver=ic('IC1','MITSUMI|NCL049','Spindle control and output stage on the separate motor PCB. Source text gives NCL049, one photograph caption gives NCL048.',-28,32,6.3,10.8,16,0,.65);
        let a=flex(-25,58,8,'TO LOGIC',.8,-1);
        row(-38,22,6);row(-32,14,5,1);row(-34,45,6,1);can(30,46);can(31,20);
        block(0,42,37,37);
        drum(0,-14,bottom-.22,17.6,.19,0x495351,1,false,58);
        drum(0,-14,bottom-.37,13.13,.14,0x263531,0,false,48);
        drum(0,-14,bottom-.61,4.35,.67,0x788385,1,false,36);
        for(let j=0;j<3;j++){
          let t=j*2*pi/3,X=Math.cos(t)*14.86,Y=Math.sin(t)*14.86;
          drum(X,Y-14,bottom-.47,1.44,.52,solder,1);box(X,Y-14,bottom-.74,2.1,.38,.09,lip,0,0,0,t);
        }
        let pads=[];
        for(let i=0;i<4;i++){let y=27+i*1.39;pad(-16.5,y,1.48,.9);pads.push(pin(-16.5,y,-1,0,1.48,.9))}
        connects(driver.R,pads,4);mark(25,34,'FG   /   PHASE');
      },true);
      // The factory harness differs between revisions. Keep the two boards
      // physically distinct and show the interconnect as a folded cable.
      for(let i=0;i<8;i++){
        const dx=(i-3.5)*.8,dy=-dx*.58;
        const path=[[-25+dx,2.4],[-25+dx,8+dy],[3+dx,20+dy],[3+dx,rear-36]];
        for(let j=1;j<path.length;j++){
          let [a,b]=path[j-1],[x,y]=path[j];
          box((x+a)/2,(y+b)/2,bottom-.64,.76,Math.hypot(x-a,y-b)+.34,.32,i===0?0xc25b41:0x9ba5a6,0,0,0,-Math.atan2(x-a,y-b));
        }
      }
      box(-25,edge-15.15,-1.48,28,10.38,.98,mask);
    }

    if(old){
      const st=k===3,cols=st?8:6,nrow=st?6:5,dy=25.2,L=nrow*dy+12;
      const map=st?
        ['1B=74LS14 1C=74191 1D=6330-1',
        '2A=74123 2B=4020 2C=7410 2D=7445 2E=TPQ3904 2F=2074 2G=TPQ3904 2H=2074',
        '3A=74S74 3B=7404 3C=7408 3D=7406 3F=NE592',
        '4A=LM339 4B=7402 4C=7400 4D=74LS221',
        '5B=74LS14 5C=7438 5D=7438 5F=NE592 5H=7407',
        '6B=220/330R 6C=435704-7 6D=74S86 6E=74LS14 6F=26LS32 6G=26LS31 6H=74S74']:
        ['1F=SN7438N','2B=DM7406N 2C=DS75463N 2E=DM74LS14N 2F=RP1',
        '3A=UA733CN 3B=DM74LS20N 3C=SN74123N 3D=DM7404N 3E=SN7407N',
        '4A=NE592N 4B=DM74LS20N 4C=DM74LS74AN 4D=DS75462N 4E2=DS75462N 4F=DM7438N',
        '5B=LM311N 5C=DM74LS74AN 5D=SN74LS86N 5E=SN74221N'];
      const roles={
        '74191':'Position counter','6330-1':'Phase sequencing PROM','7445':'Decoded drive outputs','2074':'Power driver array',
        NE592:'Differential read amplifier',LM339:'Quad comparator', '26LS32':'Differential line receiver','26LS31':'Differential line driver',
        'NE592N':'Read amplifier','UA733CN':'Differential wideband amplifier','DM7406N':'Open-collector inverter',
        'DS75462N':'Dual peripheral driver','DS75463N':'Dual peripheral driver','LM311N':'Voltage comparator',
        'SN74123N':'Retriggerable monostable','SN74221N':'Dual monostable','SN7407N':'Open-collector buffer'
      };
      Object.assign(roles,{
        '74LS14':'Schmitt-trigger hex inverter','74S74':'Dual D flip-flop','7404':'Hex inverter','7408':'Quad AND gate','7406':'Open-collector inverter','7407':'Open-collector buffer','7402':'Quad NOR gate','7400':'Quad NAND gate','7410':'Triple NAND gate','74123':'Retriggerable monostable','4020':'Ripple counter','7438':'Open-collector NAND gate','TPQ3904':'NPN transistor array','74LS221':'Dual monostable','74S86':'Exclusive-OR gate','220/330R':'Bus termination network','435704-7':'Configuration shunt block',
        'SN7438N':'Open-collector NAND gate','DM74LS14N':'Schmitt-trigger hex inverter','RP1':'Termination network','DM74LS20N':'Dual four-input NAND gate','DM7404N':'Hex inverter','DM74LS74AN':'Dual D flip-flop','DM7438N':'Open-collector NAND gate','SN74LS86N':'Exclusive-OR gate'
      });
      const family=st?'Seagate ST-506':'Tandon TM100';
      board(0,rear-L/2,w,L,st?'SEAGATE    •    20019':'TANDON    •    TM100',({axial,discrete,socketStrip,dip,parts,can,row,connects,tails,mark,passive})=>{
        for(let r=0;r<nrow;r++){
          let left=null;
          for(let pair of map[r].split(' ')){
            let [id,n]=pair.split('='),col=id.charCodeAt(1)-65;
            let x=(col-(cols-1)/2)*(st?15.7:20.8),y=16.5+r*dy;
            let cnt=/^DS75|LM311/.test(n)?8:/191|6330|2074|4020|7445|74123|221|26LS|4357/.test(n)?16:14;
            let target=dip(id,n,(roles[n]||'Drive logic')+' · '+family+' '+id+'.',x,y,cnt,true);
            if(left)connects(left.R,target.L,Math.min(cnt/2,7));
            left=target;
            if(col!==cols-1){passive(x+(st?7.77:9.12),y+8,r,true);if(!st||col%2)axial(x+(st?7.77:9.12),y-3,r+col)}
          }
        }
        let host=tails(st?-15:19,17,2.54,true);
        if(st)tails(26,10,2.54,true);
        if(st){can(13,15);can(23,15);can(41,15);can(51,15);can(-55,15);can(-55,143);for(let i=0;i<8;i++){axial(31+i*3.65,66,i);axial(31+i*3.65,84,i+1)}for(let i=0;i<4;i++){axial(-58+i*3.65,115,i);discrete(-57+i*6.6,130)}socketStrip(9,65,5);socketStrip(8,93,6)}
        else{can(-54,15);can(-41,15);can(-27,15);can(-51,110);can(52,117);for(let i=0;i<8;i++){axial(-16+i*3.96,17,i);axial(-15+i*3.93,42,i+2)}for(let i=0;i<3;i++){discrete(-60+i*7,42);discrete(27+i*7,16)}socketStrip(-54,28,6);socketStrip(54,68,6);socketStrip(-53,100,5)}
        mark(st?-15:19,L-8,'J1    CONTROL',1.33);
        if(st)mark(26,L-8,'J2    DATA',1.33)
      });
      const y=rear-L-16.2;
      board(0,y,st?117:99,29,st?'20003   /   SPINDLE':'TM100   /   MOTOR SERVO',({discrete,socketStrip,axial,dip,can,mark,identify,connects})=>{
        if(st){
          let l=dip('A1','TPQ2907','Spindle board transistor array.',-32,15.2,14);
          let m=dip('A2','LM358','Dual amplifier in the spindle control circuit.',-14,15.2,8);
          let r=dip('A3','ULN2074B','Winding driver on the separate spindle board.',6,15.2,16);
          connects(l.R,m.L,4);connects(m.R,r.L,4);can(37,13);can(46,13);axial(-46,14,2);axial(-50,14,3);
          for(let d of [0,1])box(22,y-3+d*7,bottom-1.6,13,4,3.15,ivory);
          mark(22,24,'R18   R19');
        }else{
          dip('U1','LM2917N','Frequency to voltage converter for the motor speed servo.',-23,15.2,14);
          can(-36,14);can(11,14);can(28,16);axial(18,16,2);axial(21.54,16,3);socketStrip(39,7,4);discrete(39,16);identify(39,16,"Q2A · 2N4124","Small-signal transistor on the separate speed servo board.",6);
          box(-6,y,bottom-1.35,12.1,17,1.26,0x829193,1);
          box(-6,y+2,bottom-3.13,9.48,10.28,3.5,mold);
          drum(-6,y-5.8,bottom-2.62,1.9,1.26,tin);
          for(let i=-1;i<=1;i++)box(-6+i*2.54,y+9.4,bottom-1.39,.68,5.6,.6,tin,1);
          identify(-6,16,'Q1A · TIP110','Motor power transistor with a separate heat sink.',5);
        }
      });
    }
    if(k===2){
      board(0,rear-40,w,80,'ST3120022A   /    ATA    •    120 GB',({ic,flex,row,can,crystal,tails,connects,pin,pad,mark,identify,block})=>{
        const ctrl=ic('U1','ST|100274360|4490D6FS319058','Main controller on the Seagate PATA example. No independent channel part number is established for this PCB.',5,47,22.8,22.8,44,44,.5);
        const ram=ic('U2','hynix|HY57V161610|DTC-6','2 MiB SDRAM buffer, 1M by 16, TSOP-II. Its 50 pins are spaced at 0.8 mm.',31,47,10.16,20.955,25,0,.8);
        const driver=ic('U3','TI|SH6950 D','Combined spindle and voice-coil driver. Look for its output stage near the spindle contacts.',-23,21.5,14.2,14.2,20,20,.62);
        const aux=ic('U4','12P102|2329','Eight-lead device near the power stage. Marking visible, function unresolved.',-4.1,20.5,5.7,5.1,4,0,1.27);
        let host=tails(18.5,20);
        let h=flex(18,10,18,'HEAD STACK',.84);
        connects(ctrl.R,ram.L,23);connects(ctrl.D,host,18);
        connects(ctrl.U,h,13);connects(driver.R,aux.L,4);
        row(-14.6,40,9);row(-18.51,42,5);row(-4,28,8,1);row(22,29,7,1);
        row(42,38,7);row(-29,36,6,1);
        row(-21,62,5,1);row(41,62,3,1);row(36,16,6);row(-40,33,6);row(-35,32,5);row(-33,8,4,1);row(-13,6,5,1);row(29,14,5);row(1,17,5);
        can(-39,63,2.95);can(-30,63,2.95);crystal(-30,49,'XTAL');
        box(-39,rear-58,bottom-1.2,6.6,7.7,2.2,lip);drum(-39,rear-58,bottom-2.55,3.38,1.41,0x3c3935,0);
        block(-39,22,7.1,8.2);mark(-39,27.8,'L1  100',1.23);
        let phases=[];
        for(let i=0;i<3;i++){let x=-26+i*3;pad(x,7,1.91,2.68);
          box(x,rear-73,bottom-.2,1.84,2.61,.14,gold,1);
          phases.push(pin(x,7,0,1,1.91,2.68,'power'))}
        connects(driver.U,phases,3);
      });
    }
    if(k===4){
      board(0,rear-42,w,84,'IOMEGA    •    ZIP 250    /    ATAPI',({ic,flex,row,can,crystal,tails,connects,mark})=>{
        const ctrl=ic('U1','iomega|BRUNO','Iomega BRUNO on an internal Zip 250 IDE/ATAPI drive. The exact division of functions inside the ASIC is unpublished.',11,48,17,17,25,25,.64);
        const rom=ic('U10','27LV520|90XC','Marking consistent with an Atmel AT27LV520, 64 KiB OTP EPROM. Exact identity and contents unverified.',31,50,5.4,7.3,10,0,.65);
        const u7=ic('U7','TI|LS2247 A2','56 leads in the board photo. Function unknown. The motor driver has not been positively identified.',0,18,10,20.3,28,0,.7);
        const gate=ic('IC','ON|LCX86','14-lead logic device consistent with a quad exclusive-OR gate.',-21,40,5.4,9.3,7,0,1.27);
        ic('U3','ATAPI 250|03852B01-00|51.G','The board label obscures the part. Package and location approximate.',-22,58,14,12,14,14,.77);
        let host=tails(18.5,20),f=flex(-20,10,18,'HEAD FLEX',.87);
        connects(ctrl.R,rom.L,10);connects(ctrl.D,host,15);connects(ctrl.U,u7.R,13);connects(ctrl.L,gate.R,7);
        row(38,38,9);row(-37,39,9);row(11,28,7,1);row(-28,29,6,1);
        row(-11,34,8);row(-13,15,4);row(29,35,5,1);
        can(-39,19);can(-35,67);crystal(32,21,'XTAL')
      });
    }

    if(mo){
      // A paired board example, derived from the documented DEC unit.
      board(0,rear-29,w,58,'RWZ21   /   SCSI CONTROL',({ic,tails,connects,row})=>{
        const cpu=ic('CPU','NEC|µPD70320','V25 controller CPU in the DEC RWZ21 reference.',-31,15,12,12,16,16,.65);
        const rom=ic('ROM','F-EPROM','64 KiB firmware store. Part marking unverified.',-10,15,8.5,15,16,0,.8);
        const mem=ic('RAM','SRAM','32 KiB processor SRAM in the control path.',10,15,8.5,15,16,0,.8);
        const cache=ic('BUF','DRAM','64 KiB parity buffer. Device marking unverified.',31,15,8.5,15,16,0,.8);
        const man=ic('BM','AMD|AM95C96','DEC controller board buffer manager.',-32,38,12,12,16,16,.65);
        const ecc=ic('ECC','AMD|AM95C94','DEC error correction controller.',-10,38,12,12,16,16,.65);
        const scsi=ic('SCSI','SONY|CXD1185AQ','SCSI bus interface in the RWZ21 reference.',11,38,13,13,20,20,.59);
        const di=ic('DI','SONY|CXD8195Q','Controller to drive interface.',32,38,12,12,16,16,.65);
        connects(scsi.D,tails(12,25),14);connects(cpu.R,rom.L,12);connects(mem.R,cache.L,12);connects(man.R,ecc.L,14);connects(ecc.R,scsi.L,14);connects(di.L,scsi.R,14);
        row(-44,11,8);row(43,26,8)
      });
      board(0,rear-90,w,60,'RWZ21   /   SERVO AND SIGNAL',({ic,connects,flex,row})=>{
        let ids=[
         ['MC68HC11','Drive processor'],['CXD1188R','Recording encoder and decoder'],['CXD1189R','Peripheral logic'],['CXD8133R','Laser power control'],
         ['CXA1476R','Data separator'],['DSP56000','Servo digital signal processor'],['CXA1482Q','Servo ADC'],['CXD8132Q','Digital servo']];
        let arr=ids.map(([id,text],i)=>ic('U'+(i+1),id,text+' · DEC reference, illustrative package.',(i%4-1.5)*22.3,i>=4?40:16,13.2,13.2,16,16,.76));
        for(let i=0;i<4;i++){connects(arr[i].D,arr[i+4].U,12);if(i<3)connects(arr[i].R,arr[i+1].L,11)}
        row(-45,20,9);row(44,23,8);flex(0,55,18,'PICKUP',.8,-1)
      })
    }
    if(opt){
      const cd=k===6,cdr=k===7||k===8,dvd=k===9,rw=k>=10;
      let model=cd?'CRD-8402B':cdr?'GCE-8480B':dvd?'GDR-8162B':'GSA-4166B';
      board(0,rear-53,w,106,'LG    /    '+model+'     •     ATAPI',({ic,flex,row,can,crystal,tails,connects,mark,passive})=>{
        const dsp=cd?ic('IC501','SONY|CXD3030R','144-terminal CD signal processor and host interface. Includes 1 Mbit of DRAM, so this board has no separate data buffer.',-9,66,21,21,36,36,.55):
          cdr?ic('IC101','MediaTek|MT1518','CD recording and decoding, write strategy and host control. Package pin count estimated.',-9,66,24.3,24.3,44,44,.5):
          dvd?ic('IC201','Panasonic|MN103S71F','DVD signal processing and interface, with buffer in the DSP path. The SF-HD67 pickup is separate.',-9,66,24.3,24.3,44,44,.5):
          ic('IC201','Panasonic|MN103SA6G','216-terminal main controller with optical DSP and ATAPI interface. Used with an external SDRAM buffer.',-9,66,28.5,28.5,54,54,.5);
        const rf=cd?ic('IC102','SONY|CXA2581N','30-terminal RF amplifier between the optical pickup and the CD DSP.',23,30,7.2,12.7,15,0,.8):
          cdr?ic('IC401','MediaTek|MT1516','Analog front end. The recording laser stage is in the pickup.',23,30,19,19,32,32,.55):
          dvd?ic('IC101','Panasonic|AN22022A','48-terminal DVD/CD RF front end and signal conditioning.',23,30,9,9,12,12,.65):
          ic('IC121','Panasonic|AN22113A','128-terminal analog RF front end. The detector and laser driver reside at the pickup.',23,30,19,19,32,32,.55);
        const power=cd?ic('IC201','Mitsubishi|M63020FP','42-terminal motor and actuator driver.',-43,25,9,20.7,21,0,.93):
          cdr?ic('IC501','ROHM|BD7907FS','54-terminal bridge driver for optical-drive motors and actuators.',-43,25,9,21.6,27,0,.76):
          dvd?ic('IC301','Mitsubishi|M63028FP','42-terminal power driver for the loading, sled, spindle and lens stages.',-43,25,9,20.7,21,0,.93):
          ic('IC301','ROHM|BD7956FS','54-terminal driver for spindle, tray, sled and lens actuators.',-43,25,9,21.6,27,0,.76);
        if(cdr||rw){
          const ram=rw?ic('IC261','ESMT|M12L16161A','16 Mbit external SDRAM, 2 MiB data buffer.',-43,66,10.16,20.95,25,0,.8):
            ic('IC102','SDRAM|2 MiB','External 2 MiB CD recorder buffer. Exact chip marking unresolved.',-43,66,10.16,20.95,25,0,.8);
          connects(dsp.L,ram.R,24);
        } else if(cd){
          const micro=ic('IC401','Mitsubishi|M37903F8CHP','100-lead drive microcontroller. The separate CXD3030R handles signal processing and buffer functions.',-43,66,16.3,16.3,25,25,.61);
          connects(dsp.L,micro.R,22)
        } else{
          row(-47,57,9);row(-43,57,7);row(-39,57,8);mark(-43,76,'R   /   C',1.18)
        }
        if(!cd){
          const rom=rw?ic('IC262','MXIC|MX29LV160BBTC','Parallel NOR firmware storage, TSOP48.',23,66,13.9,14.2,24,0,.55):
            cdr?ic('IC103','ATMEL|AT49F002N','Flash firmware store. The part code and a capacity label in the manual disagree.',23,66,12.6,15,16,0,.8):
            ic('FLASH','SST|39SF020A','256 KiB non-volatile firmware store.',23,66,12.6,15,16,0,.8);
          connects(dsp.R,rom.L,20)
        }
        if(rw){
          ic('IC401','ROHM|BA3259','Voltage regulation. Package representation is approximate.',-59,60,6.26,9.1,5,0,1.52);
          ic('IC271','BD5233','Reset monitor for the control electronics.',45,58,4.7,4.5,2,0,1.5);
        }else if(cdr){
          ic('IC505','NJM3404','Dual analog amplifier.',48,66,5.6,5.4,4,0,1.27);
          ic('IC202','RESET','Reset stage, part marking unresolved.',-57,60,4,4,2,0,1.5);
        }else if(cd)ic('IC601','AUDIO','Audio output stage. Exact marking unresolved.',40,70,6,6,4,0,1.27);
        let host=tails(-10,20),pickup=flex(23,9,rw?45:24,'OPTICAL PICKUP',rw?.5:.8);
        let drive=flex(-22,25,12,'MOTORS',1.05);
        connects(dsp.D,host,18);
        if(rf.U.length)connects(rf.U,pickup,20);
        connects(power.R,drive,7);
        crystal(-8,37,rw?'16.9344':cd?'33.86':cdr?'33.8688':'XTAL');
        connects(dsp.U,rf.D,8);for(let x of [-62,-55]){row(x,13,9);row(x,72,8)}
        row(-47,43,9,1);row(48,22,10);row(43,20,12);
        row(-16,14,9,1);row(11,47,10,1);row(15,84,11,1);
        row(43,73,9);row(50,74,7);row(-30,84,5,1);
        for(let y of [15,30,45,63,82])can(60,y,3.55);
        can(-60,43);can(-42,88);can(-32,89);
      })
    }
  }
  driveBoards();
  finish();parent=R;

  // Rear connector coordinates. Viewed from +Y, increasing X goes to the left.
  const at=edge-.4, centerZ=4.25;
  function label(x,z,width,txt,col='#293137',ink='#e5ded2',y=at+.04,ht=2.35){
    print(x,y,z,width,ht,[txt],col,ink,true)
  }
  function contact(x,y,z,l,p=.64){
    box(x,y,z,p,l,p,0xe5bd67,1);
    box(x,y+l/2+.11,z,p*.73,.24,p*.73,0xffdb94,1)
  }
  function header(x,count,kind,z=centerZ){
    let cols=count/2,a=(cols-1)*2.54+6.7,depth=12.4,isATA=kind==='ATA',height=9.15;
    box(x,at-depth+1,z,a,2.5,height,socket);
    for(let side of [-1,1]){
      box(x+side*(a/2-.62),at-depth/2,z,1.24,depth,height,mold);
      for(let dz of [-1,1])box(x+side*(a/2-1.34),at-depth/2,z+dz*3.66,.35,depth,.46,lip);
      box(x+side*(a/2-1.68),at-depth+.35,z,.88,2.15,height+.55,lip);
    }
    let top=(a-5.1)/2;
    for(let side of [-1,1])box(x+side*(top/2+2.55),at-depth/2,z+height/2-.61,top,depth,1.22,mold);
    box(x,at-depth/2,z-height/2+.61,a,depth,1.22,lip);
    box(x,at-depth+2.18,z+height/2,5.2,4.1,.42,mold);
    for(let i=0;i<cols;i++)for(let row=0;row<2;row++){
      let X=x+(i-(cols-1)/2)*2.54,Z=z+(row?1.27:-1.27),num=i*2+row+1;
      box(X,at-depth+2.31,Z,1.52,.23,1.51,0x303436);
      if(isATA&&num===20)continue;
      contact(X,at-6,Z,8.35);
      // Pins turn down behind the shroud and terminate on solder tails.
      const bend=at-depth-(row?2.45:.72);
      box(X,(at-depth+bend)/2,Z,.6,at-depth-bend+.65,.6,tin,1);
      box(X,bend,(Z+bottom)/2,.6,.6,Z-bottom+.72,tin,1);
      drum(X,bend,bottom-.39,.69,.65,solder,1,false,10,.75);
      box(X,bend,bottom-.87,.53,.53,.66,tin,1);
    }
    box(x,at-1.4,z+height/2+1.05,a,2.8,2.1,lip);
    label(x,z+height/2+1.05,a-.36,
      kind==='ATA'?' 39   •      IDE   /   ATA         1 ':kind==='FDD'?' 33   •    FLOPPY   /   34     1 ':' 49     SCSI   /   50       1 ');
  }
  function power(x,small=false){
    let a=small?13.65:23.8,b=small?5.3:10.1,l=small?10:13,
      pitch=small?2.54:5.08,z=small?2.8:4.08,plastic=small?ivory:0xe9e3ce;
    box(x,at-l+1.12,z-(small?0:.98),a,2.24,b-(small?0:1.96),plastic); if(!small)box(x,at-l+1.12,z+3.99,a-3.78,2.24,2.04,plastic);
    box(x,at-l/2,z-b/2+.56,a,l,1.12,plastic);
    for(let sign of [-1,1]){
      box(x+sign*(a/2-.53),at-l*.5,z-(small?0:.98),1.06,l,b-(small?0:1.96),plastic);
      if(!small)box(x+sign*(a/2-1.32),at-l*.5,z+b/2-1.38,1.04,l,2.73,plastic,0,0,-sign*pi/4);
      else box(x+sign*(a/2-1.38),at-l*.45,z+b/2-.35,2.4,l*.89,.72,plastic);
    }
    if(!small)box(x,at-l*.5,z+b*.5-.52,a-4.18,l,1.04,plastic);
    else box(x,at-4.6,z-b*.5-.33,4.25,2.36,.8,plastic);
    for(let i=0;i<4;i++){
      const X=x+(i-1.5)*pitch;
      if(small)contact(X,at-5.12,z,6.9,.67);
      else {
        drum(X,at-7,z,1.06,9.23,0xe1ddce,1,true,22);
        drum(X,at-2.2,z,1.06,.53,tin,1,true,22,.64);
        drum(X,at-10.69,z,1.7,.45,0xafa998,0,true,18);
      }
      box(X,at-l-.5,(z+bottom)/2,.95,1,z-bottom+.4,solder,1);
      drum(X,at-l-.5,bottom-.31,small?.7:1.17,.71,solder,1,false,16,.77);
    }
    if(!small){ box(x,at-2.2,z+6.05,a-3.9,4.4,2.1,plastic); label(x,z+6.05,a-4.1,'+5    G    G   +12','#ded6c0','#212026',at+.05,2); }
  }

  function auxTail(x,z,row=0){
    const y=rear-1.88-row*2.54;
    box(x,(at-10+y)/2,z,.57,at-10-y+.4,.57,tin,1);
    box(x,y,(z+bottom)/2,.57,.57,z-bottom+.87,tin,1);
    drum(x,y,bottom-.19,.66,.46,solder,1,false,10,.78);
  }
  function jump(x,cols,installed,txt){
    let z=centerZ,a=cols*2.54+2;
    box(x,at-10,z,a,5,7.88,socket);
    for(let i=0;i<cols;i++){
      let X=x+(i-(cols-1)/2)*2.54;
      for(let v of [-1,1]){contact(X,at-4.9,z+v*1.27,7.65);auxTail(X,z+v*1.27,v>0?1:0)}
      if(i===installed){
        box(X,at-4.1,z,2.4,7.6,5.64,0x346799);
        for(let v of [-1,1]){
          box(X,at-.25,z+v*1.27,1.42,.15,1.65,socket);
          box(X,at-.16,z+v*1.27,.68,.1,.76,tin,1);
          box(X,at-1.6,z+v*2.89,2.41,.7,.21,0x467caa);
        }
      }
    }
    box(x,at-6.25,z+4.74,a,12.5,2.1,lip);
    label(x,z+4.74,a,txt);
  }
  function fingers(x,n){
    const l=11.04,a=n*2.54+1.92,j=x-(n-4)*1.27,zc=pcbZ-.79;
    for(let [left,right] of [[x-a/2,j-.58],[j+.58,x+a/2]]){
      box((left+right)/2,at-l/2,zc,right-left,l,1.58,mask);
      box((left+right)/2,at-.18,zc,right-left,.39,1.52,0xc0a270);
    }
    for(let i=0;i<n;i++){
      const X=x+(i-(n-1)/2)*2.54;
      for(let v of [-1,1]){
        box(X,at-5.67,zc+v*.808,1.56,10.22,.055,0xe6b84a,1);
        box(X,at-11.98,zc+v*.812,.48,2.84,.045,0xbd994b,1);
      }
    }
  }
  function audio(x,n){
    let a=n*2.54+3.1,z=centerZ;
    box(x,at-9.78,z,a,4,6.12,ivory);
    for(let v of [-1,1]){
      box(x+v*(a/2-.56),at-5.83,z,1.12,11.67,6.12,ivory);
      box(x,at-5.83,z+v*2.64,a,11.67,.85,ivory);
    }
    for(let i=0;i<n;i++){let px=x+(i-(n-1)/2)*2.54;contact(px,at-4.58,z,6.46);auxTail(px,z)}
    box(x,at-5.6,z+4.74,a,11.2,2.1,lip);
    label(x,z+4.74,a,n===4?'R  G  G  L':'D  G');
  }
  if(floppy){
    header(12,34,'FDD');power(-32,true);jump(-18.5,3,1,'DS 1');
    group.userData.rearLabel='34-pin data • drive select • 4-pin mini power';
  } else if(old){
    if(k===3){fingers(26,10);fingers(-15,17);power(-53);jump(54,4,1,'SELECT')}
    else {fingers(19,17);jump(-18,6,3,'DRIVE SELECT');power(-52)}
    group.userData.rearLabel=k===3?'20 data • 34 control • 4 power':'34 edge contacts • drive select • 4 power';
  } else if(mo){
    header(12,50,'SCSI');power(-36);
    group.userData.rearLabel='50-pin SCSI • 4-pin power';
  } else if(opt){
    header(-10,40,'ATA');power(-55);jump(26,3,0,'CS SL MA');audio(43,4);audio(59,2);
    group.userData.rearLabel='Digital • analog • jumper • 40-position ATAPI • 4 power';
  } else {
    header(18.5,40,'ATA');jump(-16.5,4,0,'2 4 6 8');power(-36.5);
    group.userData.rearLabel='40-position ATA • 8 jumper positions • 4-pin power';
  }
  finish();
  for(let geometry of geometries.values()) geometry.dispose();
}
