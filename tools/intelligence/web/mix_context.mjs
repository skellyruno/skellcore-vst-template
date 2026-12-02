// Local-only aligned vocal/instrumental diagnostics; never mutates audio.
// Five approximate filter-bank bands, not calibrated EQ cut frequencies.
const db=p=>10*Math.log10(Math.max(p,1e-12));
const clamp=(x,a,b)=>Math.min(b,Math.max(a,x));
const percentile=(values,p)=>values.slice().sort((a,b)=>a-b)[Math.max(0,Math.ceil(values.length*p)-1)];
function geometry(a){
    if(!a||!(a.left instanceof Float32Array)||!(a.right==null||a.right instanceof Float32Array)||!Number.isInteger(a.rate)||a.rate<16000||a.rate>192000||a.left.length<a.rate||a.left.length>a.rate*30||(a.right&&a.right.length!==a.left.length))throw Error('Expected bounded mono/stereo PCM.');
}
function frameEnergy(a){
    geometry(a);
    const hop=Math.floor(a.rate*.02),coeff=[250,800,2000,5000].map(f=>1-Math.exp(-2*Math.PI*f/a.rate));
    const filters=[new Float64Array(4),new Float64Array(4)],out=[];
    for(let start=0;start<a.left.length;start+=hop){
        const n=Math.min(hop,a.left.length-start),bands=new Float64Array(5);let energy=0;
        for(let i=start;i<start+n;i++){
            const l=a.left[i],r=a.right?a.right[i]:l;
            if(!Number.isFinite(l)||!Number.isFinite(r)||Math.abs(l)>32||Math.abs(r)>32)throw Error('Invalid audio sample.');
            energy+=(l*l+r*r)/2;
            for(let ch=0;ch<2;ch++){
                const x=ch?r:l;let prev=0;
                for(let k=0;k<4;k++){const f=filters[ch][k]+=coeff[k]*(x-filters[ch][k]);bands[k]+=(f-prev)**2;prev=f;}
                bands[4]+=(x-prev)**2;
            }
        }
        if(n===hop)out.push({energy:energy/n,bands:Array.from(bands,v=>v/(2*n))});
    }
    return out;
}
// Explicit same timeline confirmation is a prerequisite, not proof of alignment.
// Raw band ratios and co-activity are diagnostic proxies, not perceptual masking.
export function analyzeInstrumental(vocal,beat,{confirmedAligned=false}={}){
    geometry(vocal);geometry(beat);
    if(confirmedAligned!==true||vocal.rate!==beat.rate||vocal.left.length!==beat.left.length||!Number.isSafeInteger(vocal.originalFrames)||vocal.originalFrames<vocal.left.length||vocal.originalFrames!==beat.originalFrames)throw Error('Use same-rate, same-duration exports from the same timeline and confirm alignment.');
    const vf=frameEnergy(vocal),bf=frameEnergy(beat);
    const activeThreshold=f=>Math.max(1e-7,Math.max(...f.map(x=>x.energy))*.001);
    const vt=activeThreshold(vf),bt=activeThreshold(bf),joint=[];
    let vocals=0,beats=0;
    for(let i=0;i<vf.length;i++){
        const va=vf[i].energy>=vt,ba=bf[i].energy>=bt;
        vocals+=Number(va);beats+=Number(ba);if(va&&ba)joint.push(i);
    }
    if(vocals<5||beats<5||joint.length<5)throw Error('Insufficient simultaneous active signal.');
    const overlap=new Float64Array(5),ratios=Array.from({length:5},()=>[]),levels=[];
    for(const i of joint){
        const v=vf[i],b=bf[i],vs=v.bands.reduce((a,x)=>a+x,0),bs=b.bands.reduce((a,x)=>a+x,0);
        levels.push(db(b.energy)-db(v.energy));
        for(let k=0;k<5;k++){
            const a=v.bands[k]/Math.max(vs,1e-20),c=b.bands[k]/Math.max(bs,1e-20);
            overlap[k]+=Math.min(a,c);
            // Exclude bands with negligible vocal contribution from ratio estimates.
            if(a>=.03)ratios[k].push(clamp(db(b.bands[k])-db(v.bands[k]),-60,60));
        }
    }
    const bandOverlap=Array.from(overlap,v=>v/joint.length),bandRatioDb=ratios.map(x=>x.length>=5?percentile(x,.5):null);
    const summary={schema:'skell.intelligence.instrumental-context.v1',coactiveFrames:joint.length,vocalActiveFrames:vocals,instrumentalActiveFrames:beats,coactivity:joint.length/vocals,bandOverlap,bandRatioDb,medianBeatOverVocalDb:percentile(levels,.5)};
    const advice=instrumentalAdvice(summary);
    return {...summary,...advice,warnings:advice.notes};
}
// Tempo must come from the user or host; no ambiguous audio-derived BPM claim.
export function tempoAdvice(bpm){
    if(typeof bpm!=='number'||!Number.isFinite(bpm)||bpm<30||bpm>300)throw Error('Provide a confirmed tempo from 30 to 300 BPM.');
    const q=60000/bpm;
    return {bpm,quarterMs:q,eighthMs:q/2,dottedEighthMs:q*.75,tripletEighthMs:q/3,diagnosticOnly:true};
}
export function referenceAdvice(vocal,reference){
    const valid=m=>m&&['rmsDb','peakDb','dynamicDb','correlation'].every(k=>typeof m[k]==='number'&&Number.isFinite(m[k]))&&m.peakDb>=m.rmsDb&&m.dynamicDb>=0&&m.dynamicDb<=120&&Math.abs(m.correlation)<=1&&Array.isArray(m.bands)&&m.bands.length===5&&m.bands.every(x=>typeof x==='number'&&Number.isFinite(x)&&x>=0&&x<=1)&&Math.abs(m.bands.reduce((a,b)=>a+b,0)-1)<.01;
    if(!valid(vocal)||!valid(reference))throw Error('Two valid profiles from the same analyzer required.');
    if(!Number.isInteger(vocal.sampleRate)||vocal.sampleRate<16000||vocal.sampleRate>192000||vocal.sampleRate!==reference.sampleRate)throw Error('Use the same sample rate for comparable spectral profiles.');
    const notes=[],safeHeadroom=vocal.peakDb< -1&&reference.peakDb< -1;
    if(!safeHeadroom)notes.push('Restore sample-peak headroom; do not automatically match loudness or boost tone.');
    const deltas=reference.bands.map((v,i)=>db(v)-db(vocal.bands[i]));
    // Only compare materially represented bands, avoid large dB ratios of negligible energy.
    const relevant=deltas.map((d,i)=>Math.max(vocal.bands[i],reference.bands[i])>=.05?clamp(d,-12,12):0);
    const strongest=relevant.reduce((best,d,i)=>Math.abs(d)>Math.abs(relevant[best])?i:best,0);
    const names=['low','low-mid','mid','high-mid','high'];
    if(Math.abs(relevant[strongest])>=3)notes.push(`Reference has ${relevant[strongest]>0?'more':'less'} relative ${names[strongest]} energy. Audition a small tonal adjustment only after checking headroom and source differences.`);
    if(vocal.dynamicDb-reference.dynamicDb>4)notes.push('Vocal active-level range exceeds reference; audition gentle compression.');
    if(vocal.correlation<0)notes.push('Check mono compatibility before stereo widening.');
    if(!notes.length)notes.push('No strong coarse profile difference detected; compare by listening.');
    return {notes,bandShareDeltaDb:deltas,priorityBand:Math.abs(relevant[strongest])>=3?strongest:null,levelDeltaDb:reference.rmsDb-vocal.rmsDb,diagnosticOnly:true,requiresNativeRender:true,automaticPromotion:false};
}

// Shared summary boundary: consumers supply a current measurement bound to
// their own context. Never accept arbitrary notes, actions or file paths.
export function instrumentalAdvice(report){
    const finite=(x,a,b)=>typeof x==='number'&&Number.isFinite(x)&&x>=a&&x<=b;
    const count=x=>Number.isInteger(x)&&x>=5&&x<=1505;
    if(!report||report.schema!=='skell.intelligence.instrumental-context.v1'||!count(report.coactiveFrames)||!count(report.vocalActiveFrames)||!count(report.instrumentalActiveFrames)||report.coactiveFrames>Math.min(report.vocalActiveFrames,report.instrumentalActiveFrames)||!finite(report.coactivity,0,1)||Math.abs(report.coactivity-report.coactiveFrames/report.vocalActiveFrames)>1e-6||!Array.isArray(report.bandOverlap)||report.bandOverlap.length!==5||!report.bandOverlap.every(x=>finite(x,0,1))||!Array.isArray(report.bandRatioDb)||report.bandRatioDb.length!==5||!report.bandRatioDb.every(x=>x===null||finite(x,-60,60))||!finite(report.medianBeatOverVocalDb,-120,120))throw Error('Invalid instrumental analysis summary.');
    const overlapTotal=report.bandOverlap.reduce((a,b)=>a+b,0);
    if(overlapTotal>1.000001)throw Error('Invalid normalized overlap.');
    const scores=report.bandOverlap.map((v,i)=>report.bandRatioDb[i]===null?0:v*clamp((report.bandRatioDb[i]+12)/24,0,1));
    const best=scores.indexOf(Math.max(...scores)),priorityBand=scores[best]>.08?best:null;
    const warnings=[],names=['low','low-mid','mid','high-mid','high'];
    if(overlapTotal>.55&&priorityBand!==null)warnings.push(`Audition frequency-selective instrumental ducking in the ${names[priorityBand]} band. Check the vocal in the full mix before increasing its level.`);
    if(report.medianBeatOverVocalDb>6)warnings.push('Instrumental active energy is considerably above vocal energy; check balance at matched listening level.');
    if(!warnings.length)warnings.push('No strong co-active band conflict detected by this coarse analysis. Listen in context.');
    return {notes:warnings,priorityBand,overlapTotal:Math.min(overlapTotal,1),delayWetSeed:overlapTotal>.55?.08:.12,diagnosticOnly:true,requiresListening:true};
}
