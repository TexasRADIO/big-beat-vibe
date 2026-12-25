// SPDX-License-Identifier: GPL-3.0-only
// node rec-test.cjs <big-beat.wasm>   No MIDI, speakers or physical inputs.
const fs = require('node:fs'), assert = require('node:assert/strict');
const wasm = new WebAssembly.Module(fs.readFileSync(process.argv[2]));
const REC=21, FX=14, INPUT=5, BACK=16, SHIFT=6;
function rig(rate=48000){
  const files = new Map(), writes=[];
  let e, fail=false, failures=0;
  e=new WebAssembly.Instance(wasm,{env:{
    vibe_host_request(){return 0},
    vibe_host_store(op,np,nl,dp,len) {
      const mem=e.memory.buffer, name=Buffer.from(mem,np,nl).toString();
      const f=files.get(name);
      if(op===1){
        if(fail && name.startsWith("smp-")){fail=false;failures++;return -1}
        const b=Buffer.from(new Uint8Array(mem,dp,len));files.set(name,b);
        if(name.startsWith("smp-"))writes.push([name,b.readUInt32LE(),b.length>8?b.readInt16LE(8):null]);
        return 0;
      }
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
  function audio(count=1,value=0){
    while(count--){
      new Float32Array(e.memory.buffer,e.vibe_wasm_io(),128).fill(value);
      e.vibe_wasm_audio(128,1);
    }
  }
  const button=(n,down)=>e.vibe_wasm_event(3,n,+down,0,0);
  const tap=n=>{button(n,true);button(n,false)};
  const draw=()=>e.vibe_wasm_draw();
  const next=()=>{e.vibe_wasm_event(4,4,0,1,0);audio()};
  audio();tap(FX);audio();tap(INPUT);audio();draw();
  return {audio,button,tap,draw,next,writes,files,failOnce:()=>fail=true,failures:()=>failures,save:()=>e.vibe_wasm_event(18,0,0,0,0)};
}
function check(name,fn){
  try{fn();console.log("PASS",name)}catch(e){process.exitCode=1;console.error("FAIL",name,e.message)}
}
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
