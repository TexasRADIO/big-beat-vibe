// SPDX-License-Identifier: GPL-3.0-only
// node tests/vibe-panel-test.cjs path/to/big-beat.wasm [--capture]
const fs=require('node:fs'),assert=require('node:assert/strict');
let requests=0;
const e=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(process.argv[2])),{env:{
 vibe_host_request:()=>++requests,vibe_host_store:()=>-1
}}).exports;
e.vibe_wasm_init(48000);
const ev=(t,id,d,v=0)=>e.vibe_wasm_event(t,id,d,v,0);
const key=k=>{ev(3,k,1);ev(3,k,0)};
function audio(v=0){
 const channels=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),768);
 channels.fill(v,0,128);e.vibe_wasm_audio(128,1);
 return Math.max(...channels.slice(256,384).map(Math.abs));
}
function draw(name){
 const frame=Buffer.from(new Uint8Array(e.memory.buffer,e.vibe_wasm_draw(),480*320*2));
 if(name&&process.argv.includes('--capture'))fs.writeFileSync(name+'.rgb565',frame);
 return frame.subarray(34*960,284*960);   // the page: its figure, its name and its four values
}
function touch(x,y){ev(16,0,1,y*512+x);ev(16,2,0,y*512+x)}
audio();draw();
for(const [i,n] of ['sound','env','lfo','euclid','fx'].entries()){
 key(10+i);audio();const initial=draw();
 if(i===4)touch(260,167);
 else {ev(4,i===2?2:0,0,32);if(i===3)ev(4,1,0,16);}
 audio();assert(!draw(n).equals(initial),n+' graphic unchanged');console.log('PASS',n);
}
const req=requests;key(5);audio();const empty=draw();assert(requests>req);
assert.equal(audio(.8),0);assert(!empty.equals(draw('input')));
console.log('PASS meter without monitoring');
ev(3,21,1);for(let j=0;j<24;j++)audio(.7*(1-j/24));ev(3,21,0);audio();draw('take');
assert.equal(audio(),0);touch(398,180);assert(audio()>0);
console.log('PASS stopped sample audition');
const helpFrames=new Set();
function help(name){
 audio();draw();key(17);audio();
 const frame=Buffer.from(new Uint8Array(e.memory.buffer,e.vibe_wasm_draw(),480*320*2));
 if(process.argv.includes('--capture'))fs.writeFileSync(name+'.rgb565',frame);
 helpFrames.add(require('node:crypto').createHash('sha256').update(frame).digest('hex'));
 key(16);audio();draw();
}
help('help-input');key(0);help('help-fx');
for(const i of [10,11,12,13,15]){key(i);help('help-'+i)}
key(4);help('help-live');key(17);audio();draw();key(17);audio();draw();key(16);help('help-overview');
assert.equal(helpFrames.size,9);
console.log('PASS nine contextual HOME views');
