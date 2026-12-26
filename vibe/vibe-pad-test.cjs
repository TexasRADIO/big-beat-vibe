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
  const ev=(type,id,down=1,value=0,p=0)=>e.vibe_wasm_event(type,id,down,value,p);
  function read(input=false){
    if(input)new Float32Array(e.memory.buffer,e.vibe_wasm_io(),128).fill(.5);
    e.vibe_wasm_audio(128,+input);e.vibe_wasm_draw();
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
  function strip(lane){
    const at=e.vibe_wasm_stage_draw()+((130+42*lane)*1280+16)*2;
    return Array.from(new Uint16Array(e.memory.buffer,at,168));
  }
  function audio(){
    e.vibe_wasm_audio(128,0);
    const io=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),768);
    return [...io.slice(256,384),...io.slice(512,640)];
  }
  const baseRGB=i=>new Uint32Array(e.memory.buffer,e.vibe_wasm_leds(),16)[i];
  const baseLevel=i=>new Float32Array(e.memory.buffer,e.vibe_wasm_leds()+64,16)[i];
  return {baseRGB,baseLevel,param:i=>e.vibe_wasm_param_value(i),audio,strip,rgb,peak,read,tap,press,release,go,all,four,save,level,ev};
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
// Each case describes physical pad order independently of the firmware mapper.
// Wide grids retain their complete 16-step rows, then use the right-hand strip.
for(const [w,h,bar,place] of [
 [20,4,0,(x,y)=>x<16?[y,x]:[4,4*y+x-16]],
 [20,4,3,(x,y)=>x<16?[y,48+x]:[4,48+4*y+x-16]],
 [32,4,0,(x,y)=>[2*y+(x>>4),x%16]],
 [24,4,0,(x,y)=>x<16?[y,x]:[4+(y>>1),8*(y%2)+x-16]],
 [8,4,2,(x,y)=>[0,32+8*y+x]],
 [4,16,0,(x,y)=>[0,4*y+x]],
 [12,8,0,(x,y)=>[(12*y+x)>>5,(12*y+x)%32]],
 [5,5,0,(x,y)=>[(5*y+x)>>4,(5*y+x)%16]],
 [1,128,0,(x,y)=>[y>>6,y%64]],
 [128,1,0,(x,y)=>[x>>4,x%16]]
]){
 check(w+'x'+h+' bar '+(bar+1)+' every pad has one distinct step and lamp',()=>{
  const r=rig(w,h);r.four();r.go(bar);
  const expected=r.all(),seen=new Set();
  for(let i=0;i<w*h;i++){
   const [lane,step]=place(i%w,Math.floor(i/w));
   const j=((step>>4)*11+lane)*16+(step&15);
   assert(!seen.has(j));seen.add(j);
   r.press(i);r.release(i);
   expected[j]=({0:1,1:3,3:0})[expected[j]];
   assert.notEqual(r.rgb(i),0,'unmapped pad '+i);
   assert(Math.abs(r.level(i)-({0:0,1:.4,3:1})[expected[j]])<.001,'lamp '+i);
  }
  assert.deepEqual(r.all(),expected);
  assert.deepEqual(r.save().all(),expected);
 });
}
if(process.argv.includes('--all-grids'))check('all rectangular SDK layouts, 16 to 128 pads',()=>{
 let shapes=0,pressed=0;
 for(let w=1;w<=128;w++)for(let h=Math.ceil(16/w);w*h<=128;h++){
  const r=rig(w,h);r.four();
  const before=r.all();
  for(let i=0;i<w*h;i++){
   const old=r.level(i);
   assert(r.rgb(i)!==0,w+'x'+h+' missing address '+i);
   r.press(i);r.release(i);
   assert.notEqual(old,r.level(i),w+'x'+h+' unchanged lamp '+i);
   pressed++;
  }
  const after=r.all();
  assert.equal(after.filter((x,i)=>x!==before[i]).length,w*h,w+'x'+h+' overlapping edits');
  shapes++;
 }
 console.log(shapes+' layouts, '+pressed+' individual pad edits');
});
check('20x4 playhead crosses the strip and selection stays in the last bank',()=>{
 const r=rig(20,4);r.four();
 r.ev(ENC,4,0,10);assert.equal(r.read()[6],10);
 r.press(0);r.release(0);assert.equal(r.read()[6],6);
 r.press(16);r.release(16);assert.equal(r.read()[6],10);
 r.tap(23);
 const seen=new Set();
 for(let i=0;i<1500&&seen.size<16;i++){
  const step=r.read()[7]&15;
  if(seen.has(step))continue;
  seen.add(step);
  const lit=[];
  for(let j=0;j<80;j++)if(r.rgb(j)===0xffffff&&r.level(j)===1)lit.push(j);
  const expected=[step,20+step,40+step,60+step,16+20*(step>>2)+(step%4)];
  assert.deepEqual(lit,expected.sort((a,b)=>a-b));
 }
 assert.equal(seen.size,16);
});
// Overlapping taps should produce the same beat as separate taps. A
// second press takes knob focus before the first pad has been released.
for(const [w,h] of [[4,4],[8,8],[8,16],[16,8],[20,4]]){
 check(w+'x'+h+' overlapping taps including reverse release',()=>{
  const r=rig(w,h);r.four();
  const before=r.all(),expected=before.slice();
  const ids=Array.from({length:w*h},(_,i)=>i);
  for(let round=0;round<3;round++){
   for(const id of ids)r.ev(PAD,id,1,.75);
   for(const id of round===1?[...ids].reverse():ids)r.ev(PAD,id,0);
   r.read();
   for(const id of ids){
    const row=Math.floor(id/w),x=id%w;
    const lane=w===20&&x>=16?4:w>=16?row:w===8?id>>6:0;
    const step=w===20&&x>=16?4*row+x-16:w>=16?x:id%64;
    const j=((step>>4)*11+lane)*16+(step%16);
    expected[j]=({0:1,1:3,3:0})[expected[j]];
   }
   assert.deepEqual(r.all(),expected);
  }
  assert.deepEqual(r.save().all(),before);
 });
}
check('a chord spanning bars is one undo and redo',()=>{
 const r=rig(8,8);r.four();
 const before=r.all();
 for(const id of [0,17,34,51])r.press(id);
 for(const id of [34,17,51,0])r.release(id);
 const after=r.all();
 assert.equal(after.filter((x,i)=>x!==before[i]).length,4);
 r.tap(19);r.tap(4);assert.deepEqual(r.all(),before);
 r.tap(4);assert.deepEqual(r.all(),after);
});
check('moving a knob before the next press keeps the first step plain',()=>{
 const r=rig(4,4);r.tap(15);
 const row=r.read().slice(19,35),i=row.indexOf(1),j=row.indexOf(0);
 assert(i>=0&&j>=0);
 r.press(i);r.ev(ENC,1,0,2);r.read();r.press(j);r.release(i);r.release(j);
 const after=r.read();
 assert.equal(after[19+i],1);assert.equal(after[19+j],1);
});
check('two Stage fingers keep the same edits as individual taps',()=>{
 const r=rig(4,4),ref=rig(4,4);
 const cells=[0,4];
 for(const id of cells){ref.press(id);ref.release(id)}
 for(const id of cells)r.ev(19,0,1,110*4096+210+62*id,id);
 // The SDK pointer id is the fifth event argument.
 for(const id of cells)r.ev(19,2,0,0,id);
 assert.deepEqual(r.read().slice(19,35),ref.read().slice(19,35));
});
if(process.argv.includes('--all-grids'))check('randomised overlapping pad groups match one-at-a-time edits',()=>{
 let seed=539,edits=0;
 function pick(n){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return Math.floor(seed*n/4294967296)}
 for(const [w,h] of [[4,4],[8,8],[16,8],[8,16],[20,4]]){
  const a=new Map(),b=new Map(),r=rig(w,h,a),ref=rig(w,h,b);r.four();ref.four();
  for(let group=0;group<128;group++){
   const pool=Array.from({length:w*h},(_,i)=>i),held=[];
   const count=2+pick(9);
   for(let j=0;j<count;j++){
    const id=pool.splice(pick(pool.length),1)[0],v=(1+pick(127))/127;
    held.push(id);r.ev(PAD,id,1,v);ref.ev(PAD,id,1,v);ref.ev(PAD,id,0);
    if(pick(3)===0)r.read();
    edits++;
   }
   while(held.length)r.ev(PAD,held.splice(pick(held.length),1)[0],0);
   r.read();ref.read();
   if(group%16===15)assert.deepEqual(r.all(),ref.all());
  }
  assert.deepEqual(r.save().all(),ref.save().all());
  // Overlapping gestures include extra draw ticks. An autosave can
  // advance the generation at +8, changing its CRC even on equal sets.
  // Check both CRCs before comparing every other byte. No chain or mix
  // extension is expected in this fixture (bb_store.c, BB_STORE_HEAD).
  const contents=files=>{
   const set=files.get('set');
   assert.equal(set.length,20+set.readUInt32LE(12));
   const crcInput=Buffer.concat([set.subarray(0,16),set.subarray(20)]);
   let crc=0xffffffff;
   for(const byte of crcInput){
    crc^=byte;
    for(let i=0;i<8;i++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);
   }
   assert.equal((~crc)>>>0,set.readUInt32LE(16),'invalid saved set CRC');
   return Buffer.concat([set.subarray(0,8),set.subarray(12,16),set.subarray(20)]);
  };
  assert.deepEqual(contents(a),contents(b),w+'x'+h+' saved content differs');
 }
 console.log(edits+' random edits in 640 groups');
});
// A paused host can deliver a large automation burst before its next audio call.
function flood(r){
 // Interleave relative moves to keep the queue full even with fader coalescing.
 for(let i=0;i<512;i++){r.ev(17,i%11,0,(i%128)/127);r.ev(19,3,0,1)}
}
check('STOP survives a full automation queue',()=>{
 const r=rig(4,4);
 for(let pass=0;pass<4;pass++){
  assert.equal(r.tap(23)[5],1);
  flood(r);assert.equal(r.tap(22)[5],0);
 }
});
check('pad release survives a full automation queue',()=>{
 const r=rig(4,4),i=r.read().slice(19,35).indexOf(1);
 assert(i>=0);r.press(i);flood(r);
 assert.equal(r.release(i)[19+i],3);
 r.press(i);assert.equal(r.release(i)[19+i],0);
});
check('older releases cannot crowd out the current step or STOP',()=>{
 const r=rig(16,8);r.four();r.tap(23);
 const i=r.read().slice(19,35).indexOf(1);assert(i>=0);
 for(let k=16;k<128;k++)r.ev(PAD,k,1,.5);
 r.ev(PAD,i,1,.5);flood(r);
 for(let k=16;k<128;k++)r.ev(PAD,k,0);
 for(let k=0;k<12;k++)r.ev(BTN,22,1);
 const b=r.release(i);assert.equal(b[5],0);assert.equal(b[19+i],3);
});
check('sample release survives a full automation queue',()=>{
 const files=new Map(),r=rig(4,4,files);
 r.tap(14);r.tap(5);r.ev(BTN,21,1);
 for(let i=0;i<8;i++)r.read(true);
 flood(r);r.ev(BTN,21,0);r.read();r.read();
 assert.equal(files.get('smp-00')?.readUInt32LE(),1024);
});
check('all 128 serial taps still fit between two audio calls',()=>{
 const r=rig(16,8);r.four();
 const before=r.all();
 for(let id=0;id<128;id++){r.ev(PAD,id,1,.8);r.ev(PAD,id,0)}
 r.read();
 assert.equal(r.all().filter((v,i)=>v!==before[i]).length,128);
});
for(const order of ['spr','srp','psr','prs','rsp','rps']){
 check('full queue honours transport, step and sample in order '+order,()=>{
  const files=new Map(),r=rig(4,4,files);
  r.tap(14);r.tap(5);r.tap(23);
  const i=r.read().slice(19,35).indexOf(1);assert(i>=0);
  r.ev(BTN,21,1);r.ev(PAD,i,1,.7);
  for(let n=0;n<8;n++)r.read(true);
  flood(r);
  for(const key of order){
   if(key==='s')for(let j=0;j<8;j++)r.ev(BTN,22,1);
   if(key==='p')r.ev(PAD,i,0);
   if(key==='r')r.ev(BTN,21,0);
  }
  const after=r.read(true);r.read();
  assert.equal(after[5],0);assert.equal(after[19+i],3);
  assert.equal(files.get('smp-00')?.readUInt32LE(),1024);
 });
}
// Compare complete saved sets after the same movements with and without
// audio callbacks in between. Always use the public Stage and fader events.
function mix(move,serial){
 const files=new Map(),r=rig(4,4,files);
 const send=(...args)=>{r.ev(...args);if(serial)r.read()};
 move(send);r.read();r.save();return files.get('set');
}
function sameMix(move){
 assert(mix(move,false).equals(mix(move,true)),'burst changed saved mixer levels');
}
check('eleven simultaneous fader sweeps keep their final levels',()=>{
 sameMix(send=>{
  for(let i=0;i<80;i++)for(let j=0;j<11;j++)send(17,j,0,((3*i+11*j)%128)/127);
 });
});
check('Stage taps and finger jitter preserve levels, and two drags follow their own rows',()=>{
 const r=rig(4,4);
 const touch=(p,id,x,y)=>r.ev(19,id,+(id!==2),4096*y+x,p);
 touch(0,0,540,40);touch(0,2,540,40);r.read();
 for(let i=0;i<2;i++)r.ev(17,i,0,0);
 r.read();
 const off=[r.strip(0)[0],r.strip(1)[0]];
 function levels(a,b){
  r.read();
  for(const [i,v] of [a,b].entries())
   assert.equal(r.strip(i).filter(px=>px!==off[i]).length,Math.floor(168*v/127),'row '+i);
 }
 r.ev(17,0,0,32/127);r.ev(17,1,0,96/127);levels(32,96);
 touch(1,0,615,120);touch(2,0,130,172);levels(32,96);
 touch(1,1,617,120);touch(2,1,128,172);levels(32,96);
 touch(1,1,1099,161);touch(2,1,42,130);levels(95,33);
 touch(1,1,615,120);touch(2,1,130,172);levels(32,96);
 touch(1,2,615,120);touch(2,2,130,172);
});
check('Stage mixer drag ends at the last pointer position',()=>{
 sameMix(send=>{
  send(19,0,1,32*4096+580);send(19,2,0);
  // Start with room to move. At saturation the 600 serial draws would
  // trigger an extra autosave and correctly advance the save counter.
  send(17,1,0,.125);
  send(19,0,1,155*4096+200);
  for(let i=0;i<600;i++)send(19,1,1,155*4096+200+i);
  send(19,2,0);
 });
});
// Stage wheel events carry no pointer position. A side level strip can
// target a drum without selecting it, until another surface selects a drum.
for(const split of [false,true])for(const via of ['panel','host','grid','step','hidden','strip']){
 check('wheel follows '+via+' split='+split,()=>{
  const h=rig(16,8),touch=(x,y)=>{h.ev(19,0,1,y*4096+x);h.ev(19,2,0)};
  for(let j=0;j<11;j++)h.ev(17,j,0,0);
  h.read();
  touch(38,130+42*5);h.read();
  const off=Array.from({length:11},(_,i)=>h.strip(i));
  if(via==='panel')h.ev(ENC,4,0,1);
  if(via==='host')h.ev(10,135,1,4);
  if(via==='grid'){h.ev(PAD,32,1,.8);h.ev(PAD,32,0)}
  if(via==='step')touch(221,110+42*4);
  if(via==='hidden'){h.ev(19,9,0);h.ev(19,8,0)}
  if(split)h.read();
  h.ev(19,3,0,67);h.read();
  const target={panel:1,host:3,grid:2,step:4,hidden:0,strip:5}[via];
  if(via!=='strip')assert.equal(h.read()[6],target,'fixture selection');
  const changed=off.flatMap((pixels,j)=>h.strip(j).some((x,i)=>x!==pixels[i])?[j]:[]);
  assert.deepEqual(changed,[target]);
 });
}
check('wheel notches add up between audio calls and respect saturation',()=>{
 sameMix(send=>{
  send(17,0,0,.5);
  for(const delta of [3,5,6,90,-2,-8,-6])send(19,3,0,delta);
 });
});
check('wheel and absolute levels stay in order',()=>{
 sameMix(send=>{
  for(let i=0;i<18;i++){
   send(17,0,0,i/20);send(19,3,0,2);send(17,0,0,.2);send(19,3,0,-3);
  }
 });
});
check('Stage strips match all eleven final values through ring wrap',()=>{
 const r=rig(4,4);
 for(let j=0;j<11;j++)r.ev(17,j,0,0);
 r.read();
 const off=Array.from({length:11},(_,j)=>r.strip(j)[0]);
 for(let block=0;block<65;block++){
  for(let i=0;i<60;i++)for(let j=0;j<11;j++)
   r.ev(17,j,0,((block*7+i+13*j)%128)/127);
  r.read();
  if(block%8===0)for(let j=0;j<11;j++){
   const v=(block*7+59+13*j)%128;
   assert.equal(r.strip(j).filter(px=>px!==off[j]).length,Math.floor(168*v/127));
  }
 }
});
check('fader flood leaves room for steps and wheel adjusts the selected lane',()=>{
 const r=rig(4,4),row=r.read().slice(19,35),i=row.indexOf(0);
 assert(i>=0);
 r.ev(17,3,0,0); // a tap no longer sets the level to zero
 r.ev(19,0,1,(130+42*3)*4096+16);r.ev(19,2,0);r.read();
 const off=r.strip(3)[0];
 for(let k=0;k<1000;k++)r.ev(17,3,0,.5);
 for(const d of [30,60,-4,-2])r.ev(19,3,0,d);
 r.ev(PAD,i,1,.5);r.ev(PAD,i,0);
 assert.equal(r.read()[19+i],1);
 assert.equal(r.strip(3).filter(px=>px!==off).length,Math.floor(168*121/127));
});
// SDK SAVE can arrive after the final input with no further audio callback.
// Compare the actual project bytes, including velocity, then boot a fresh copy.
function immediate(edit,flush){
 const files=new Map(),r=rig(4,4,files);
 edit(r);
 if(flush)r.read();
 r.ev(SAVE,0,0);
 const saved=new Map(files);
 assert(saved.has('set'));
 const copy=rig(4,4,new Map(saved));
 const before=copy.read().slice(1);
 r.read();
 assert.deepEqual(r.read().slice(1),before,'next audio block applied an edit after SAVE');
 return saved;
}
for(const [name,edit] of [
 ['pad and exact velocity',r=>{const i=r.read().slice(19,35).indexOf(0);r.ev(PAD,i,1,.23);r.ev(PAD,i,0)}],
 ['last accent release',r=>{const i=r.read().slice(19,35).indexOf(1);r.press(i);r.ev(PAD,i,0)}],
 ['fader and wheel',r=>{r.ev(17,0,0,.15);r.ev(19,3,0,4)}],
 ['Stage step',r=>{r.ev(19,0,1,110*4096+220,1);r.ev(19,2,0,0,1)}],
 ['sample release',r=>{
   r.tap(14);r.tap(5);r.ev(BTN,21,1);
   for(let n=0;n<8;n++)r.read(true);
   r.ev(BTN,21,0);
 }]
])check('immediate host SAVE includes '+name,()=>{
 const reference=immediate(edit,true);
 if(name==='sample release')assert.equal(reference.get('smp-00')?.readUInt32LE(),1024);
 assert.deepEqual(immediate(edit,false),reference);
});
check('SAVE during playback never advances or replays queued edits',()=>{
 const a=rig(4,4),b=rig(4,4);
 let peak=0;
 for(const r of [a,b])r.tap(23);
 for(let i=0;i<1500;i++){
  if(i%113===0){
   for(const r of [a,b]){
    r.ev(17,0,0,.45);r.ev(19,3,0,8);
    r.ev(PAD,4,1,.42);r.ev(PAD,4,0);
   }
   a.ev(SAVE,0,0);
  }
  const out=a.audio();
  assert.deepEqual(out,b.audio(),'audio changed at block '+i);
  for(const x of out)peak=Math.max(peak,Math.abs(x));
 }
 assert(peak>.01);
});
check('immediate SAVE consumes releases even after a full queue',()=>{
 const files=new Map(),r=rig(4,4,files);
 const i=r.read().slice(19,35).indexOf(1);assert(i>=0);
 r.ev(PAD,i,1,.8);flood(r);r.ev(PAD,i,0);
 r.ev(SAVE,0,0);assert(files.has('set'));
 assert.equal(rig(4,4,files).read()[19+i],3);
 assert.equal(r.read()[19+i],3);
});
for(const [cols,rows] of [[4,4],[8,8],[16,8]])for(const release of ['stage hide','pad up','finger up']){
 check(cols+'x'+rows+' '+release+' preserves the other owner of the same step',()=>{
  const r=rig(cols,rows);r.tap(15);
  const i=r.read().slice(19,35).indexOf(1);assert(i>=0);
  const stage=(id,p=0)=>{r.ev(19,id,+(id===0),116*4096+214+62*i,p);r.read()};
  if(release==='finger up'){stage(0);stage(0,1);stage(2)}
  else {r.press(i);stage(0);if(release==='stage hide')stage(9);else r.release(i)}
  assert.equal(r.read()[19+i],1,'step accented while still held');
  r.ev(ENC,1,0,2);r.read();
  if(release==='stage hide')r.release(i);else stage(2,+(release==='finger up'));
  assert.equal(r.read()[19+i],1,'edit changed plain hit');
  r.press(i);r.release(i);assert.equal(r.read()[19+i],3,'fresh tap should accent once');
 });
}
check('display holds a step through Stage close and a full queue',()=>{
 const r=rig(4,4);r.tap(15);
 const i=r.read().slice(19,35).indexOf(1);assert(i>=0);
 r.ev(16,0,1,(120+59*(i>>3))*512+35+57*(i%8));r.read();
 r.ev(19,0,1,116*4096+214+62*i,2);r.read();
 r.ev(19,9,0);assert.equal(r.read()[19+i],1);
 r.ev(ENC,1,0,2);r.read();
 for(let j=0;j<512;j++)r.ev(19,3,0,1);
 r.ev(16,2,0);assert.equal(r.read()[19+i],1);
 r.press(i);assert.equal(r.release(i)[19+i],3);
});
check('an earlier pad release cannot finish a later Stage edit on the same step',()=>{
 const r=rig(4,4);r.tap(15);
 const row=r.read().slice(19,35),i=row.indexOf(1),j=row.indexOf(0);
 assert(i>=0&&j>=0);
 r.press(i);r.press(j);r.release(j);
 r.ev(19,0,1,116*4096+214+62*i,2);r.read();
 assert.equal(r.release(i)[19+i],3);
 r.ev(ENC,1,0,2);r.read();r.ev(19,2,0,0,2);
 assert.equal(r.read()[19+i],3);
 r.press(i);assert.equal(r.release(i)[19+i],0);
});

// REC held on Sound writes automation. Once released, Pitch must return
// to editing the drum, even if Audio In was opened while holding REC.
for(const destination of ['Sound','Audio In','Rolls over Audio In','Help over Audio In'])
for(const busy of [false,true])check('automation ends over '+destination+', queue full='+busy,()=>{
 const r=rig(4,4);
 r.tap(10);r.tap(23);
 const pitch=()=>r.param(0);
 const initial=pitch(),dir=initial<100?5:-5;
 r.ev(BTN,21);r.ev(ENC,0,0,dir);r.read();
 assert.equal(pitch(),initial,'automation changed the base pitch');
 if(destination!=='Sound'){
  r.tap(14);r.tap(5);
  if(destination.startsWith('Rolls')){r.tap(19);r.tap(5)}
  if(destination.startsWith('Help'))r.tap(17);
 }
 if(busy)flood(r);
 r.ev(BTN,21,0);r.read();
 if(destination!=='Sound'){r.tap(16);r.tap(10)}
 r.ev(ENC,0,0,dir);r.read();
 assert.notEqual(pitch(),initial,'Pitch still writing automation after REC release');
});


check('repeated REC after switching to input cannot replace a sample during automation',()=>{
 const files=new Map(),r=rig(4,4,files);
 r.tap(10);r.tap(23);r.ev(BTN,21);r.ev(ENC,0,0,3);r.read();
 r.tap(14);r.tap(5);r.ev(BTN,21);
 for(let i=0;i<8;i++)r.read(true);
 r.ev(BTN,21,0);r.read();r.read();
 assert(!files.has('smp-00'),'repeated down armed the sampler');
 r.ev(BTN,21);for(let i=0;i<8;i++)r.read(true);
 r.ev(BTN,21,0);r.read();r.read();
 assert.equal(files.get('smp-00')?.readUInt32LE(),1024);
});
check('repeated REC after switching to Sound cannot steal a sample release',()=>{
 const files=new Map(),r=rig(4,4,files);
 r.tap(23);r.tap(14);r.tap(5);r.ev(BTN,21);
 for(let i=0;i<8;i++)r.read(true);
 r.tap(10);r.ev(BTN,21);r.ev(BTN,21,0);r.read();r.read();
 assert(files.has('smp-00'));
 const pitch=r.param(0);r.ev(ENC,0,0,pitch<100?5:-5);r.read();
 assert.notEqual(r.param(0),pitch);
});


// Stage or the host can choose the drum before audio has consumed it.
// Compare the entire grid and its lights, including wide multi-drum banks.
for(const [w,h] of [[4,4],[8,8],[16,8],[8,16]])for(const from of ['Stage','host','cell']){
 check(w+'x'+h+' '+from+' selection then immediate step entry',()=>{
  function run(paced,how){
   const r=rig(w,h),{ev,read}=r;
   r.tap(15);
   const before=read();
   if(from==='host')ev(10,135,1,11);
   else{
    ev(19,0,1,4096*(110+42*10)+(from==='cell'?350:55));
    ev(19,2,0,0);
   }
   if(paced)read();
   switch(how){
    case 'pad':ev(PAD,0,1,.71);ev(PAD,0,0);break;
    case 'B':ev(ENC,5,0,1);break;
    case 'DATA':ev(BTN,24,1);ev(BTN,24,0);break;
    case 'screen':ev(16,0,1,512*110+28);ev(16,2,0,512*110+28);break;
   }
   const after=read();
   const target=how==='pad'?(w===16?3:w*h===128?9:10):10;
   assert.equal(after[6],target,how+' drum');
   for(let i=0;i<11;i++)assert.equal(before[19+i*25]!==after[19+i*25],i===target,how+' lane '+i);
   return [after.slice(10),Array.from({length:w*h},(_,i)=>[r.rgb(i),r.level(i)])];
  }
  for(const how of ['pad','B','DATA','screen'])assert.deepEqual(run(false,how),run(true,how),how);
 });
}

// LIVE uses the same four colour groups on the SDK's base and grid LED buses.
// Exercise every pad through Stage takeover, MIDI pressure and late releases.
for(const [w,h] of [[4,4],[8,8],[16,8],[8,16]]){
 check(w+'x'+h+' LIVE colours, pressure, shared touch and release behind MENU',()=>{
  const r=rig(w,h);r.tap(15);r.tap(4);
  const expect=(i,level)=>{
   const c=[0xd1438e,0xffe800,0xffffff,0x0362b1][i>>2];
   assert.equal(r.rgb(i),c,'LIVE pad '+i);
   assert.equal(r.baseRGB(i),c);
   assert.equal(r.baseLevel(i),r.level(i));
   assert(Math.abs(r.level(i)-level)<.001,'pad '+i+' expected '+level+' got '+r.level(i));
  };
  for(let i=0;i<16;i++)expect(i,.25);
  for(let i=16;i<w*h;i++)assert.equal(r.level(i),0);
  for(let i=0;i<16;i++){
   r.press(i,1);expect(i,1);
   const pressure=v=>{r.ev(5,0,1,0,0xa0|((36+i)<<8)|(v<<16));r.read()};
   pressure(64);expect(i,.4+.6*64/127);
   r.ev(19,0,1,650*4096+43+78*i,2);r.read();expect(i,1);
   r.ev(19,2,0,0,2);r.read();expect(i,.4+.6*64/127);
   pressure(0);expect(i,.4);
   pressure(127);expect(i,1);
   r.tap(19);r.tap(17);r.release(i);
   for(let j=0;j<w*h;j++)assert.equal(r.level(j),0,'inactive menu help');
   r.tap(17);r.tap(19);expect(i,.25);
   r.press(i,1);r.tap(17);r.release(i);expect(i,.25);r.tap(17);
  }
 });
}

for(const [w,h] of [[4,4],[8,8],[16,8],[8,16]]){
 check(w+'x'+h+' ROLLS per-pad and shared aftertouch, LED takeover and release',()=>{
  const r=rig(w,h);r.tap(19);r.tap(5);
  const midi=m=>{r.ev(5,0,1,0,m);r.read()};
  const poly=(i,v)=>midi(0xa9|((36+i)<<8)|(v<<16));
  const light=(i,v)=>{
   const expected=v ? .4+.6*v/127 : .25;
   assert.equal(r.rgb(i),0xd1438e);
   assert.equal(r.baseLevel(i),r.level(i));
   assert(Math.abs(r.level(i)-expected)<.001,'drum '+i+' expected '+expected+' actual '+r.level(i));
  };
  for(let i=0;i<11;i++)r.press(i,.5);
  for(let i=0;i<11;i++){
   poly(i,64);
   for(let j=0;j<11;j++)light(j,i===j?96:64);
   poly(i,0);light(i,64);
  }
  midi(0xd9|(127<<8));
  for(let i=0;i<11;i++)light(i,127);
  midi(0xd9);
  for(let i=0;i<11;i++)light(i,64);
  r.ev(19,0,1,582*4096+700,3);r.ev(19,2,0,0,3);
  r.ev(19,0,1,300*4096+583,3);r.read();light(4,55);
  poly(4,127);light(4,55);
  r.ev(19,2,0,0,3);r.read();light(4,127);
  for(let i=0;i<11;i++)r.release(i);
  midi(0xd9|(127<<8));
  for(let i=0;i<11;i++)light(i,0);
  r.press(4,.5);light(4,64);r.release(4);
 });
}

// Kit overview, both the small strip and the full grid. Compare stored edits
// and stopped preview with an actual pad, including a quiet pre-existing hit.
for(const [w,h] of [[4,4],[8,8],[16,8]]) {
 check(w+'x'+h+' kit touch holds, auditions and edits exactly like a step pad',()=>{
  function run(screen,edit=true){
   const files=new Map(),r=rig(w,h,files);
   const i=r.read().slice(19,35).findIndex(x=>!x);
   assert(i>=0);
   const xy=w===4?512*200+18+29*i:512*78+72+26*i;
   r.press(i,.22);r.release(i);
   for(let j=0;j<100;j++)r.audio();
   if(screen)r.ev(16,0,1,xy);else r.ev(PAD,i,1,100/127);
   const heard=r.audio();
   r.ev(ENC,0,0,edit?4:0);r.read();
   if(screen)r.ev(16,2,0,0);else r.ev(PAD,i,0);
   r.read();
   if(edit)assert.equal(r.read()[19+i],1,'hold changed the hit');
   r.ev(ENC,1,0,-3);r.read();
   r.save();
   return {heard,set:files.get('set')};
  }
  const pad=run(false),screen=run(true);
  assert(pad.heard.some(x=>x!==0));
  assert.deepEqual(screen,pad);
  assert.notDeepEqual(screen.set,run(true,false).set);
 });
 check(w+'x'+h+' kit touch and pad share one tap, released outside the row',()=>{
  const r=rig(w,h),i=r.read().slice(19,35).findIndex(x=>!x);
  assert(i>=0);
  const xy=w===4?512*200+18+29*i:512*78+72+26*i;
  for(const state of [1,3,0]){
   r.press(i);r.ev(16,0,1,xy);r.read();r.release(i);
   r.ev(16,2,0,0);assert.equal(r.read()[19+i],state);
  }
 });
}
