// SPDX-License-Identifier: GPL-3.0-only
// node tests/vibe-stage-test.cjs big-beat.wasm [--capture]
const assert=require('node:assert/strict'),fs=require('node:fs');
const mod=new WebAssembly.Module(fs.readFileSync(process.argv[2]));
function rig(){
 const e=new WebAssembly.Instance(mod,{env:{vibe_host_request:()=>0,vibe_host_store:()=>-1}}).exports;
 e.vibe_wasm_init(48000);
 const ev=(t,i,d,v=0,p=0)=>e.vibe_wasm_event(t,i,d,v,p);
 const key=i=>{ev(3,i,1);ev(3,i,0)};
 const touch=(id,x=0,y=0,p=0)=>ev(19,id,id<2?1:0,y*4096+x,p);
 const tap=(x,y)=>{touch(0,x,y);touch(2,x,y)};
 function block(incoming=false){
   const io=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),768);
   if(incoming) for(let i=0;i<128;i++)io[i]=incoming(i);
   e.vibe_wasm_audio(128,+!!incoming);
   return [...io.slice(256,384),...io.slice(512,640)];
 }
 function frame(name){
   const at=e.vibe_wasm_stage_draw();assert(at);
   const b=Buffer.from(new Uint8Array(e.memory.buffer,at,1280*720*2));
   if(name&&process.argv.includes('--capture'))fs.writeFileSync(name+'.rgb565',b);
   return b;
 }
 block();e.vibe_wasm_draw();
 return {e,ev,key,touch,tap,block,frame};
}
const peak=a=>Math.max(...a.map(Math.abs));
const a=rig(),b=rig();
a.frame('steps');
a.key(23);b.key(23);
for(let i=0;i<100;i++)assert.deepEqual(a.block(),b.block());
for(let n=0;n<16;n++){
 a.touch(0,43+n*78,650);
 let different=false;
 for(let i=0;i<180;i++){
   const x=a.block(),y=b.block();assert(x.every(Number.isFinite));
   different ||= x.some((s,k)=>s!==y[k]);
   if(n===15 && i>=4)assert(peak(x)<.0001);
 }
 assert(different,'no effect '+n);
 a.touch(n===15?9:2);a.block();b.block();
 for(let i=0;i<10;i++)assert.deepEqual(a.block(),b.block());
}
console.log('PASS 16 momentary actions change output and return sample-exact after 128 frames, including Stage hide');
a.key(15);a.key(4);a.ev(1,15,1,1);a.block();b.block();
a.touch(0,45,650,1);a.touch(2,0,0,1);
for(let i=0;i<12;i++){const x=a.block();b.block();if(i>=4)assert(peak(x)<.0001)}
a.key(1);a.ev(1,15,0);a.block();b.block();assert.deepEqual(a.block(),b.block());
console.log('PASS physical pad ownership survives second pointer and mode switch');
const c=rig();
const f=c.frame();c.tap(242,118);c.block();assert(!f.equals(c.frame()));
c.tap(530,42);c.block();const mix=c.frame();
c.touch(0,224,126);c.touch(1,440,126);c.touch(2);c.block();assert(!mix.equals(c.frame('mix')));
c.tap(742,42);c.block();const empty=c.frame();
c.key(14);c.block();c.key(5);c.block();c.ev(3,21,1);
for(let k=0;k<300;k++)c.block(i=>.7*Math.sin((i+k*128)*.04)*Math.exp(-(k%100)/30));
c.ev(3,21,0);c.block();
for(let n=0;n<32;n++)c.frame();
const wave=c.frame();assert(!wave.equals(empty));
c.tap(422,322);c.block();assert(!wave.equals(c.frame('wave')));
c.tap(1120,141);c.block();assert(wave.equals(c.frame()));
console.log('PASS step, mixer drag, synthetic recording, progressive waveform, range and reset');
const d=rig(),dry=rig();
d.key(15);d.key(4);d.key(23);dry.key(23);
for(let i=0;i<40;i++)assert.deepEqual(d.block(),dry.block());
d.ev(16,0,1,198*512+420);
for(let i=0;i<16;i++){const x=d.block();dry.block();if(i>=5)assert(peak(x)<.0001)}
d.ev(16,2,0,0);d.block();dry.block();assert.deepEqual(d.block(),dry.block());
console.log('PASS device touch CUT and release outside');
function audition(warm,trim){
 const q=rig();q.key(14);q.block();q.key(5);q.block();q.ev(3,21,1);
 for(let i=0;i<24;i++)q.block(j=>i<12?.6:-.45);
 q.ev(3,21,0);q.block();
 if(warm)for(let i=0;i<32;i++)q.e.vibe_wasm_draw();
 q.tap(742,42);if(trim)q.tap(665,322);q.block();q.tap(298,138);
 return q.block();
}
const cold=audition(false,false);
assert(peak(cold)>0);assert.deepEqual(cold,audition(true,false));assert.notDeepEqual(cold,audition(true,true));
console.log('PASS warm and cold sampler match, range changes audio');
