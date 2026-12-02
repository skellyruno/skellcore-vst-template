import {analyzeInstrumental} from './mix_context.mjs';
// Compare each explicitly aligned stem and their actual sum, never sum dB values.
export function analyzeTracks(vocal,tracks,{confirmedAligned=false}={}){
 const valid=a=>a&&a.left instanceof Float32Array&&(a.right==null||a.right instanceof Float32Array)&&Number.isInteger(a.rate)&&a.rate>=16000&&a.rate<=192000&&a.left.length>=a.rate&&a.left.length<=30*a.rate&&(!a.right||a.right.length===a.left.length)&&Number.isSafeInteger(a.originalFrames)&&a.originalFrames>=a.left.length;
 if(!valid(vocal)||!Array.isArray(tracks)||tracks.length<1||tracks.length>4||confirmedAligned!==true)throw Error('Confirm aligned vocal plus 1–4 stems.');
 const ids=new Set(),left=new Float32Array(vocal.left.length),right=new Float32Array(left.length),reports=[];
 for(const t of tracks){if(!t||typeof t.id!=='string'||!/^[a-zA-Z0-9_-]{1,40}$/.test(t.id)||ids.has(t.id)||!valid(t.audio)||t.audio.rate!==vocal.rate||t.audio.originalFrames!==vocal.originalFrames||t.audio.left.length!==left.length)throw Error('Every stem must have a unique ID and identical export geometry.');ids.add(t.id);const a=t.audio;let energy=0;for(let i=0;i<left.length;i++){const l=a.left[i],r=a.right?a.right[i]:l;if(!Number.isFinite(l)||!Number.isFinite(r)||Math.abs(l)>8||Math.abs(r)>8)throw Error('Invalid stem samples.');left[i]+=l;right[i]+=r;energy+=l*l+r*r;}
  if(energy/(2*left.length)<1e-9){reports.push({id:t.id,status:'inactive'});continue;}
  try{const m=analyzeInstrumental(vocal,a,{confirmedAligned:true});reports.push({id:t.id,status:'measured',overlap:m.overlapTotal,priorityBand:m.priorityBand,relativeDb:m.medianBeatOverVocalDb,coactivity:m.coactivity});}catch(e){if(e.message!=='Insufficient simultaneous active signal.')throw e;reports.push({id:t.id,status:'no-coactivity'});}}
 let mix=null;try{mix=analyzeInstrumental(vocal,{left,right,rate:vocal.rate,originalFrames:vocal.originalFrames},{confirmedAligned:true});}catch(e){if(e.message!=='Insufficient simultaneous active signal.')throw e;}
 let peak=0;for(let i=0;i<left.length;i++)peak=Math.max(peak,Math.abs(left[i]),Math.abs(right[i]));
 const candidates=reports.filter(x=>x.status==='measured'&&x.priorityBand!==null&&x.overlap>.55&&x.relativeDb>-12).sort((a,b)=>(b.overlap-a.overlap)||(b.relativeDb-a.relativeDb));
 const peakDb=20*Math.log10(Math.max(peak,1e-6)),note=peakDb>=-1?'Restore combined stem headroom before changing balance.':!mix?'Combined stems lack simultaneous activity; check cancellation and routing.':candidates.length?'Audition the strongest conflicting stem first. Do not apply all suggested cuts simultaneously.':'No strong stem conflict detected by these coarse metrics.';
 return {schema:'skell.intelligence.multitrack.v1',tracks:reports,combined:mix?{overlap:mix.overlapTotal,relativeDb:mix.medianBeatOverVocalDb,priorityBand:mix.priorityBand}:null,combinedPeakDb:peakDb,priorityTrack:peakDb>=-1||!mix?null:candidates[0]?.id??null,note,diagnosticOnly:true,executed:false};
}
