// Launch in test mode without opening the default browser.
const {spawn}=require('node:child_process'),path=require('node:path'),assert=require('node:assert/strict');
const exe=process.argv[2] ? path.resolve(process.argv[2]) : path.join(__dirname,'build','DriveAtlas.exe');
const romDir=process.env['86BOX_STORAGE_ROMS'] || path.join(path.dirname(exe),'roms','hdd','st506');
const st225=path.resolve(romDir,'ST225-reconstructed.bin');
assert(require('node:fs').existsSync(st225),
       'The firmware regression needs '+st225+'. Set 86BOX_STORAGE_ROMS to your 86Box roms/hdd/st506 directory.');
const app=spawn(exe,['--test'],{windowsHide:true,env:{...process.env,'86BOX_STORAGE_ROMS':path.dirname(st225)}});
app.once('exit',code=>{if(code)process.exitCode=code});
app.stdout.once('data',async data=>{
 try{
  const url=data.toString().trim(),origin=new URL(url).origin;
  const items=(await (await fetch(url+'inventory')).text()).trim().split('\n').map(l=>l.split(' '));
  console.log('profiles',items.length);
  const defs=['epson-sd800','epson-sd700','seagate-st3120a','seagate-st225'];
  for(let k=0;k<13;k++){
   let profile=items.find(a=>a[2]==defs[k])?.[0]||0;
   let end=k==3?53500:22000;
   let first=-1,last=-1,ready=-1,off=-1,stop=-1,peak=0,steps=0,low=999,high=-1;
   let shifts=0,prev;
   for(let ms=0;ms<end;ms+=120){
    let result=await fetch(url+'run?'+[ms?0:6,k,profile,k==3?1:0,0,4,1,120].join(','),{method:'POST',headers:{Origin:origin}});
    assert.equal(result.status,200);
    let p=new Float32Array(await result.arrayBuffer());
    assert.equal(p.length,121*24+120*48);
    for(let i=0;i<120;i++){
     let r=i*24,flags=p[r+5],rpm=p[r+1],rad=p[r+2];
     assert.equal(p[r+23],ms+i);
     if(ready<0 && (flags&(k==3?128:2)))ready=ms+i;
     if(off<0 && !(flags&1))off=ms+i;
     if(off>=0 && !rpm && stop<0)stop=ms+i;
     if(k==3&&off<0){assert.equal(p[r+13],2);assert.equal(p[r+12],0)}
     peak=Math.max(peak,rpm);steps=Math.max(steps,p[r+11]);low=Math.min(low,rad);high=Math.max(high,rad);
    }
    if(stop>=0)break;
   }
   console.log(k,Math.round(peak),ready,off,stop,steps,low.toFixed(1),high.toFixed(1));
   if(k===3){assert.equal(steps,2662);assert.equal(ready,17596);assert.equal(off,19796);assert.equal(stop,51253)}
   if(!(peak>0&&ready>=0&&off>ready&&stop>off&&high-low>1))process.exitCode=1;
   if(k===2||k===3){
    for(const fmt of k===2?[2]:[1,2]){
     for(const [record,ma,offset,ok] of [[1,35,0,1],[0,35,145,0],[0,35,0,1],[1,4,0,0],[0,35,0,0]]){
      const request=[fmt,record,ma,600,offset,0,0].join(',');
      const response=await fetch(url+'scope?'+request,{method:'POST',headers:{Origin:origin}});
      assert.equal(response.status,200);
      const a=new Float32Array(await response.arrayBuffer());
      assert.equal(a.length,12+2*768);assert.equal(a[0],ok);
      assert(a.every(Number.isFinite));
      if(ok)assert(a[1]===a[2]&&a[1]>1000);
     }
    }
   }
  }
 }catch(e){console.error(e);process.exitCode=1}finally{app.kill()}
});
