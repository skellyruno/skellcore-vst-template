import assert from 'node:assert/strict';
import {decodeWav,compareProfiles} from './wav.mjs';
import {analyzeVocal} from './analyze.mjs';
import {assist} from './assistant.mjs';
let n=0;const check=(a,b)=>{assert.deepEqual(a,b);n++};
function wav(bits=16,type=1,channels=1){const rate=16000,align=channels*bits/8,size=rate*align;const buffer=new ArrayBuffer(44+size),v=new DataView(buffer);const text=(p,s)=>{for(let i=0;i<s.length;i++)v.setUint8(p+i,s.charCodeAt(i));};text(0,'RIFF');v.setUint32(4,36+size,true);text(8,'WAVE');text(12,'fmt ');v.setUint32(16,16,true);v.setUint16(20,type,true);v.setUint16(22,channels,true);v.setUint32(24,rate,true);v.setUint32(28,rate*align,true);v.setUint16(32,align,true);v.setUint16(34,bits,true);text(36,'data');v.setUint32(40,size,true);for(let p=44;p<buffer.byteLength;p+=bits/8){if(type===3)v.setFloat32(p,.125,true);else if(bits===16)v.setInt16(p,4096,true);else if(bits===32)v.setInt32(p,268435456,true);else if(bits===24)v.setUint8(p+2,16);}return buffer;}
for(const [bits,type] of [[16,1],[24,1],[32,1],[32,3]]){const a=decodeWav(wav(bits,type,2));check(a.left[0],.125);check(a.right[0],.125);check(a.frames,16000);check(a.rate,16000);}
const a=decodeWav(wav()),q=analyzeVocal(a.left,a.right,a.rate);check(a.right,null);check(compareProfiles(q,q).bandShareDeltaDb,[0,0,0,0,0]);check(compareProfiles(q,q).levelDeltaDb,0);
const c={surface:'website',id:'local',revision:1,nowMs:100000,metrics:{...q,contextId:'local',revision:1,stage:'offline-vocal',measuredAtMs:1}};check(assist('auto mix my vocals',c).status,'advice');check(assist('auto mix my vocals',{...c,surface:'plugin'}).status,'needs-analysis');
for(const b of [new ArrayBuffer(1),wav().slice(0,-1),wav(8),wav(16,1,3)]){assert.throws(()=>decodeWav(b));n++;}const broken=wav();new DataView(broken).setUint32(40,0xffffffff,true);assert.throws(()=>decodeWav(broken));n++;
console.log(`${n} WAV and offline context assertions passed`);

assert.throws(()=>compareProfiles(q,{...q,sampleRate:48000}));assert.throws(()=>compareProfiles({...q,sampleRate:undefined},q));console.log('2 spectral sample-rate guards passed');
