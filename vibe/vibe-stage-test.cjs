// SPDX-License-Identifier: GPL-3.0-only
// node tests/vibe-stage-test.cjs big-beat.wasm [--capture]
const assert=require('node:assert/strict'),fs=require('node:fs');
const mod=new WebAssembly.Module(fs.readFileSync(process.argv[2]));
function rig(hz=48000){
 const e=new WebAssembly.Instance(mod,{env:{vibe_host_request:()=>0,vibe_host_store:()=>-1}}).exports;
 e.vibe_wasm_init(hz);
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


// Hit the painted fader, including the outermost pixels of its handle.
// A level with endpoints 0 and 100 reads back the blend directly.
function sceneRig(){
 const h=rig(),e=h.e,index=e.vibe_wasm_param_count()-26;
 h.tap(528,585);h.block();h.tap(300,150);h.block();
 e.vibe_wasm_param_set(index,100);
 for(let i=0;i<24;i++){h.block();e.vibe_wasm_draw()}
 h.tap(800,150);h.block();
 const read=()=>{h.block();e.vibe_wasm_draw();return e.vibe_wasm_param_value(index)};
 return {...h,read};
}
{
 const h=sceneRig(),bad=[];
 for(let at=0;at<=100;at++){
  h.ev(6,1,0,at/100);assert.equal(h.read(),at);
  const f=h.frame(),x=192+Math.floor(960*at/100);
  const px=n=>f.readUInt16LE((280*1280+n)*2);
  assert.notEqual(px(x),px(x-4),'handle missing at '+at);
  h.tap(x,280);if(h.read()!==at)bad.push(at);
 }
 assert.deepEqual(bad,[],'touching the painted handle moved the mix');
 console.log('PASS 101 pedal positions survive touching the Stage handle');
}
for(const x of [190,192,1151,1152,1153]){
 const h=sceneRig();h.tap(672,294);assert.equal(h.read(),50);
 h.tap(x,294);assert.equal(h.read(),x<672?0:100,'scene handle edge '+x);
 console.log('PASS scene handle edge',x);
}
for(const action of ['fade','keep','new finger']){
 const h=sceneRig();h.touch(0,672,294,1);assert.equal(h.read(),50);
 if(action==='new finger')h.touch(0,432,294,2);
 else h.tap(300,action==='fade'?410:150);
 h.block();h.touch(1,960,294,1);h.touch(2,960,294,1);
 for(let i=0;i<210;i++)h.block();
 assert.equal(h.read(),action==='fade'?0:action==='keep'?50:25,'old drag displaced '+action);
 console.log('PASS scene drag releases to',action);
}

// A held fader belongs to the sound the player touched, even when the slot
// stays selected. A new touch may edit the replacement after a redraw.
for(const via of ['preset','take'])for(const split of [false,true]){
 const {e,tap,touch,block,frame,key,ev}=rig();
 const base=e.vibe_wasm_param_count()-26;
 const val=i=>e.vibe_wasm_param_value(base+i);
 const tick=()=>{block();e.vibe_wasm_draw();frame()};
 tap(577,30);tick();tap(577,30);tick();
 touch(0,756,144,0);touch(0,756,236,1);touch(0,756,328,2);tick();
 assert.equal(val(0),64);assert.equal(val(1),64);
 if(via==='take'){key(19);tick()}
 ev(4,5,0,1);
 if(via==='take'){tick();assert.equal(val(1),64);key(24)}
 if(split){tick();assert.equal(val(0),0);assert.equal(val(1),0)}
 for(let i=0;i<3;i++)touch(1,1136,144+i*92,i);
 tick();
 assert.equal(val(0),0,'stale Body move after '+via+' split='+split);
 assert.equal(val(1),0,'stale Wire move after '+via+' split='+split);
 assert.equal(val(25),127,'shared Space fader should continue');
 for(let i=0;i<3;i++)touch(2,1136,144+i*92,i);
 tap(1136,144);tick();assert.equal(val(0),127);
 console.log('PASS held Body and Wire on engine replacement, shared Space and fresh touch',via,split);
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
// The shortest trim is 8/1024 of a take. On a short recording that
// leaves too few frames to slice. An unavailable pad must be silent
// without interrupting the original strike or choking another voice.
function tinySlice(hit,blocks=15,index=0){
 const r=rig();
 r.key(14);r.block();r.key(5);r.block();r.ev(3,21,1);
 for(let i=0;i<blocks;i++)r.block(j=>Math.cos((i*128+j)*.11)*.6);
 r.ev(3,21,0);r.block();
 r.tap(742,42);r.block();r.frame();
 const strip=()=>r.frame().subarray(512*2560,556*2560);
 const pads=strip();
 r.tap(298,138);r.block();
 r.touch(0,1000,322,1);r.touch(1,192,322,1);r.touch(2,192,322,1);
 r.block();r.frame();
 if(hit)r.tap(240+index*120,526);
 const out=r.block();
 if(hit&&blocks===16)assert(peak(out)>.001,"minimum slice silent "+index);
 const row=frame=>Buffer.concat(Array.from({length:44},(_,i)=>frame.subarray(i*2560+384,i*2560+2304)));
 assert.equal(row(pads).equals(row(strip())),blocks>=16,'slice row disagrees with minimum range');
 r.tap(970,138);r.block();
 assert(row(pads).equals(row(strip())),'reset did not restore the eight pads');
 return out;
}
const untouched=tinySlice(false);
assert(peak(untouched)>.001,'reference take silent');
assert(tinySlice(true).every((v,i)=>v===untouched[i]),'unavailable slice interrupted the ringing sample');
for(let i=0;i<8;i++)assert.notDeepEqual(tinySlice(true,16,i),tinySlice(false,16),'16 remaining frames must still slice '+i);
console.log('PASS Stage guards a too-short slice without silencing the prior hit');

// A second finger opens MIX during a running trim. Its old handle
// must stay released on return while the permanent side fader still works.
function changePage(stale,moveSide){
 const r=rig();
 r.key(14);r.block();r.key(5);r.block();r.ev(3,21,1);
 for(let i=0;i<36;i++)r.block(j=>Math.cos(j*.11)*.6);
 r.ev(3,21,0);r.block();r.key(23);r.block();
 r.tap(742,42);r.block();r.frame();
 r.ev(17,0,1,.5);r.block();
 r.touch(0,300,322,1);r.touch(0,70,132,2);r.block();
 r.tap(570,42);r.block();r.frame();
 if(moveSide)r.touch(1,130,132,2);
 r.tap(742,42);r.block();r.frame();
 if(stale)r.touch(1,510,322,1);
 r.touch(2,510,322,1);r.touch(2,130,132,2);r.block();
 return r.frame();
}
const referenceMix=changePage(false,true);
assert(referenceMix.equals(changePage(true,true)),'stale trim followed player through MIX');
assert(!referenceMix.equals(changePage(false,false)),'side mixer released on tab change');
console.log('PASS running Sample to Mix round trip drops old trim and retains side fader');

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

// A second hand must not change the amount of the first effect.
function liveRig(){
 const r=rig();r.key(15);r.block();r.key(4);r.key(23);
 for(let n=0;n<24;n++)r.block();
 return r;
}
function compareDepth(label,subject,reference,gain){
 let peak=0,err=0;
 for(let i=0;i<32;i++){
  const x=subject.block(),y=reference.block();
  if(i<4)continue;
  for(let j=0;j<x.length;j++){
   peak=Math.max(peak,Math.abs(y[j]));
   err=Math.max(err,Math.abs(x[j]-y[j]*gain));
  }
 }
 assert(peak>.0001,label+' needs non-silent reference');
 assert(err<.00001,label+' error '+err);
 console.log('PASS',label);
}
{
 const x=liveRig(),y=liveRig();
 x.touch(0,43+15*78,688,1);
 x.touch(1,43+15*78,689,1);
 compareDepth('one pixel of jitter preserves full CUT',x,y,0);
 x.touch(1,43+15*78,713,1);
 compareDepth('drag from low landing reaches half CUT',x,y,64/127);
 x.touch(1,43+15*78,688,1);
 compareDepth('return to landing restores full CUT',x,y,0);
}
{
 const x=liveRig(),y=liveRig();
 x.ev(1,15,1,.5); // CUT at 64/127
 x.touch(0,43+12*78,650,1);y.touch(0,43+12*78,650,1);
 compareDepth('half CUT under full Stage DARK',x,y,63/127);
 x.ev(5,0,1,0,0xa0|(51<<8)|(32<<16));
 compareDepth('poly pressure only affects its pad',x,y,95/127);
 x.touch(2,0,0,1);y.touch(2,0,0,1);
 compareDepth('lifting Stage leaves pad pressure intact',x,y,95/127);
 x.touch(0,43+15*78,650,2);
 compareDepth('stronger touch takes over the same CUT',x,y,0);
 x.touch(2,0,0,2);
 compareDepth('release restores the lighter owner',x,y,95/127);
 x.ev(1,15,0);
 compareDepth('dry after last release',x,y,1);
}
{
 const x=liveRig(),y=liveRig();
 for(const r of [x,y]){r.touch(0,43+12*78,650,1);r.touch(1,43+12*78,679,1)}
 x.touch(0,43+15*78,650,2);x.touch(1,43+15*78,675,2);
 compareDepth('two Stage fingers retain different depths',x,y,64/127);
 x.touch(2,0,0,2);
 compareDepth('stage release leaves DARK intact',x,y,1);
}
{
 const x=liveRig(),y=liveRig();
 for(const r of [x,y])r.ev(1,6,1,.25);
 x.ev(1,5,1,1);x.ev(5,0,1,0,0xa0|(41<<8));
 compareDepth('zero-pressure SKIP leaves PUSH at its own depth',x,y,1);
}
{
 const x=liveRig(),y=liveRig();
 for(const r of [x,y])r.ev(1,3,1,1);
 for(let i=0;i<27;i++){x.block();y.block()}
 x.ev(1,0,1,.25);
 compareDepth('slower held repeat does not restart fast slice',x,y,1);
 x.ev(1,0,0);
 compareDepth('fast repeat keeps its phase on release of slower pad',x,y,1);
}
{
 const r=liveRig();
 r.ev(1,15,1,.5);r.touch(0,43+12*78,650,2);r.block();
 function bars(pad){
  const big=r.frame(),small=Buffer.from(new Uint8Array(r.e.memory.buffer,r.e.vibe_wasm_draw(),480*320*2));
  function width(buf,stride,x,y,n){
   const start=2*(stride*y+x),ink=buf.readUInt16LE(start);
   let i=0;while(i<n&&buf.readUInt16LE(start+2*i)===ink)i++;
   return i;
  }
  assert.equal(width(big,1280,20+78*12,692,66),66);
  assert.equal(width(big,1280,20+78*15,692,66),Math.floor(66*pad/127));
  assert.equal(width(small,480,9,209,106),106);
  assert.equal(width(small,480,9+117*3,209,106),Math.floor(106*pad/127));
 }
 bars(64);r.ev(5,0,1,0,0xd0|(32<<8));r.block();bars(32);
 console.log('PASS both displays track independent pressure through channel aftertouch');
}

// The host can expose fewer outputs while the mixer stays open.
{
 const h=rig(),e=h.e, mem=new DataView(e.memory.buffer);
 const count=n=>mem.setInt32(e.vibe_wasm_ports()+8,n,true);
 const phones=on=>mem.setInt32(e.vibe_wasm_outputs()+4,+on,true);
 function region(frame,x,y,w,height){
   const rows=[];
   for(let i=y;i<y+height;i++)rows.push(frame.subarray((i*1280+x)*2,(i*1280+x+w)*2));
   return Buffer.concat(rows);
 }
 const label=(frame,j)=>region(frame,142,103+42*j,38,20);
 const strip=frame=>region(frame,200,70,990,28);
 h.key(5);h.block();h.key(4);h.block();
 h.tap(530,42);h.block();count(16);phones(true);
 const full=h.frame('mix-outs');
 const numbers=Array.from({length:11},(_,j)=>label(full,j));
 assert.equal(new Set(numbers.map(v=>v.toString('hex'))).size,11);
 for(const n of [5,8,12,15,16,6,4,2]){
   count(n);
   const frame=h.frame();
   for(let j=0;j<11;j++){
     const r=label(frame,j);
     if(j+5<=n)assert.deepEqual(r,numbers[j]);
     else assert(r.every((v,i)=>v===r[i%2]),'nonexistent bus '+(j+5));
   }
   assert.deepEqual(region(frame,192,100,1072,462),region(full,192,100,1072,462));
 }
 const modes=new Set();
 for(let i=0;i<=4;i++){
    if(i){h.ev(4,3,0,1);h.block()}
    count(16);phones(true);
    const a=strip(h.frame());
    modes.add(a.toString('hex'));
    count(2);
    assert.equal(a.equals(strip(h.frame())),i!==1);
    count(16);phones(false);
    assert(!a.equals(strip(h.frame())));
 }
 assert.equal(modes.size,5);
 console.log('PASS Stage MIX follows exposed drum buses, clock destinations and cue availability');
}

// Moving past an end stop and back to the landing point must leave the
// mix unchanged. Compare the visible fader to an absolute SDK fader.
{
 const r=rig(),ref=rig();
 for(const t of [r,ref]){t.tap(530,42);t.block()}
 function check(level,label){
   ref.ev(17,0,1,level/127);ref.block();r.block();
   const row=t=>t.frame().subarray(1280*100*2,1280*142*2);
   assert(row(r).equals(row(ref)),label+' expected '+level);
 }
 for(const [x,end,start,limit] of [[280,1152,100,127],[999,202,21,0],[84,420,98,127],[156,0,15,0]]){
   r.ev(17,0,1,start/127);
   r.touch(0,x,130,3);r.touch(1,end,130,3);
   check(limit,'reach end');
   r.touch(1,x,130,3);r.touch(2,x,130,3);
   check(start,'return to origin from '+end);
 }
 // A wheel turn interleaved with two fingers on one drum must survive.
 r.ev(17,0,1,60/127);
 r.touch(0,300,130,1);r.touch(1,380,130,1);
 r.touch(0,500,130,2);r.touch(1,656,130,2);
 r.ev(19,3,0,5);
 check(95,'two fingers plus wheel');
 r.touch(1,300,130,1);r.touch(2,300,130,1);
 check(85,'only second finger and wheel');
 r.touch(2,656,130,2);
 // Reuse finger 2. Lose its first move to a full queue, then retry.
 r.touch(0,500,130,2);
 r.block(); // Drain the selection so the queue takes an even number of opposite wheel ticks.
 for(let i=0;i<300;i++)r.ev(19,3,0,i%2?-1:1);
 r.touch(1,580,130,2);check(85,'overflow');
 r.touch(1,580,130,2);check(95,'first accepted move starts a new gesture');
 r.touch(2,580,130,2);
 console.log('PASS both Stage faders return to their starting level after either end stop');
}
{
 const {e,tap,touch,block,frame,key,ev}=rig();
 const base=e.vibe_wasm_param_count()-26;
 const val=i=>e.vibe_wasm_param_value(base+i);
 const tick=()=>{block();e.vibe_wasm_draw();frame()};
 tap(577,30);tick();tap(577,30);tick();frame('stage-layers');
 for(const [row,index] of [0,1,25,22,23].entries()){
   tap(376+(row+1)*152,144+92*row);tick();
   assert.equal(val(index),Math.round((row+1)*127/5));
 }
 touch(0,756,144);tick();assert.equal(val(0),64);
 touch(0,30,147,1);touch(2,30,147,1);tick();
 touch(1,1136,144);touch(2,1136,144);tick();
 assert.equal(val(0),64);assert.equal(val(2),0);
 tap(1136,144);tick();assert.equal(val(2),127);
 key(10);key(10);tick();ev(4,0,0,-7);tick();assert.equal(val(2),120);
 touch(0,376,236);touch(0,577,30,1);touch(2,577,30,1);tick();
 touch(1,1136,236);touch(2,1136,236);tick();
 assert.equal(val(3),0);assert.equal(val(24),0);
 console.log('PASS Stage layers, Space, drum selection, panel edit and tab cancellation');
}
{
 const {e,ev,tap,touch,block,frame}=rig();
 const base=e.vibe_wasm_param_count()-26;
 const val=i=>e.vibe_wasm_param_value(base+i);
 const tick=()=>{block();e.vibe_wasm_draw();frame()};
 tap(577,30);tick();tap(577,30);tick();
 touch(0,756,144);touch(0,756,328,2);tick();
 // A second finger selects the snare and the first moves before audio consumes the selection.
 touch(0,30,147,1);touch(2,30,147,1);
 touch(1,1136,144);touch(1,1136,328,2);tick();
 assert.equal(val(0),64,'selector queued before old drum move');
 assert.equal(val(2),0,'old move cannot edit new drum');
 assert.equal(val(25),127,'room is shared across drum selections');
 touch(2,1136,144);touch(2,1136,328,2);
 touch(0,756,236);tick();
 ev(10,base-1,1,1);tick();ev(10,base-1,1,2);tick();
 touch(1,1136,236);touch(2,1136,236);tick();
 assert.equal(val(3),64,'host round trip must not revive a held Wire edit');
 tap(1136,236);tick();assert.equal(val(3),127);
 console.log('PASS same-block selection, shared room, host round trip and fresh touch');
}

// Compare Stage disappearance and explicit releases with nine simultaneous
// owners. Keep a physical pressure pad down across the transition. No draw
// callback should be needed to silence lost fingers or to start a new roll.
function interrupted(mode){
 const q=rig();q.key(15);q.block();q.key(4);q.key(23);
 const frames=[],run=n=>{
  for(let k=0;k<n;k++){
   const b=q.block();assert(b.every(Number.isFinite));
   frames.push(Buffer.from(Float32Array.from(b).buffer));
  }
 };
 run(60);
 for(let i=0;i<16;i++){
  if(mode!=='noPad')q.ev(1,i,1,.4);
  q.tap(700,582);
  for(let p=1;p<=7;p++)q.touch(0,222+90*((p+i)%11),110+28*p,p);
  q.touch(0,43+i*78,650,8);
  q.touch(0,43+((i+3)%16)*78,650,9);
  run(38);
  q.key(19);q.key(17); // menu and help over the live surface
  if(mode==='hide')q.touch(9);
  if(mode!=='hide' && mode!=='held' && mode!=='stop')for(let p=9;p>0;p--)q.touch(2,0,0,p);
  if(mode==='stop'||mode==='upStop'){
   if(mode==='upStop')q.ev(1,i,0);
   q.key(22);run(2);q.key(23);
  }
  run(56);
  q.ev(1,i,0);q.key(17);q.key(19);
  run(8);
  q.key(22);run(2);q.key(23);run(4);
  q.key(15);run(1);q.key(4);
 }
 return Buffer.concat(frames);
}
const released=interrupted('release');assert(!released.equals(interrupted('noPad')),'physical pad depth was never audible');
assert(!released.equals(interrupted('held')),'negative control missed sustained rolls and effects');
assert(released.equals(interrupted('hide')),'hiding Stage differs from releasing all nine fingers');
console.log('PASS 16 effects plus seven rolls recover behind MENU and HOME without repaint');
assert(interrupted('stop').equals(interrupted('upStop')),'STOP left a roll or live effect behind');
console.log('PASS STOP inside help matches explicit release on both surfaces before restart');

// A full scene fade takes one beat. Velocity of the blend follows tempo;
// a tempo change cannot reprice frames already played.
for(const hz of [44100,48000,96000])for(const ramp of [false,true]){
 const h=rig(hz),e=h.e,t=new DataView(e.memory.buffer,e.vibe_wasm_transport(),64);
 const index=e.vibe_wasm_param_count()-26;
 const level=()=>e.vibe_wasm_param_value(index);
 t.setInt32(0,1,true); t.setFloat32(8,120,true);
 h.tap(528,585);h.block();h.tap(300,150);h.block();
 e.vibe_wasm_param_set(index,100);for(let i=0;i<24;i++){h.block();e.vibe_wasm_draw()}h.tap(800,150);h.block();
 assert.equal(level(),100);
 h.tap(300,400);
 let progress=0;
 function play(n,bpm){
   t.setFloat32(8,bpm,true);
   while(n>0){
     const len=Math.min(n,128);n-=len;
     e.vibe_wasm_audio(len,0);progress+=len*bpm/(60*hz);
   }
   const want=Math.max(0,100-Math.floor(progress*100+1e-8));
   e.vibe_wasm_draw();assert.equal(level(),want,'fade '+hz+' ramp '+ramp+' at '+progress);
 }
 if(ramp){play(Math.floor(hz*60/40*.0099),40);play(Math.ceil(hz*60/240*.0105),240)}
 else {const end=Math.ceil(hz*60/133);play(end-1,133);play(1,133)}
 h.tap(672,294);h.block();e.vibe_wasm_draw();assert.equal(level(),50);
 for(let i=0;i<400;i++)h.block();
 e.vibe_wasm_draw();assert.equal(level(),50,'manual blend interrupts fade');
 console.log('PASS scene tempo',hz,ramp);
}

// Start on each painted pixel of an end stop, then pull into the travel.
for(const [row,index] of [0,1,25,22,23].entries()){
 const h=rig(),e=h.e,at=e.vibe_wasm_param_count()-26+index,y=144+92*row;
 const tick=()=>{h.block();e.vibe_wasm_draw();h.frame()};
 h.tap(577,30);tick();h.tap(577,30);tick();
 for(const end of [376,1136])for(const dx of [-2,-1,0,1]){
  h.tap(end,y);tick();
  const before=end===376?0:127;
  assert.equal(e.vibe_wasm_param_value(at),before);
  h.touch(0,end+dx,y);tick();assert.equal(e.vibe_wasm_param_value(at),before);
  h.touch(1,756,y);h.touch(2,756,y);tick();
  assert.equal(e.vibe_wasm_param_value(at),64,'Stage layer row '+row+' x '+(end+dx));
 }
 console.log('PASS both ends of Stage layer slider',row);
}
{
 const h=rig();h.tap(577,30);h.block();
 for(const end of [192,1152])for(const dx of [-2,-1,0]){
  h.ev(17,0,1,end===192?0:1);h.block();
  const row=()=>h.frame().subarray(1280*100*2,1280*142*2);
  h.touch(0,end+dx,118);h.block();const before=row();
  h.touch(1,672,118);h.touch(2,672,118);h.block();
  assert(!before.equals(row()),'Stage MIX x '+(end+dx));
 }
 console.log('PASS full width of both MIX stops');
}
// A second finger changes pages. Only the side mixer stays on the glass.
for(const [name,x,y] of [['Steps',427,30],['Sample',727,30],['Layers',577,30],['Automation',235,586],['Chain',396,586],['Scenes',542,586],['Rolls',710,586],['Copy',875,586]]){
 const h=rig();h.tap(577,30);h.block();
 const strip=j=>h.frame().subarray((1280*(128+42*j)+16)*2,(1280*(128+42*j)+184)*2);
 h.ev(17,0,1,.35);h.ev(17,1,1,.35);h.block();
 h.touch(0,440,118,1);h.touch(0,30,172,2);h.block();
 h.tap(x,y);h.block();const a=strip(0),b=strip(1);
 h.touch(1,940,118,1);h.touch(1,126,172,2);h.block();
 assert(a.equals(strip(0)),name+' hidden fader moved');
 assert(!b.equals(strip(1)),name+' side fader lost');
 h.touch(9);h.block();const released=strip(1);
 h.touch(1,30,172,2);h.block();assert(released.equals(strip(1)),name+' stale finger after hide');
 console.log('PASS MIX to '+name+' retains only the visible fader');
}


// Touching any pixel of a painted trim handle must not edit the take.
// Use non-integral pixel boundaries and two independent pointers.
function handleProbe(delta,pixel){
 const h=rig();
 h.key(14);h.block();h.key(5);h.block();h.ev(3,21,1);
 for(let k=0;k<120;k++)h.block(i=>.6*Math.cos((k*128+i)*.17));
 h.ev(3,21,0);h.block();h.tap(742,42);h.block();
 for(let i=0;i<31;i++)h.frame();
 h.tap(422,322);h.tap(964,322);h.block();
 const original=h.frame();
 const left=192+Math.floor(Math.floor(230*1024/960)*960/1024)+pixel;
 const right=189+Math.floor(Math.floor(772*1024/960)*960/1024)+pixel;
 if(pixel>=0){h.touch(0,left,322,1);h.touch(0,right,322,2)}h.block();
 assert(h.frame().equals(original),'grabbing the trim tabs changed the cut at pixel '+pixel);
 h.touch(1,left+delta,322,1);h.touch(1,right-delta,322,2);h.block();
 if(delta)assert(!h.frame().equals(original),'drag ignored');
 h.touch(1,left,322,1);h.touch(1,right,322,2);h.block();
 h.touch(2,0,0,1);h.touch(2,0,0,2);
 assert(h.frame().equals(original),'dragging back did not restore trim');
 h.tap(298,138);
 const audio=Array.from({length:96},()=>h.block()).flat();
 assert(peak(audio)>.001);
 return audio;
}
const noGrab=handleProbe(0,-1);
for(let i=0;i<3;i++)assert.deepEqual(handleProbe(53,i),noGrab,'changed audition after returning to the grab point');
console.log('PASS both trim handles retain the exact cut through all three grab pixels and a return drag');

// A second hand takes over a fader. Lifting it must not revive the first.
for(const split of [false,true]){
 const stale=[];
 for(const [row,index] of [0,1,25,22,23].entries()){
  const h=rig(),e=h.e,at=e.vibe_wasm_param_count()-26+index,y=144+92*row;
  const tick=()=>{h.block();e.vibe_wasm_draw();h.frame()};
  h.tap(577,30);tick();h.tap(577,30);tick();
  h.touch(0,376,y,9);if(split)tick();
  h.touch(0,756,y,0);if(split)tick();
  h.touch(1,1136,y,9);tick();
  if(e.vibe_wasm_param_value(at)!==64)stale.push('layer '+row);
  h.touch(1,1136,y,0);h.touch(2,1136,y,0);h.touch(1,376,y,9);tick();
  if(e.vibe_wasm_param_value(at)!==127)stale.push('released '+row);
  h.touch(2,376,y,9);h.touch(0,376,y,9);tick();
  assert.equal(e.vibe_wasm_param_value(at),0,'fresh grab');
 }
 {
  const h=rig(),e=h.e,base=e.vibe_wasm_param_count()-26;
  const tick=()=>{h.block();e.vibe_wasm_draw();h.frame()};
  h.tap(577,30);tick();h.tap(577,30);tick();
  for(let i=0;i<5;i++)h.touch(0,376,144+92*i,i);
  if(split)tick();
  h.touch(0,756,144,9);
  for(let i=0;i<5;i++)h.touch(1,1136,144+92*i,i);
  tick();
  assert.deepEqual([0,1,25,22,23].map(i=>e.vibe_wasm_param_value(base+i)),[64,127,127,127,127]);
 }
 for(const end of [0,1]){
  const h=rig();
  h.key(14);h.block();h.key(5);h.block();h.ev(3,21,1);
  for(let k=0;k<120;k++)h.block(i=>.6*Math.cos((k*128+i)*.17));
  h.ev(3,21,0);h.block();h.tap(742,42);h.block();
  for(let i=0;i<31;i++)h.frame();
  h.touch(0,end?960:300,322,1);if(split)h.block();
  h.touch(0,end?890:380,322,2);h.block();const cut=h.frame();
  h.touch(1,end?1000:220,322,1);h.block();
  if(!cut.equals(h.frame()))stale.push('trim '+end);
  h.touch(1,end?1020:250,322,2);h.block();
  assert(!cut.equals(h.frame()),'new trim responds');
 }
 assert.deepEqual(stale,[]);
 console.log('PASS Stage fader takeover across layers, room and cuts, split',split);
}

// Stage uses panel percentages for all five readouts while keeping the full
// underlying automation range. Compare actual rendered digits at every value.
{
 const h=rig(),e=h.e,ids=[136,137,161,158,159],labels=new Map();
 h.frame();
 for(let i=0;i<2;i++){h.tap(577,30);h.block();h.frame()}
 for(let raw=0;raw<=127;raw++){
   for(const id of ids)e.vibe_wasm_param_set(id,raw);
   h.block();
   const b=h.frame(),percent=Math.round(raw*100/127);
   ids.forEach((id,row)=>{
     assert.equal(e.vibe_wasm_param_value(id),raw,'preserve raw value '+id);
     const y=134+92*row;
     const pixels=Buffer.concat(Array.from({length:22},(_,j)=>{
       const offset=2*((y+j)*1280+1144);
       return b.subarray(offset,offset+88);
     }));
     if(!labels.has(percent))labels.set(percent,pixels);
     assert(pixels.equals(labels.get(percent)),'Stage percent '+percent+' at '+raw+' row '+row);
   });
 }
 assert.equal(new Set([...labels.values()].map(p=>p.toString('hex'))).size,101);
 console.log('PASS Stage layer and room labels at all 128 parameter values');
}

// Pixel scrolling is delivered as fractions of a notch by the web host.
{
 const r=rig(),ref=rig();
 for(const h of [r,ref]){h.tap(530,34);h.block();for(let i=0;i<2;i++)h.ev(17,i,1,60/127);h.block()}
 function wheel(delta,count){for(let i=0;i<count;i++)r.ev(19,3,0,delta);r.block()}
 function check(a,b){
  ref.ev(17,0,1,a/127);ref.ev(17,1,1,b/127);ref.block();
  const rows=h=>h.frame().subarray(1280*100*2,1280*184*2);
  assert(rows(r).equals(rows(ref)),JSON.stringify([a,b]))
 }
 check(60,60);wheel(.01,100);check(61,60);
 wheel(-.1,10);check(60,60);
 wheel(.25,3);wheel(-.25,3);check(60,60);
 wheel(.5,1);wheel(2.5,1);check(63,60);
 wheel(.75,1);r.tap(60,172);wheel(.25,1);check(63,60);wheel(.25,3);check(63,61);
 wheel(.75,1);r.touch(9);r.touch(8);wheel(.25,1);check(63,61);
 wheel(.75,1);check(64,61);
 wheel(-4,1);check(60,61);
 console.log('PASS fractional wheel, direction, target switch, Stage hide, legacy whole steps')
}
