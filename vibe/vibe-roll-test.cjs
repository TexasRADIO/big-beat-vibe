// SPDX-License-Identifier: GPL-3.0-only
// node tests/vibe-roll-test.cjs path/to/big-beat.wasm
const fs=require('node:fs'),assert=require('node:assert/strict');
const mod=new WebAssembly.Module(fs.readFileSync(process.argv[2]));
function run(rate,tempo,id){
 const e=new WebAssembly.Instance(mod,{env:{vibe_host_store:()=>-1,vibe_host_request:()=>0}}).exports;
 e.vibe_wasm_init(rate);
 const t=new DataView(e.memory.buffer,e.vibe_wasm_transport(),64);
 t.setInt32(0,1,true);t.setInt32(4,1,true);t.setFloat32(8,tempo,true);
 const io=new Float32Array(e.memory.buffer,e.vibe_wasm_io(),768);
 let at=0,beat=0;
 const block=(n=128)=>{
   t.setFloat64(24,beat,true);
   e.vibe_wasm_audio(n,0);at+=n;beat+=n*tempo/(60*rate);
   return io.slice(256,256+n);
 };
 for(let i=0;i<Math.ceil(rate*1.19/128);i++)block();
 e.vibe_wasm_event(19,0,1,650*4096+45+78*id,0);
 function check(){
   const period=rate*60/(tempo*(2<<id));
   assert(Number.isInteger(period));
   const x=[];while(x.length<2*period+256)x.push(...block());
   let delta=0,peak=0;
   for(let k=192;k<period+192;k++){
    delta=Math.max(delta,Math.abs(x[k]-x[k+period]));peak=Math.max(peak,Math.abs(x[k]));
   }
   assert(peak>1e-6 && delta<1e-5,'peak '+peak+' error '+delta+' at '+tempo+' bpm over '+period+' frames');
 }
 check();tempo*=1.25;t.setFloat32(8,tempo,true);check();
}
for(const [rate,bpm] of [[48000,90],[96000,80],[44100,75]])for(let i=0;i<4;i++){
 try{run(rate,bpm,i);console.log('PASS',rate,bpm,i)}catch(e){console.error('FAIL',rate,bpm,i,e.message);process.exitCode=1}
}
