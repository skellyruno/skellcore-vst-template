// Reviewable chain recommendations in physical units. No VST/automation IDs.
const valid=(x,a,b)=>typeof x==='number'&&Number.isFinite(x)&&x>=a&&x<=b;
const limit=(x,a,b)=>Math.min(b,Math.max(a,x));
export function recommendChain(m,{instrumental=null,tempo=null}={}){
 if(!m||!valid(m.rmsDb,-120,30)||!valid(m.peakDb,m.rmsDb,30)||!valid(m.dynamicDb,0,120)||!valid(m.correlation,-1,1)||!valid(m.sibilanceDb,-120,120))throw Error('A current measured vocal profile is required.');
 const stages=[],notes=[];const stage=(kind,reason,settings,productId)=>stages.push({kind,reason,settings,productId,target:kind==='instrumental-ducking'?'instrumental':'vocal',requiresListening:true});
 if(m.peakDb>=-1){stage('input-trim','Restore sample-peak headroom before adding effects.',{gainDb:limit(-6-m.peakDb,-36,0)},'skell:preset');notes.push('Re-measure after gain changes; downstream settings are not calibrated until then.');return {schema:'skell.intelligence.chain-advice.v1',status:'remeasure',stages,notes,diagnosticOnly:true,requiresNativeValidation:true,executed:false};}
 // Coarse measurement alone cannot identify rumble, pitch/key, or true sibilance.
 if(m.sibilanceDb>-4)stage('deess','Elevated high-band proxy. Check consonants first; tune the detector by ear.',{maxReductionDb:2},'skell:deess');
 if(m.dynamicDb>10)stage('compression','Active-level variation warrants gentle control.',{thresholdDb:limit(m.rmsDb+3,-42,-10),ratio:2,attackMs:15,releaseMs:120,makeupDb:0},'skell:preset');
 if(m.correlation<0)stage('mono-check','Negative correlation: inspect stereo polarity and compatibility.',{},'skell:preset');
 if(instrumental&&valid(instrumental.overlapTotal,0,1)&&instrumental.overlapTotal>.55&&Number.isInteger(instrumental.priorityBand)&&instrumental.priorityBand>=0&&instrumental.priorityBand<5){stage('instrumental-ducking','Audition a small reduction in the instrumental, not a blanket vocal boost.',{bandIndex:instrumental.priorityBand,maxReductionDb:2},'skell:spacer');}
 if(tempo&&valid(tempo.bpm,30,300)&&tempo.confirmed===true){stage('optional-tempo-delay','Optional creative effect, not a corrective requirement.',{timeMs:30000/tempo.bpm,wetPercent:instrumental?.overlapTotal>.55?8:12,feedbackPercent:20},'skell:delay');}
 if(!stages.length)notes.push('No measured reason for a corrective effect chain. Keep the dry signal and audition in context.');
 notes.push('These are conservative listening seeds, not measured DSP optimization or installed-plugin control.');
 return {schema:'skell.intelligence.chain-advice.v1',status:'advisory',stages,notes,diagnosticOnly:true,requiresNativeValidation:true,executed:false};
}
