// SPDX-License-Identifier: GPL-3.0-only
// node rec-test.cjs <big-beat.wasm>   No MIDI, speakers or physical inputs.
const fs = require('node:fs'), assert = require('node:assert/strict');
const wasm = new WebAssembly.Module(fs.readFileSync(process.argv[2]));
const REC=21, FX=14, INPUT=5, BACK=16, SHIFT=6;
function rig(rate=48000, files=new Map(),startup=null){
  const writes=[];
  let rejectSet=false,rejectMarker=false;
  let e, refuseDelete=false, fail=false, failures=0;
  e=new WebAssembly.Instance(wasm,{env:{
    vibe_host_request(){return 0},
    vibe_host_store(op,np,nl,dp,len) {
      const mem=e.memory.buffer, name=Buffer.from(mem,np,nl).toString();
      const f=files.get(name);
      if(op===1){
        if(rejectMarker && name==="cleared"){rejectMarker=false;return -1}
        if(rejectSet && name==="set"){rejectSet=false;return -1}
        if(fail && name.startsWith("smp-")){fail=false;failures++;return -1}
        const b=Buffer.from(new Uint8Array(mem,dp,len));files.set(name,b);
        if(name.startsWith("smp-"))writes.push([name,b.readUInt32LE(),b.length>8?b.readInt16LE(8):null]);
        return 0;
      }
      if(op===3 && refuseDelete){refuseDelete=false;return -1}
      if(op===3)return files.delete(name)?0:-1;
      if(op===2)return f?.length??-1;
      if(f&&(op===0||op===5)){
        const offset=op===5?new DataView(mem).getUint32(dp,true):0;
        const b=f.subarray(offset,offset+len);new Uint8Array(mem,dp,b.length).set(b);return b.length;
      }
      return -1;
    }
  }}).exports;
  e.vibe_wasm_init(rate);
  if(startup)startup(e);
  function audio(count=1,value=0){
    while(count--){
      const input=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),128);
      if(typeof value==='number')input.fill(value);else input.set(value);
      e.vibe_wasm_audio(128,1);
    }
  }
  const button=(n,down)=>e.vibe_wasm_event(3,n,+down,0,0);
  const tap=n=>{button(n,true);button(n,false)};
  const draw=()=>e.vibe_wasm_draw();
  const next=()=>{e.vibe_wasm_event(4,4,0,1,0);audio()};
  audio();tap(FX);audio();tap(INPUT);audio();draw();
  function stage(x,y){
    for(const id of [0,2])e.vibe_wasm_event(19,id,+(id===0),4096*y+x,0);
    audio();
  }
  function audition(blocks=48,leftOnly=false,part=-1){
    if(part<0)stage(298,138);else stage(252+120*part,530);
    const out=[];
    for(let i=0;i<blocks;i++){
      if(i)audio();
      for(const ch of leftOnly?[256]:[256,512])out.push(...new Float32Array(e.memory.buffer,e.vibe_wasm_io()+ch*4,128));
    }
    return out;
  }
  function touch(x,y){
    for(const id of [0,2])e.vibe_wasm_event(16,id,+(id===0),512*y+x,0);
    audio();draw();audio();draw();
  }
  return {e,rejectMarker:()=>rejectMarker=true,note:n=>e.vibe_wasm_event(9,n,1,.8,0),rejectSet:()=>rejectSet=true,touch,screen:()=>Buffer.from(new Uint8Array(e.memory.buffer,e.vibe_wasm_draw(),480*320*2)),turn:n=>e.vibe_wasm_event(4,4,0,n,0),pointer:(id,x,y,p=1)=>e.vibe_wasm_event(19,id,+(id!==2),4096*y+x,p),left:()=>new Float32Array(e.memory.buffer,e.vibe_wasm_io()+256*4,128),frame:()=>Buffer.from(new Uint8Array(e.memory.buffer,e.vibe_wasm_stage_draw(),1280*720*2)),stage,audition,failDelete:()=>refuseDelete=true,audio,button,tap,draw,next,writes,files,failOnce:()=>fail=true,failures:()=>failures,save:()=>e.vibe_wasm_event(18,0,0,0,0)};
}
function check(name,fn){
  try{fn();console.log("PASS",name)}catch(e){process.exitCode=1;console.error("FAIL",name,e.message)}
}
// An overlay may hide the input page but must not erase or overwrite its sound.
const overlays=['Sound','Patterns','Kits','Grooves','Help','Rolls'];
function coverInput(r,page){
 if(page==='Help')r.tap(17);
 else {r.tap(19);r.tap(overlays.indexOf(page))}
}
for(const overlay of overlays)for(const playing of [false,true])for(const erase of [true,false]){
 check('hidden sampler behind '+overlay+', playing='+playing+', erase='+erase,()=>{
  const r=rig();
  r.button(REC,true);r.audio(8,.35);r.button(REC,false);r.audio();r.draw();
  if(playing){r.tap(23);r.audio();r.draw()}
  const prior=r.files.get('smp-00');assert(prior);
  coverInput(r,overlay);
  r.audio();r.draw();
  if(erase)r.button(SHIFT,true);
  r.button(REC,true);r.audio(12,-.4);r.button(REC,false);
  if(erase)r.button(SHIFT,false);
  r.audio();r.draw();r.save();
  assert(prior.equals(r.files.get('smp-00')||Buffer.alloc(0)),'previous recording lost');
 });
}


for(const overlay of overlays){
 check('release an existing take behind '+overlay+' and re-arm after returning',()=>{
  const r=rig();
  r.button(REC,true);r.audio(6,.35);
  coverInput(r,overlay);
  r.audio(2,.35);r.draw();r.button(REC,false);r.audio();r.draw();
  const first=r.files.get('smp-00');assert(first);
  assert.equal(first.readUInt32LE(),1024);
  r.tap(BACK);r.audio();r.draw();
  r.button(REC,true);r.audio(4,-.4);r.button(REC,false);r.audio();r.draw();
  const next=r.files.get('smp-00');assert(next);assert.equal(next.readUInt32LE(),512);
  r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();r.draw();r.save();
  assert(!r.files.has('smp-00'));
 });
}


// Drive the recording input, then inspect the PCM actually saved by the host.
function onset(rate,history,hit=.5,old=false){
 const r=rig(rate);
 if(old){r.button(REC,true);r.audio(2,.018);r.button(REC,false);r.audio()}
 r.button(REC,true);
 for(let at=0;at<history.length;at+=128)r.audio(1,history.slice(at,at+128));
 r.audio(4,hit);r.button(REC,false);r.audio();r.draw();
 const b=r.files.get('smp-00');
 assert.equal(b.readUInt32LE(4),rate);
 assert.equal(b.length,8+b.readUInt32LE()*2);
 return Array.from({length:b.readUInt32LE()},(_,i)=>b.readInt16LE(8+2*i));
}
for(const rate of [44100,48000,96000]){
 check('preserve a rising attack across a block boundary at '+rate,()=>{
  const n=Math.round(rate/750), history=new Float32Array(384);
  for(let i=0;i<n;i++)history[384-n+i]=-.019*(i+1)/n;
  const pcm=onset(rate,history,-.5);
  assert(pcm.length>512+n*.85 && pcm.length<=512+n);
  assert.equal(pcm.at(-513),Math.trunc(history[383]*32767));
  assert.equal(pcm.at(-512),-16383);
 });
 check('no silent prefix, previous arm or separate noise at '+rate,()=>{
  const silence=new Float32Array(256), earlier=silence.slice();
  earlier.fill(.014,128,220);
  const plain=onset(rate,[]);
  assert.deepEqual(onset(rate,silence),plain);
  assert.deepEqual(onset(rate,earlier),plain);
  assert.deepEqual(onset(rate,[],.5,true),plain);
 });
}
// A continuous background must not become a variable delay on a sharp hit.
// The first 128 frames have no earlier reference. Test that case separately.
for(const rate of [44100,48000,96000]){
 check('steady background does not delay sharp hits at '+rate,()=>{
  const plain=onset(rate,[]), h=new Float32Array(8192);
  let seed=17;
  for(const hz of [50,60,0,-1]){
   for(let phase=0;phase<4;phase++){
    for(let i=0;i<h.length;i++){
     seed=(Math.imul(seed,1664525)+1013904223)>>>0;
     h[i]=hz<0 ? .015 : hz===0 ? .006*(seed/2147483648-1):.006*Math.sin(2*Math.PI*hz*i/rate+phase*.9);
    }
    assert.deepEqual(onset(rate,h),plain,'background '+hz+' phase '+phase);
   }
  }
 });
 check('slow rise and brief dip before the trigger at '+rate,()=>{
  const h=new Float32Array(8192), n=Math.round(rate/750);
  // A 7 ms lead starts well outside the ring. Its strongest point is
  // earlier than the final 1.33 ms, with 0.18 ms below the noise floor.
  h.fill(.003);
  h.fill(.018,h.length-Math.round(.007*rate),h.length-n);
  h.fill(.014,h.length-n,h.length-Math.round(.00018*rate));
  const pcm=onset(rate,h);
  assert.equal(pcm.length,512+n);
  assert.equal(pcm.at(-512),16383);
 });
 check('quiet onset survives background, earlier noise and a new arm at '+rate,()=>{
  const n=Math.round(rate/750),h=new Float32Array(8192);
  h.fill(.018,0,512);
  for(let i=512;i<h.length;i++)h[i]=i%2 ? .002 : -.002;
  for(let i=0;i<n;i++)h[h.length-n+i]+=.017*(i+1)/n;
  const frames=onset(rate,h).length-512;
  assert(frames>.8*n && frames<=n);
  const fresh=h.slice(-128);
  assert.deepEqual(onset(rate,fresh,.5,true),onset(rate,fresh));
 });
}
check('bounded pre-roll with a gentle edge before there is a background reference',()=>{
 const pcm=onset(48000,new Float32Array(128).fill(.015));
 assert.equal(pcm.length,576);
 assert.equal(pcm[0],0);assert.equal(pcm[8],491);assert.equal(pcm[63],491);
 assert.equal(pcm[64],16383);
});
check('short lead in the same block preserves the sharp transient and final capacity',()=>{
 const r=rig(),input=new Float32Array(128);
 input.fill(.014,60,72);input[72]=1;
 r.button(REC,true);r.audio(1,input);r.audio(750,.5);r.button(REC,false);r.audio();r.draw();
 const b=r.files.get('smp-00');
 assert.equal(b.readUInt32LE(),96000);assert.equal(b.length,192008);
 assert.equal(b.readInt16LE(8+2*11),458);
 assert.equal(b.readInt16LE(8+2*12),32767);
 assert.equal(b.readInt16LE(b.length-2),0);
});
check('subthreshold input alone never replaces a saved take',()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.button(REC,false);r.audio();r.draw();
 const first=Buffer.from(r.files.get('smp-00'));
 r.button(REC,true);r.audio(16,-.019);r.button(REC,false);r.audio();r.draw();
 assert.deepEqual(r.files.get('smp-00'),first);assert.equal(r.writes.length,1);
});
check("held past capacity",()=>{
 const r=rig();r.button(REC,true);r.audio(750,.5);r.audio(12,-.5);r.button(REC,false);r.audio();r.draw();
 assert.deepEqual(r.writes,[["smp-00",96000,16383]]);
});
check("release after leaving input",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.tap(BACK);r.audio();r.button(REC,false);r.audio(2);r.draw();
 assert.equal(r.writes.length,1);
});
check("two targets, no audio between up and down",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.next();r.button(REC,false);r.button(REC,true);r.audio(8,-.5);r.button(REC,false);r.audio();r.draw();r.draw();
 assert.deepEqual(r.writes.map(([k,,x])=>[k,x]),[["smp-00",16383],["smp-01",-16383]]);
});
check("erase before next redraw",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.button(REC,false);r.audio();r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();r.draw();
 assert.equal(r.files.has("smp-00"),false);
});

check('REC after two A turns targets the third drum before the next audio block',()=>{
 const r=rig();take(r);const first=Buffer.from(r.files.get('smp-00'));
 r.turn(1);r.turn(1);take(r,-.25);r.save();
 assert(first.equals(r.files.get('smp-00')),'REC replaced the first drum');
 assert.equal(r.files.get('smp-02').readInt16LE(8),-8191);
 assert(!r.files.has('smp-01'));
});
check('SHIFT REC after a reverse turn clears just the intended drum',()=>{
 const r=rig();take(r);r.next();take(r,-.25);
 const second=Buffer.from(r.files.get('smp-01'));
 r.turn(-1);r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();r.draw();r.save();
 assert(!r.files.has('smp-00'),'left the first recording in place');
 assert(second.equals(r.files.get('smp-01')),'cleared the second recording');
});
check('a turn after pressing REC does not move the recording',()=>{
 const r=rig();r.button(REC,true);r.turn(1);r.audio(8,.5);r.button(REC,false);r.audio();r.draw();
 assert.deepEqual(r.writes,[['smp-00',1024,16383]]);
});
check("retry a failed sample write",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.button(REC,false);r.audio();r.failOnce();r.draw();r.draw();
 assert.equal(r.files.has("smp-00"),true);
});
check("full storage does not cause a write on every draw, SAVE retries",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.button(REC,false);r.audio();
 for(let i=0;i<2;i++){r.failOnce();r.draw()}
 for(let i=0;i<20;i++)r.draw();
 assert.equal(r.failures(),2);assert.equal(r.writes.length,0);
 r.save();assert.equal(r.writes.length,1);
});
check("a silent second take leaves the first one pending",()=>{
 const r=rig();r.button(REC,true);r.audio(8,.5);r.button(REC,false);r.audio();
 r.button(REC,true);r.audio(8,0);r.button(REC,false);r.audio();r.draw();
 assert.deepEqual(r.writes,[["smp-00",1024,16383]]);
});
for(const rate of [44100,48000,96000])check("same slot twice at "+rate+" Hz",()=>{
 const r=rig(rate);
 for(const value of [.5,-.5]){r.button(REC,true);r.audio(8,value);r.button(REC,false);r.audio()}
 r.save();r.draw();assert.deepEqual(r.writes,[["smp-00",1024,-16383]]);
 assert.equal(r.files.get("smp-00").readUInt32LE(4),rate);
});
function take(r,value=.5){
 r.button(REC,true);r.audio(8,value);r.audio(24,-value);r.button(REC,false);r.audio();r.draw();
}
function wave(r){r.stage(742,42)}
function replay(files,trim=false){
 const r=rig(48000,files);wave(r);
 if(trim){r.stage(620,322);r.stage(980,322)}
 return r.audition();
}
check("Stage trim survives SAVE and a fresh instance, reset restores the full take",()=>{
 const r=rig();take(r);const old=new Map(r.files);
 const raw=replay(old),trimmed=replay(old,true);
 assert.notDeepEqual(raw,trimmed);
 wave(r);r.stage(620,322);r.stage(980,322);r.save();
 assert.deepEqual(replay(r.files),trimmed);
 const q=rig(48000,r.files);wave(q);q.stage(920,138);q.save();
 assert.deepEqual(replay(q.files),raw);
});
check("trim motion coalesces, a retake resets both bounds",()=>{
 const r=rig();take(r);wave(r);
 for(let x=220;x<=620;x+=10){r.stage(x,322);r.draw()}
 assert.equal(r.writes.length,1);
 for(let i=0;i<95;i++)r.draw();
 assert.equal(r.writes.length,2);
 take(r,-.25);
 const fresh=rig();take(fresh,-.25);
 assert.deepEqual(r.files.get('smp-00'),fresh.files.get('smp-00'));
});
check("erase retries when the host still has the old recording",()=>{
 const r=rig();take(r);r.failDelete();r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();r.draw();
 assert(r.files.has('smp-00'));r.draw();assert(!r.files.has('smp-00'));
});
check("malformed, unknown and truncated trim metadata leave the PCM playable",()=>{
 const r=rig();take(r);const raw=replay(r.files);
 for(const hex of ['54524d31ffff0000','54524d3100020102','54524d3100000104','54524d310002','4141414100020003']){
  const files=new Map(r.files);
  files.set('smp-00',Buffer.concat([files.get('smp-00'),Buffer.from(hex,'hex')]));
  assert.deepEqual(replay(files),raw);
 }
});
check("failed trim SAVE leaves old take intact and later retries without another edit",()=>{
 const r=rig();take(r);const old=new Map(r.files);wave(r);r.stage(620,322);r.stage(980,322);
 r.failOnce();r.save();r.failOnce();r.draw();
 for(let i=0;i<80;i++)r.draw();
 assert.deepEqual(r.files.get('smp-00'),old.get('smp-00'));
 for(let i=0;i<12;i++)r.draw();
 assert.deepEqual(replay(r.files),replay(old,true));
});
// Use a different marker amplitude for each slice, and loud neighbours
// outside each selected interval. Render only one hit per fresh instance.
function clip(total,lo,hi,part,source,target,mark,guards=false){
 const end=8+total*2, b=Buffer.alloc(end+((lo||hi!==1024)?8:0));
 b.writeUInt32LE(total);b.writeUInt32LE(source,4);
 if(end!==b.length){b.write('TRM1',end);b.writeUInt32LE(lo+(hi<<16),end+4)}
 const edge=i=>Math.floor(total*(lo*8+(hi-lo)*i)/8192);
 const first=edge(part<0?0:part),last=edge(part<0?8:part+1);
 if(guards){b.fill(0x77,8,8+first*2);b.fill(0x77,8+last*2,end)}
 if(mark!==null)b.writeInt16LE(8192+512*(part+1),8+2*(mark==='start'?first:last-1));
 const r=rig(target,new Map([['smp-00',b]]));wave(r);
 return r.audition(3,true,part);
}
const audible=x=>Math.abs(x)>.01;
for(let i=0;i<8;i++)check('slice '+(i+1)+' first and last source frames',()=>{
 const args=[1037,173,849,i,48000,48000];
 const edge=j=>Math.floor(1037*(173*8+676*j)/8192);
 assert.equal(clip(...args,'start').findIndex(audible),0);
 assert.equal(clip(...args,'end').findIndex(audible),edge(i+1)-edge(i)-1);
});
for(const target of [44100,48000,96000])check('slice neighbours stay out at '+target,()=>{
 for(let i=0;i<8;i++){
  const args=[1037,173,849,i,48000,target];
  const pcm=clip(...args,'end');
  assert.deepEqual(clip(...args,'end',true),pcm);
  assert(clip(...args,null,true).every(x=>x===0));
 }
});
for(const [total,lo,hi,frames] of [[1,0,1024,1],[128,0,1024,128],[256,256,768,128]])
 check('audition last frame '+[total,lo,hi],()=>{
  const args=[total,lo,hi,-1,48000,48000];
  assert.equal(clip(...args,'end').findIndex(audible),frames-1);
 });
check('a one-frame take holds only its own interval when upsampling',()=>{
 const x=clip(1,0,1024,-1,48000,96000,'end');
 assert(audible(x[0]) && audible(x[1]));
 assert(!audible(x[2]));
});
check("maximum-length trimmed recording, no audio bytes changed",()=>{
 const r=rig();r.button(REC,true);r.audio(750,.5);r.button(REC,false);r.audio();r.draw();
 const full=r.files.get('smp-00');wave(r);r.stage(550,322);r.save();
 const cut=r.files.get('smp-00');assert.equal(cut.length,192016);
 assert.deepEqual(cut.subarray(0,full.length),full);
});
// One second of calibration pulses every 10 ms. Recall the middle half
// at unity pitch with a different host rate. The linear interpolator may
// start a pulse one source sample early, but error must not accumulate.
for(const source of [44100,48000,96000])for(const target of [44100,48000,96000]){
 check('trimmed sample timing '+source+' to '+target,()=>{
  const end=8+2*source,b=Buffer.alloc(end+8);
  b.writeUInt32LE(source);b.writeUInt32LE(source,4);
  b.write('TRM1',end);b.writeUInt32LE(256+(768<<16),end+4);
  for(let i=0;i<source;i+=source/100)
   for(let j=0;j<10;j++)b.writeInt16LE(16000,8+2*(i+j));
  const files=new Map([['smp-00',b]]),r=rig(target,files);
  wave(r);
  const pcm=r.audition(Math.ceil(.6*target/128),true),hits=[];
  for(let i=0;i<pcm.length;i++){
   assert(Number.isFinite(pcm[i]));
   if(Math.abs(pcm[i])>.05&&(!hits.length||i-hits.at(-1)>target/200))hits.push(i);
  }
  assert.equal(hits.length,50);
  const error=Math.max(...hits.map((at,j)=>Math.abs(at-j*target/100)));
  assert(error<=Math.ceil(target/source),'peak error '+error+' samples');
  r.save();assert.deepEqual(files.get('smp-00'),b);
 });
}
check('Stage timing follows the source rate and slice marks follow the trim',()=>{
 function display(source,target){
  const end=8+2*48000,b=Buffer.alloc(end+8);
  b.writeUInt32LE(48000);b.writeUInt32LE(source,4);
  b.write('TRM1',end);b.writeUInt32LE(256+(768<<16),end+4);
  const r=rig(target,new Map([['smp-00',b]]));wave(r);
  const f=r.frame(),pixel=x=>f.readUInt16LE(2*(180*1280+x));
  const ink=pixel(200),mark=pixel(432);
  assert.notEqual(mark,ink);
  for(let i=1;i<8;i++){
   const x=432+i*60;
   assert.equal(pixel(x),mark);assert.equal(pixel(x-1),ink);
  }
  return f.subarray(108*2560,164*2560);
 }
 const reference=display(48000,48000);
 assert(reference.equals(display(48000,96000)));
 assert(!reference.equals(display(96000,48000)));
});

// A performer may prepare the next cut while the old hit is ringing.
// One isolated pulse beyond the new end exposes both truncation and leakage.
for(const rate of [44100,48000,96000])for(const part of [-1,7]){
 const name=part<0?'whole take':'slice 8';
 check(name+' keeps its end during trim, next strike takes the cut at '+rate,()=>{
  const b=Buffer.alloc(8+8192*2);
  b.writeUInt32LE(8192);b.writeUInt32LE(48000,4);b.writeInt16LE(24000,8+7890*2);
  function pass(action){
   const r=rig(rate,new Map([['smp-00',b]]));wave(r);
   if(action==='extend')r.stage(780,320);
   const tail=r.audition(1,true,part);
   if(action==='trim')r.stage(780,320);
   else if(action==='extend')r.stage(990,132);
   else if(action==='select')r.next();
   else if(action==='clear'){r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio()}
   else if(action==='replace'){r.button(REC,true);r.audio(1,.35);r.button(REC,false)}
   else r.audio();
   for(let i=0;i<140;i++){tail.push(...r.left());r.audio()}
   return [tail,r.audition(tail.length/128,true,part)];
  }
  const [reference]=pass('keep');
  assert(reference.some(audible),'reference pulse missing');
  const [same]=pass('select');assert.deepEqual(same,reference,'selection cut a ringing hit');
  const [old,cut]=pass('trim');
  assert.equal(old.findIndex(audible),reference.findIndex(audible),'trim cut a ringing hit');
  assert.deepEqual(old,reference);assert(!cut.some(audible),'new cut ignored');
  const [short,full]=pass('extend');
  assert(!short.some(audible),'reset exposed sound outside the original end');
  assert.deepEqual(full,reference);
  for(const action of ['clear','replace']){
   const [oldTail]=pass(action);
   assert(!oldTail.some(audible),action+' left the old take ringing');
  }
 });
}

check('a drag on the previous recording cannot trim a new take after redraw',()=>{
 const r=rig();take(r);wave(r);r.frame();
 r.pointer(0,318,322);r.audio();
 take(r,-.25);r.frame();
 const fresh=Buffer.from(r.files.get('smp-00'));
 r.pointer(1,580,322);r.pointer(2,580,322);r.audio();r.save();
 assert(fresh.equals(r.files.get('smp-00')),'old drag changed the newly saved take');
 r.stage(580,322);r.save();
 assert(!fresh.equals(r.files.get('smp-00')),'new trim did not work');
});
check('between takes ignore a touch on a stale waveform until it redraws',()=>{
 const r=rig();take(r);wave(r);r.frame();take(r,-.25);
 const fresh=Buffer.from(r.files.get('smp-00'));
 r.stage(430,322);r.save();
 assert(fresh.equals(r.files.get('smp-00')),'stale display edited a new take');
});
check('a queued change of drum cancels a trim before audio consumes it',()=>{
 const r=rig();take(r);wave(r);r.frame();
 const original=Buffer.from(r.files.get('smp-00'));
 r.pointer(0,80,154);r.pointer(2,80,154);
 r.stage(450,322);r.save();
 assert(original.equals(r.files.get('smp-00')),'edited the previous drum after selection');
});
check('a stale slice cannot play the replacement recording',()=>{
 const r=rig();take(r);wave(r);r.frame();take(r,-.25);
 const peak=()=>Math.max(...r.audition(3,true,0).map(Math.abs));
 assert.equal(peak(),0);
 r.frame();assert(peak()>.01);
});

for(const point of ['during REC','after rejected write'])check('reopen after interruption '+point,()=>{
 const r=rig();take(r);wave(r);r.stage(620,322);r.stage(980,322);r.save();
 const previous=Buffer.from(r.files.get('smp-00')),before=replay(new Map(r.files));
 assert(before.some(v=>v!==0));
 r.button(REC,true);r.audio(12,-.35);
 if(point==='after rejected write'){r.button(REC,false);r.audio();r.failOnce()}
 r.save();
 if(point==='after rejected write')assert.equal(r.failures(),1);
 const snapshot=new Map(r.files);
 assert(previous.equals(snapshot.get('smp-00')));
 assert.deepEqual(replay(snapshot),before);
 r.button(REC,false);r.audio();r.save();
 assert(!previous.equals(r.files.get('smp-00')));
 assert.notDeepEqual(replay(new Map(r.files)),before);
});

for(const action of ['reset','drum round trip','same-block round trip','tab round trip','hidden'])check('Stage trim releases both edges on '+action,()=>{
 const r=rig();take(r);wave(r);r.frame();
 r.pointer(0,318,322,1);r.pointer(0,980,322,2);r.audio();r.save();
 const tap=(x,y)=>{r.pointer(0,x,y,3);r.pointer(2,x,y,3)};
 if(action==='reset')r.stage(970,138);
 else if(action==='hidden')r.pointer(9,0,0);
 else if(action==='tab round trip'){r.stage(578,34);r.stage(742,42)}
 else {
   tap(80,154);
   if(action==='drum round trip'){r.audio();r.frame()}
   tap(80,110);
 }
 if(action!=='same-block round trip'){r.audio();r.frame();r.save()}
 const before=Buffer.from(r.files.get('smp-00'));
 for(const [p,x] of [[1,492],[2,825]]){r.pointer(1,x,322,p);r.pointer(2,x,322,p)}
 r.audio();r.save();
 assert(before.equals(r.files.get('smp-00')),'old fingers changed the trim after '+action);
 r.frame();r.stage(420,322);r.save();
 assert(!before.equals(r.files.get('smp-00')),'a fresh trim should work');
});
check('Kits drum figures select without clearing a recording',()=>{
 const r=rig();
 r.button(REC,true);r.audio(8,.35);r.button(REC,false);r.audio();r.draw();
 const prior=r.files.get('smp-00');assert(prior);
 coverInput(r,'Kits');r.audio();r.draw();
 const initial=r.screen();
 r.touch(308,104);r.touch(448,222);r.save();
 assert(prior.equals(r.files.get('smp-00')||Buffer.alloc(0)),'recording lost on drum or background tap');
 const pixel=(frame,x,y)=>frame.readUInt16LE((480*y+x)*2);
 assert.equal(pixel(r.screen(),308,122),pixel(initial,272,122));
 assert.notEqual(pixel(initial,308,122),pixel(initial,272,122));
 r.touch(40,60);r.save();
 assert(!prior.equals(r.files.get('smp-00')||Buffer.alloc(0)),'explicit clear failed');
});
check('Factory kit arrows work without a sample folder',()=>{
 const r=rig();coverInput(r,'Kits');r.audio();r.draw();
 const name=()=>r.screen().subarray(52*960,78*960).toString('hex');
 const a=name();r.touch(458,60);assert(name()!==a,'next kit did not change');
 r.touch(262,60);assert(name()===a,'previous kit did not return');
});

function region(frame,w,x,y,width,height){
 return Buffer.concat(Array.from({length:height},(_,i)=>{
  const at=2*((y+i)*w+x);return frame.subarray(at,at+width*2);
 }));
}
check('Stage and Input separate armed, recording and release on the original drum',()=>{
 const r=rig();wave(r);const idle=r.frame();
 r.button(REC,true);r.audio(3,.005);r.draw();
 const armed=r.frame(),panel=r.screen();
 assert(!region(idle,1280,192,176,960,324).equals(region(armed,1280,192,176,960,324)),'Stage still asks for REC');
 r.audio(12,.4);r.draw();
 const live=r.frame(),input=r.screen();
 assert(!region(panel,480,16,170,310,24).equals(region(input,480,16,170,310,24)),'Input did not distinguish threshold');
 assert(!region(armed,1280,192,176,960,324).equals(region(live,1280,192,176,960,324)),'Stage did not distinguish threshold');
 r.audio(100,.4);
 assert(!region(live,1280,192,176,960,324).equals(region(r.frame(),1280,192,176,960,324)),'capacity indicator stalled');
 const mark=f=>region(f,1280,2,100,7,24);
 assert(!mark(live).equals(mark(idle)));
 r.next();r.stage(560,42);
 assert(mark(live).equals(mark(r.frame())),'capture moved to next sound or vanished on Mix');
 r.button(REC,false);r.audio();r.draw();r.save();
 assert(mark(idle).equals(mark(r.frame())));
 assert(r.files.has('smp-00')&&!r.files.has('smp-01'));
});
check('silent REC releases a held trim without altering the original take',()=>{
 const r=rig();take(r);wave(r);r.frame();
 r.pointer(0,350,322,1);r.audio();r.save();
 const before=Buffer.from(r.files.get('smp-00'));
 r.button(REC,true);r.audio(4,.005);r.frame();
 r.button(REC,false);r.audio();r.frame();
 r.pointer(1,515,322,1);r.pointer(2,515,322,1);r.audio();r.save();
 assert(before.equals(r.files.get('smp-00')),'stale trim changed previous take');
});
// A refused retake must leave the last accepted sound intact on disk.
// Other sounds and Space remain editable during a refusal.
for(const withRoom of [false,true])for(const retry of ['save','draw'])check('retake preserves accepted layers, room='+withRoom+' retry='+retry,()=>{
 const r=rig();take(r);r.stage(577,30);r.frame();r.stage(577,30);r.frame();
 r.stage(920,144);r.stage(790,236);r.save();
 const before=new Map(r.files);
 const levels=files=>{
  const s=files.get('set'),i=s.lastIndexOf('MIX1');
  return i<0?[0,0,0,0]:[s[i+4],s[i+15],s[i+5],s[i+28]];
 };
 assert.deepEqual(levels(before),[91,69,0,0]);
 r.button(REC,true);r.audio(12,-.35);r.button(REC,false);r.audio();
 if(withRoom){r.stage(45,150);r.frame();r.stage(970,144);r.stage(650,328)}
 r.failOnce();r.save();assert.equal(r.failures(),1);
 const copy=new Map(r.files);
 assert(before.get('smp-00').equals(copy.get('smp-00')));
 const cold=rig(48000,copy);cold.save();
 const others=withRoom?[99,46]:[0,0];
 assert.deepEqual(levels(copy),[91,69,...others]);
 if(retry==='save')r.save();
 else for(let i=0;i<110;i++){r.draw();r.audio()}
 assert(!before.get('smp-00').equals(r.files.get('smp-00')));
 assert.deepEqual(levels(r.files),[0,0,...others]);
});

check('a retake after reopening preserves the saved pair across consecutive refusals',()=>{
 const prior=rig();take(prior);prior.stage(577,30);prior.frame();prior.stage(577,30);prior.frame();
 prior.stage(920,144);prior.stage(790,236);prior.save();
 const initial=new Map(prior.files),r=rig(48000,new Map(initial));
 for(const value of [-.35,.27]){
  r.button(REC,true);r.audio(12,value);r.button(REC,false);r.audio();
  r.failOnce();r.save();
  const reopened=rig(48000,new Map(r.files));reopened.save();
  assert.deepEqual(reopened.files.get('smp-00'),initial.get('smp-00'));
  assert.deepEqual(reopened.files.get('set').subarray(-29,-4),initial.get('set').subarray(-29,-4));
 }
 r.save();
 assert(!r.files.get('set').includes(Buffer.from('MIX1')));
 assert(!r.files.get('smp-00').equals(initial.get('smp-00')));
});


// A recording can reach storage one draw before the host saves its set.
function strike(files){
 const q=rig(48000,new Map(files)),pcm=[];
 q.note(36);
 for(let i=0;i<32;i++){q.audio();pcm.push(...q.left())}
 assert(pcm.some(x=>Math.abs(x)>.01));
 return Buffer.from(Float32Array.from(pcm).buffer);
}
for(const point of ['before set','refused set','refused then trimmed','second retake'])check('reopen layered retake '+point,()=>{
 const r=rig();take(r);r.stage(577,30);r.frame();r.stage(577,30);r.frame();
 r.stage(920,144);r.stage(790,236);r.stage(650,328);r.save();
 const old=new Map(r.files);
 r.button(REC,true);r.audio(12,-.35);r.button(REC,false);r.audio();
 if(point==='before set')r.draw();else{r.rejectSet();r.save()}
 if(point==='refused then trimmed'){wave(r);r.frame();r.stage(490,322);r.rejectSet();r.save()}
 if(point==='second retake'){r.button(REC,true);r.audio(12,.25);r.button(REC,false);r.audio();r.rejectSet();r.save()}
 const cut=new Map(r.files);
 assert.deepEqual(cut.get('set'),old.get('set'));
 assert(!cut.get('smp-00').equals(old.get('smp-00')));
 r.save();
 const good=strike(r.files),actual=strike(cut);
 assert.equal(actual.compare(good),0,'reopened hit differs from clean save');
 const q=rig(48000,cut);q.save();
 const set=cut.get('set'),i=set.lastIndexOf('MIX1');assert(i>=0);
 assert.deepEqual([set[i+4],set[i+15],set[i+28]],[0,0,46]);
 // A later deliberate edit must take precedence over any recovery record.
 q.stage(577,30);q.frame();q.stage(577,30);q.frame();q.stage(920,144);q.stage(790,236);q.save();
 assert(!strike(cut).equals(good));
});

check('damaged or misplaced retake metadata cannot clear a saved layer pair',()=>{
 const r=rig();take(r);r.stage(577,30);r.frame();r.stage(577,30);r.frame();
 r.stage(920,144);r.stage(790,236);r.stage(45,150);r.frame();r.stage(970,144);r.save();
 r.stage(45,110);r.button(REC,true);r.audio(12,-.35);r.button(REC,false);r.audio();r.rejectSet();r.save();
 const pcm=r.files.get('smp-00'),end=8+pcm.readUInt32LE()*2;
 assert.equal(pcm.length,end+20);
 assert.equal(pcm.toString('ascii',end,end+4),'REC1');
 function read(b,move=false){
  const files=new Map(r.files);files.set(move?'smp-01':'smp-00',b);
  const q=rig(48000,files);q.save();
  const s=files.get('set'),i=s.lastIndexOf('MIX1');assert(i>=0);
  return [s[i+4],s[i+15],s[i+5]];
 }
 assert.deepEqual(read(pcm),[0,0,99]);
 assert.deepEqual(read(pcm,true),[0,0,99]);
 for(let i=0;i<20;i++){
  const broken=Buffer.from(pcm);broken[end+i]^=1;
  assert.deepEqual(read(broken),[91,69,99]);
  assert.deepEqual(read(pcm.subarray(0,end+i)),[91,69,99]);
 }
});


// Full-length OUT has two valid encodings. Grabbing any part of the
// handle and returning before autosave must not rewrite the recording.
for(const [lo,hi] of [[0,0],[0,1024],[256,0],[256,1024],[256,768]]){
 check('unchanged OUT does not dirty a 96k-frame take '+lo+'/'+hi,()=>{
  const end=192008, original=Buffer.alloc(end+(lo||hi?8:0));
  original.writeUInt32LE(96000);original.writeUInt32LE(48000,4);
  original.fill(0x37,8,end);
  if(lo||hi){original.write('TRM1',end);original.writeUInt32LE(lo+(hi<<16),end+4)}
  for(let pixel=0;pixel<3;pixel++){
   const files=new Map([['smp-00',original]]);
   const r=rig(48000,files);wave(r);r.frame();
   const x=189+(hi||1024)*960/1024+pixel;
   r.pointer(0,x,322);r.pointer(1,x-130,322);r.audio();
   r.pointer(1,x,322);r.pointer(2,x,322);r.save();
   for(let j=0;j<40;j++)r.draw();
   assert.equal(r.writes.length,0);
   assert.deepEqual(files.get('smp-00'),original);
   // A real change still writes, even when saved before the next block.
   r.pointer(0,x,322);r.pointer(1,x-120,322);r.pointer(2,x-120,322);r.save();
   assert.equal(r.writes.length,1);
   const cut=files.get('smp-00');
   assert.equal(cut.readUInt32LE(end+4),lo+(((hi||1024)-128)<<16));
   assert.deepEqual(cut.subarray(0,end),original.subarray(0,end));
   const fresh=rig(48000,files);wave(fresh);fresh.frame();
   fresh.stage(970,138);fresh.save();
   assert.deepEqual(files.get('smp-00'),original.subarray(0,end));
  }
 });
}

for(const rate of [44100,48000,96000])for(const source of [44100,48000,96000])
check('stereo trim recall '+source+' to '+rate,()=>{
 const b=Buffer.alloc(8+2*source);
 b.writeUInt32LE(source);b.writeUInt32LE(source,4);
 for(let i=0;i<source;i++) b.writeInt16LE(Math.trunc(Math.sin(i*.067)*10500),8+i*2);
 const files=new Map([['smp-00',b]]);
 const r=rig(rate,files);r.stage(742,42);r.frame();
 r.stage(422,322);r.stage(964,322);r.save();
 const re=rig(rate,new Map(files));re.stage(742,42);re.frame();
 const a=r.audition(Math.ceil(rate/128)),c=re.audition(Math.ceil(rate/128));
 assert(a.some(x=>Math.abs(x)>.02));assert.deepEqual(a,c);
});
for(const reopen of [false,true])check('refused erase retains layers of the last saved sample, reopen='+reopen,()=>{
 let r=rig();take(r);r.stage(577,30);r.frame();r.stage(577,30);r.frame();
 r.stage(920,144);r.stage(790,236);r.stage(650,328);r.save();
 const before=new Map(r.files),oldAudio=strike(before);
 if(reopen)r=rig(48000,new Map(before));
 r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();
 r.failDelete();r.save();
 assert.deepEqual(r.files.get('smp-00'),before.get('smp-00'));
 const set=r.files.get('set'),i=set.lastIndexOf('MIX1');assert(i>=0);
 assert.deepEqual([set[i+4],set[i+15],set[i+28]],[91,69,46]);
 assert.equal(strike(r.files).compare(oldAudio),0);
 r.save();assert(!r.files.has('smp-00'));
 const saved=r.files.get('set'),j=saved.lastIndexOf('MIX1');assert(j>=0);
 assert.deepEqual([saved[j+4],saved[j+15],saved[j+28]],[0,0,46]);
});

// Deletion can be durable while the mix describing the old take is still current.
for(const point of ['draw','SAVE','reopened','host replay','fresh edit','retake','retake reopened'])check('clear before set commit: '+point,()=>{
 let r=rig();take(r);r.stage(577,30);r.frame();r.stage(577,30);r.frame();
 r.stage(920,144);r.stage(790,236);r.stage(650,328);
 r.stage(45,150);r.frame();r.stage(970,144);r.stage(45,110);r.draw();r.save();
 const old=new Map(r.files),bank=Array.from({length:r.e.vibe_wasm_param_count()},(_,i)=>r.e.vibe_wasm_param_value(i));
 if(point==='reopened')r=rig(48000,new Map(old));
 if(point.startsWith('retake')){
  take(r,-.3);
  assert(!r.files.get('smp-00').equals(old.get('smp-00')));
  assert.deepEqual(r.files.get('set'),old.get('set'));
  if(point==='retake reopened')r=rig(48000,new Map(r.files));
 }
 r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();
 if(point==='draw')r.draw();else{r.rejectSet();r.save()}
 const cut=new Map(r.files);
 assert(!cut.has('smp-00'));assert.deepEqual(cut.get('set'),old.get('set'));
 r.save();
 const good=strike(r.files);
 assert.equal(strike(cut).compare(good),0,'synth changed after interruption');
 assert.deepEqual([bank[136],bank[137],bank[138],bank[161]],[91,69,99,46]);
 const q=rig(48000,cut,e=>{
  if(point==='host replay')bank.forEach((v,i)=>e.vibe_wasm_param_set(i,v));
 });
 q.audio();q.draw();q.save();
 const mix=()=>{const b=cut.get('set'),i=b.lastIndexOf('MIX1');assert(i>=0);return [b[i+4],b[i+15],b[i+5],b[i+28]]};
 assert.deepEqual(mix(),[0,0,99,46]);
 if(point==='fresh edit'){
  q.e.vibe_wasm_event(10,136,1,91,0);q.audio();q.save();
  assert.equal(mix()[0],91);
  const next=rig(48000,new Map(cut));assert.equal(next.e.vibe_wasm_param_value(136),91);
 }
});
for(const mode of ['both','refused marker','refused erase','corrupt','different bank','partial bank','later bank'])check('recover only confirmed erasures: '+mode,()=>{
 const r=rig(),set=(i,v)=>r.e.vibe_wasm_param_set(i,v);
 take(r);r.next();take(r,-.5);r.turn(-1);r.audio();
 set(136,91);set(137,69);set(138,99);set(139,32);set(161,46);r.audio();r.draw();r.save();
 const bank=Array.from({length:r.e.vibe_wasm_param_count()},(_,i)=>r.e.vibe_wasm_param_value(i));
 function erase(){r.button(SHIFT,true);r.tap(REC);r.button(SHIFT,false);r.audio();r.rejectSet();r.save()}
 if(mode==='refused erase')r.failDelete();
 if(mode==='refused marker')r.rejectMarker();
 erase();
 if(mode==='both'){r.next();erase()}
 const stays=mode.startsWith('refused');
 assert.equal(r.files.has('smp-00'),stays);
 if(mode==='corrupt')r.files.get('cleared')[4]^=1;
 function replay(e){bank.forEach((v,i)=>e.vibe_wasm_param_set(i,v))}
 const q=rig(48000,new Map(r.files),e=>{
  if(mode==='different bank'){bank[136]=37;replay(e)}
  if(mode==='partial bank')e.vibe_wasm_param_set(136,91);
 });
 if(mode==='later bank')replay(q.e);
 q.audio();q.draw();q.save();
 const b=q.files.get('set'),i=b.lastIndexOf('MIX1');assert(i>=0);
 const old=stays||mode==='corrupt'||mode==='later bank';
 assert.deepEqual([b[i+4],b[i+15],b[i+5],b[i+16],b[i+28]],
  [old||mode==='partial bank'?91:mode==='different bank'?37:0,old?69:0,mode==='both'?0:99,mode==='both'?0:32,46]);
 if(stays){r.save();assert(!r.files.has('smp-00'))}
});
