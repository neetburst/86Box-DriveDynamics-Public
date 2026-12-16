// Software path for Chromium hosts where WebGL2 is disabled.
function raster(canvas,camera,root){
 const ctx=canvas.getContext('2d'),w=canvas.width,h=canvas.height,frame=ctx.createImageData(w,h),pixels=frame.data,depth=new Float32Array(w*h),mvp=new T.Matrix4(),vp=new T.Matrix4().multiplyMatrices(camera.projectionMatrix,camera.matrixWorldInverse),normal=new T.Matrix3(),temp=v();
 depth.fill(2);
 const to8=n=>Math.round(255*Math.pow(clamp(n,0,1),1/2.2));
 root.traverseVisible(o=>{
 if(!o.isMesh)return;
 const m=o.material,tex=m.map?.image,G=o.geometry,I=G.index,{position:P,normal:N,uv:U,color:C}=G.attributes;
 if(tex&&!tex.cpu)tex.cpu=tex.getContext('2d').getImageData(0,0,tex.width,tex.height).data;
 mvp.multiplyMatrices(vp,o.matrixWorld);normal.getNormalMatrix(o.matrixWorld);
 const iw=tex&&U?new Float32Array(P.count):null,pm=mvp.elements;
 const pos=o.cpuPos??=new Float32Array(P.count*3),lit=o.cpuit??=new Float32Array(P.count);
 const col=[to8(m.color.r),to8(m.color.g),to8(m.color.b)];
 if(C&&!o.cpuColor){let c=o.cpuColor=new Uint8Array(P.count*3);
 for(let i=0;i<P.count;i++){c[3*i]=to8(C.getX(i));c[3*i+1]=to8(C.getY(i));c[3*i+2]=to8(C.getZ(i))}}
 for(let j=0;j<P.count;j++){
 temp.fromBufferAttribute(P,j);if(iw)iw[j]=1/(pm[3]*temp.x+pm[7]*temp.y+pm[11]*temp.z+pm[15]);temp.applyMatrix4(mvp);pos[3*j]=(temp.x+1)*w/2;pos[3*j+1]=(1-temp.y)*h/2;pos[3*j+2]=temp.z;
 if(N){temp.fromBufferAttribute(N,j).applyNormalMatrix(normal);
 const key=abs(-.45*temp.x-.36*temp.y+.79*temp.z);
 lit[j]=.57+.45*key+.21*m.metalness*Math.pow(key,12)}else lit[j]=1
 }
 for(let j=0;j<(I?I.count:P.count);j+=3){
 let i0=I?I.getX(j):j,i1=I?I.getX(j+1):j+1,i2=I?I.getX(j+2):j+2,p=i0*3,q=i1*3,s=i2*3;
 let x=pos[p],y=pos[p+1],z=pos[p+2],x1=pos[q],y1=pos[q+1],z1=pos[q+2],x2=pos[s],y2=pos[s+1],z2=pos[s+2];
 if(z>1||z1>1||z2>1||z< -1||z1< -1||z2< -1)continue;
 let a=x1-x,b=y1-y,c=x2-x,d=y2-y,det=a*d-c*b;
 if(abs(det)<.01)continue;
 let left=Math.max(0,Math.ceil(Math.min(x,x1,x2))),right=Math.min(w-1,Math.floor(Math.max(x,x1,x2))),top=Math.max(0,Math.ceil(Math.min(y,y1,y2))),bottom=Math.min(h-1,Math.floor(Math.max(y,y1,y2)));
 if(left>right||top>bottom)continue;
 let du=d/det,dv=-b/det,duy=-c/det,dvy=a/det;
 let L=lit[i0],dl=lit[i1]-L,el=lit[i2]-L;
 let uvx,uvy,sx,sy,rx,ry;
 if(tex&&U){uvx=U.getX(i0);uvy=U.getY(i0);sx=U.getX(i1)-uvx;sy=U.getY(i1)-uvy;rx=U.getX(i2)-uvx;ry=U.getY(i2)-uvy}
 let pal=o.cpuColor,R=C?pal[p]:col[0],B=C?pal[p+2]:col[2],green=C?pal[p+1]:col[1];
 for(let yy=top;yy<=bottom;yy++){
 let u=du*(left-x)+duy*(yy-y),v=dv*(left-x)+dvy*(yy-y),ix=yy*w+left;
 for(let xx=left;xx<=right;xx++,u+=du,v+=dv,ix++){
 if(u<-.00001||v<-.00001||u+v>1.00001)continue;
 let Z=z+(z1-z)*u+(z2-z)*v;if(Z>=depth[ix])continue;depth[ix]=Z;
 let r=R,g=green,b=B,light=L+dl*u+el*v;
 if(tex&&U){let f=1/((1-u-v)*iw[i0]+u*iw[i1]+v*iw[i2]),bu=u*iw[i1]*f,bv=v*iw[i2]*f;let tx=clamp(Math.floor(tex.width*(uvx+sx*bu+rx*bv)),0,tex.width-1),ty=clamp(Math.floor(tex.height*(1-uvy-sy*bu-ry*bv)),0,tex.height-1),t=(ty*tex.width+tx)*4;r=tex.cpu[t];g=tex.cpu[t+1];b=tex.cpu[t+2]}
 let p=ix*4;pixels[p]=r*light;pixels[p+1]=g*light;pixels[p+2]=b*light;pixels[p+3]=255
 }
 }
 }
 });ctx.putImageData(frame,0,0)
}
