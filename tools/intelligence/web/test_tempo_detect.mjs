import assert from 'node:assert/strict';
import {detectTempo} from './tempo_detect.mjs';
let count=0;const check=(v,msg)=>{assert.ok(v,msg);count++;};
function pulse(rate,bpm,{seconds=16,anti=false,irregular=false,noise=0,accent=false}={}){
 const l=new Float32Array(rate*seconds),r=new Float32Array(l.length);let seed=19,t=.13,k=0;
 const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)*2-1;
 for(let i=0;i<l.length;i++)l[i]=noise*rnd();
 while(t<seconds-.1){const s=Math.round(t*rate);for(let i=0;i<rate*.055&&s+i<l.length;i++)l[s+i]+=(accent&&k%4===0?.7:.3)*Math.exp(-i/(rate*.012))*Math.sin(2*Math.PI*90*i/rate);t+=irregular?.18+(.9*(rnd()+1)/2):60/bpm;k++;}
 for(let i=0;i<l.length;i++)r[i]=anti?-l[i]:l[i];return {left:l,right:r,rate};
}
for(const rate of [16000,44100,48000,96000,192000])for(const bpm of [70,90,120,140,174]){const a=pulse(rate,bpm,{noise:.005,accent:true,anti:true});const before=a.left.slice();const q=detectTempo(a);check(q.candidates.some(x=>Math.abs(x.bpm-bpm)<1.5),`${rate} ${bpm}: ${JSON.stringify(q)}`);check(q.requiresConfirmation===true&&q.diagnosticOnly===true);check(a.left.every((x,i)=>x===before[i]));}
const a=pulse(24000,120);const silent={...a,left:new Float32Array(a.left.length),right:null};check(detectTempo(silent).status==='uncertain');const tone={...silent,left:Float32Array.from(silent.left,(_,i)=>.1*Math.sin(2*Math.PI*440*i/24000))};check(detectTempo(tone).status==='uncertain');check(detectTempo(pulse(24000,120,{irregular:true})).status==='uncertain');check(detectTempo(a).candidates.length>=2);assert.throws(()=>detectTempo({...a,left:a.left.subarray(0,10)}));count++;a.left[0]=NaN;assert.throws(()=>detectTempo(a));count++;
console.log(`${count} tempo assertions passed`);
