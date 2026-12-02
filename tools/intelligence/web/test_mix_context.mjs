import assert from 'node:assert/strict';
import {analyzeInstrumental,tempoAdvice,referenceAdvice,instrumentalAdvice} from './mix_context.mjs';
import {analyzeVocal} from './analyze.mjs';
import {assist} from './assistant.mjs';
let n=0;const eq=(a,b)=>{assert.deepEqual(a,b);n++};const ok=a=>eq(!!a,true);const throws=f=>{assert.throws(f);n++};
for(const rate of [16000,44100,48000,96000,192000]){
    const tone=(hz,amp=.1)=>({rate,left:Float32Array.from({length:rate*2},(_,i)=>amp*Math.sin(2*Math.PI*hz*i/rate)),right:null,originalFrames:rate*2});
    const v=tone(300),b=tone(300,.2),other=tone(6500,.2),original=v.left.slice();
    const q=analyzeInstrumental(v,b,{confirmedAligned:true}),r=analyzeInstrumental(v,other,{confirmedAligned:true});
    ok(q.overlapTotal>.99);ok(q.overlapTotal>r.overlapTotal);ok(Math.abs(q.medianBeatOverVocalDb-6.0206)<.01);eq(q.coactivity,1);eq(q.delayWetSeed,.08);eq(q.diagnosticOnly,true);eq(v.left,original);
    throws(()=>analyzeInstrumental(v,b));throws(()=>analyzeInstrumental({...v,originalFrames:undefined},{...b,originalFrames:undefined},{confirmedAligned:true}));throws(()=>analyzeInstrumental(v,{...b,originalFrames:b.originalFrames+1},{confirmedAligned:true}));throws(()=>analyzeInstrumental(v,{...b,rate:rate===16000?48000:16000},{confirmedAligned:true}));
    throws(()=>analyzeInstrumental(v,tone(300,0),{confirmedAligned:true}));
    const p=analyzeVocal(v.left,null,rate),ref=analyzeVocal(other.left,null,rate),a=referenceAdvice(p,ref);ok(a.priorityBand!==null);ok(a.requiresNativeRender);eq(a.automaticPromotion,false);
    const bad={...ref,peakDb:1};ok(referenceAdvice(p,bad).notes[0].includes('headroom'));throws(()=>referenceAdvice(p,{...ref,bands:[0,0,0,0,0]}));
    b.left[0]=NaN;throws(()=>analyzeInstrumental(v,b,{confirmedAligned:true}));
}
eq(tempoAdvice(120).eighthMs,250);eq(tempoAdvice(120).dottedEighthMs,375);ok(Math.abs(tempoAdvice(140).tripletEighthMs-142.857142)<.001);throws(()=>tempoAdvice(0));throws(()=>tempoAdvice('120'));throws(()=>tempoAdvice(NaN));
const c={surface:'studio',id:'studio:1',revision:1,nowMs:5000,capabilities:['mix.preview']};
const r={schema:'skell.intelligence.instrumental-context.v1',coactiveFrames:50,vocalActiveFrames:100,instrumentalActiveFrames:75,coactivity:.5,bandOverlap:[.1,.6,.1,.05,0],bandRatioDb:[0,12,0,null,null],medianBeatOverVocalDb:8};
const m={...r,contextId:c.id,revision:c.revision,confirmedAligned:true,stage:'aligned-export',warnings:['untrusted text'],delayWetSeed:1};
eq(instrumentalAdvice(r).priorityBand,1);eq(instrumentalAdvice(r).delayWetSeed,.08);throws(()=>instrumentalAdvice({...r,bandOverlap:[1,1,1,1,1]}));throws(()=>instrumentalAdvice({...r,coactivity:1}));throws(()=>instrumentalAdvice({...r,bandRatioDb:[null,null,null,null,Infinity]}));
const a=assist('mix with my beat',{...c,instrumental:m});eq(a.status,'advice');eq(a.executed,false);eq(a.actions,[]);eq(a.instrumental.delayWetSeed,.08);ok(!a.message.includes('untrusted'));
eq(assist('mix with my beat',{...c,instrumental:{...m,revision:0}}).status,'needs-aligned-audio');eq(assist('mix with my beat',{...c,instrumental:{...m,confirmedAligned:false}}).status,'needs-aligned-audio');
eq(assist('delay divisions',c).status,'needs-tempo');eq(assist('delay divisions',{...c,tempo:{contextId:c.id,revision:1,confirmed:true,bpm:120}}).tempo.eighthMs,250);
console.log(`${n} mix context assertions passed`);

const p=analyzeVocal(Float32Array.from({length:16000},(_,i)=>.1*Math.sin(i*.1)),null,16000);throws(()=>referenceAdvice(p,{...p,sampleRate:48000}));throws(()=>referenceAdvice(p,{...p,sampleRate:undefined}));console.log('2 reference rate guards passed');
