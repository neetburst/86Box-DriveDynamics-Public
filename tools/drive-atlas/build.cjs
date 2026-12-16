// SPDX-License-Identifier: GPL-2.0-or-later
const fs=require('node:fs'),path=require('node:path');
const output=path.resolve(process.argv[2]||'index.html');
process.chdir(__dirname);
const read=name=>fs.readFileSync(name,'utf8');
const addon=name=>'const '+name+'=(()=>{'+read('vendor/'+name+'.js').replace(/import\s*\{([\s\S]*?)\}\s*from 'three';/,'const {$1}=T;').replace(/export\s*\{[\s\S]*$/,'return '+name+';')+'})();';
const js=['(()=>{"use strict";/*'+read('vendor/LICENSE')+'*/',
 'const T=(()=>{const exports={};',read('vendor/three.cjs'),'return exports})();',
 addon('RoundedBoxGeometry'),addon('RoomEnvironment'),
 "const $=s=>document.getElementById(s);",
 ...['engine','devices','chassis','removable','electronics','raster','bearing','hardware','labels','live','flux','viewer','exporter'].map(f=>read('scene/'+f+'.js').replace('export function electronics','function electronics')),
 '})();'].join('\n');
new Function(js);
fs.writeFileSync(output,read('scene/template.html').replace('/*STYLE*/',()=>read('scene/live.css')).replace('/*BUNDLE*/',()=>js.replace(/<\/script/gi,'<\\/script')));
