// SPDX-License-Identifier: GPL-3.0-only
// node tests/vibe-pad-test.cjs path/to/big-beat.wasm
// Read only public SDK I/O. Compare every on/accent bitmap before and after host save/reload.
const fs=require('node:fs'), assert=require('node:assert/strict');
const mod=new WebAssembly.Module(fs.readFileSync(process.argv[2]));
const BTN=3,PAD=1,ENC=4,SAVE=18,SHIFT=6,PREV=7,NEXT=8;
function rig(cols,rows,files=new Map()){
  let e,report,queries=0;
  function store(op,np,nl,dp,n){
    const m=e.memory.buffer;
    if(op===14){
      if(n<52)return -1;
      const b=new Uint8Array(m,dp,52);b.fill(0);b.set([25,cols*rows,0,0,0,1,cols,rows]);
      b.set([224,1,64,1],16);queries++;return 1;
    }
    const name=Buffer.from(m,np,nl).toString();
    if(op===1){files.set(name,Buffer.from(new Uint8Array(m,dp,n)));return 0}
    if(op===0&&files.has(name)){
      const b=files.get(name).subarray(0,n);new Uint8Array(m,dp,b.length).set(b);return b.length;
    }
    return -1;
  }
  e=new WebAssembly.Instance(mod,{env:{vibe_host_request:()=>0,vibe_host_store:store}}).exports;
  e.vibe_wasm_init(48000);
  const ev=(type,id,down=1,value=0)=>e.vibe_wasm_event(type,id,down,value,0);
  function read(){
    e.vibe_wasm_audio(128,0);e.vibe_wasm_draw();
    const p=e.vibe_wasm_editor_outbox(),size=new Uint32Array(e.memory.buffer,p,1);
    if(size[0]){
      assert.equal(size[0],285);
      report=new Uint8Array(e.memory.buffer,p+4,285).slice();size[0]=0;
    }
    return report;
  }
  function tap(b){ev(BTN,b);ev(BTN,b,0);return read()}
  function press(id,v=.75){ev(PAD,id,1,v);return read()}
  function release(id){ev(PAD,id,0);return read()}
  function go(bar){
    for(let t=0;t<4 && report[3]!==bar;t++)tap(report[3]<bar?NEXT:PREV);
    assert.equal(report[3],bar);
  }
  function all(){
    const prev=report[3],result=[];
    for(let bar=0;bar<4;bar++){
      go(bar);for(let j=0;j<11;j++)result.push(...report.slice(19+j*25,35+j*25));
    }
    go(prev);return result;
  }
  function four(){
    ev(BTN,SHIFT);
    for(let i=0;i<100&&report[4]<4;i++){ev(ENC,6,0,1);read()}
    ev(BTN,SHIFT,0);assert.equal(report[4],4,'need a four-bar groove');go(0);
  }
  function save(){ev(SAVE,0);assert(files.has('set'));return rig(cols,rows,files)}
  function level(id){return new Float32Array(e.memory.buffer,e.vibe_wasm_pad_leds()+4+128*4,128)[id]}
  read();assert(queries>0);
  function rgb(id){return new Uint32Array(e.memory.buffer,e.vibe_wasm_pad_leds()+4,128)[id]}
  function peak(){
    let max=0;
    for(let k=0;k<12;k++){
      const data=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),768);
      for(let j=0;j<128;j++)max=Math.max(max,Math.abs(data[256+j]),Math.abs(data[512+j]));
      e.vibe_wasm_audio(128,0);
    }
    return max;
  }
  return {rgb,peak,read,tap,press,release,go,all,four,save,level,ev};
}
function check(name,fn){
  try{fn();console.log('PASS',name)}catch(err){process.exitCode=1;console.error('FAIL',name,err.message.slice(0,160))}
}
for(const [w,h] of [[4,4],[8,8],[16,8],[8,16]]){
  check(w+'x'+h+' step, LED and save round trip',()=>{
    const r=rig(w,h);r.four();
    const expected=r.all();
    for(let i=0;i<w*h;i++){
      const b=w===8?(i%64)>>4:0,l=w===16?i>>4:w===8?i>>6:0;
      const j=(b*11+l)*16+(i&15);
      r.press(i);r.release(i);
      expected[j]=({0:1,1:3,3:0})[expected[j]];
      assert(Math.abs(r.level(i)-({0:0,1:.4,3:1})[expected[j]])<.001,'lamp '+i);
    }
    assert.deepEqual(r.all(),expected);
    assert.deepEqual(r.save().all(),expected);
  });
}
for(const mode of [1,2,3]){
  check('release in F'+(mode+1),()=>{
    const r=rig(4,4);
    const state=r.read(),i=state.slice(19,35).findIndex(x=>x===1);
    assert(i>=0,'missing plain hit');r.press(i);r.tap(mode);r.release(i);
    assert.equal(r.read()[19+i],3);
    assert.equal(r.save().read()[19+i],3);
  });
}
check('older release cannot take the selected sound back',()=>{
 const r=rig(16,8);r.press(0);r.press(16);assert.equal(r.read()[6],1);
 r.release(0);assert.equal(r.read()[6],1);r.release(16);
});
for(const [cols,rows,top] of [[16,8,3],[8,16,9]]){
 check(cols+'x'+rows+' stays at last bank',()=>{
   const r=rig(cols,rows);r.ev(ENC,4,0,10);assert.equal(r.read()[6],10);
   r.press(0);r.release(0);assert.equal(r.read()[6],top);
   r.press(1);r.release(1);assert.equal(r.read()[6],top);
   r.press(0);assert.equal(r.rgb(0),r.rgb(1));r.release(0);
 });
}
check('stopped preview retains velocity through save and a different second strike',()=>{
 function velocity(v){
   const r=rig(4,4),i=r.read().slice(19,35).findIndex(x=>x===0);
   assert(i>=0);r.press(i,v);const first=r.peak();r.release(i);
   const restored=r.save();restored.press(i,1-v);const again=restored.peak();
   const same=r.save();same.press(i,v);assert.equal(same.peak(),again);
   assert(first>0 && again>0);console.log("velocity",v,first,again);
   return again;
 }
 assert(velocity(.2)<velocity(.95));
});
check('hold and edit on SEQ keeps the hit plain',()=>{
 const r=rig(4,4);r.tap(15);const i=r.read().slice(19,35).findIndex(x=>x===1);
 assert(i>=0);r.press(i);r.ev(ENC,1,0,2);r.read();r.release(i);
 assert.equal(r.read()[19+i],1);
});
