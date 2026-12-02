// Local, bounded rhythm analysis. A periodicity estimate is not a confirmed tempo.
export function detectTempo(a){
    const rate=a?.rate,l=a?.left,r=a?.right;
    if(!Number.isInteger(rate)||rate<16000||rate>192000||!(l instanceof Float32Array)||!(r==null||r instanceof Float32Array)||l.length<rate*8||l.length>rate*30||(r&&r.length!==l.length))throw Error('Use 8–30 seconds of instrumental audio.');
    const hop=Math.round(rate/100),hz=rate/hop,energies=[],c=1-Math.exp(-2*Math.PI*180/rate);let fl=0,fr=0;
    for(let start=0;start+hop<=l.length;start+=hop){let low=0,high=0;
        for(let i=start;i<start+hop;i++){const x=l[i],y=r?r[i]:x;if(!Number.isFinite(x)||!Number.isFinite(y)||Math.abs(x)>32||Math.abs(y)>32)throw Error('Invalid audio sample.');fl+=c*(x-fl);fr+=c*(y-fr);low+=fl*fl+fr*fr;high+=(x-fl)**2+(y-fr)**2;}
        energies.push([low/(2*hop),high/(2*hop)]);
    }
    const max=[0,1].map(k=>Math.max(...energies.map(e=>e[k])));
    const no=(reason)=>({status:'uncertain',reason,candidates:[],requiresConfirmation:true,diagnosticOnly:true});
    if(Math.max(...max)<1e-9)return no('Insufficient audible signal.');
    const onset=energies.map((e,i)=>i?e.reduce((s,v,k)=>s+(max[k]>1e-9?Math.max(0,Math.log1p(100*v/max[k])-Math.log1p(100*energies[i-1][k]/max[k])):0),0):0);
    // Ignore initial attack and use sparse novelty above local background.
    const smooth=onset.map((v,i)=>Math.max(v,onset[i-1]||0,onset[i+1]||0));
    const sorted=smooth.slice().sort((a,b)=>a-b),floor=sorted[Math.floor(sorted.length*.7)],top=sorted[Math.floor(sorted.length*.99)];
    if(top<.035||top<floor*2.2)return no('No distinct rhythmic onsets.');
    const x=smooth.map(v=>Math.max(0,v-Math.max(floor*1.5,top*.12)));x.fill(0,0,3);
    const events=[];for(let i=1;i<x.length-1;i++)if(x[i]>0&&x[i]>=x[i-1]&&x[i]>x[i+1]&&x[i]>top*.2&&(events.length===0||i-events.at(-1)>=Math.round(hz*.09)))events.push(i);
    if(events.length<7)return no('Too few rhythmic events.');
    const corr=(lag,from=0,to=x.length)=>{let xy=0,xx=0,yy=0;for(let i=from+lag;i<to;i++){const a=x[i],b=x[i-lag];xy+=a*b;xx+=a*a;yy+=b*b;}return xy/Math.max(Math.sqrt(xx*yy),1e-12);};
    const lo=Math.floor(hz*60/240),hi=Math.ceil(hz*60/55),scores=[];
    for(let lag=lo-1;lag<=hi+1;lag++)scores[lag]=corr(lag);
    const peaks=[];
    for(let lag=lo;lag<=hi;lag++){
        const c0=scores[lag],a=scores[lag-1],b=scores[lag+1];if(c0<.25||c0<a||c0<b)continue;
        const half=Math.floor(x.length/2),stability=Math.min(corr(lag,0,half),corr(lag,half,x.length));
        if(stability<.20)continue;
        const curvature=a-2*c0+b,delta=curvature< -1e-8?Math.max(-.5,Math.min(.5,.5*(a-b)/curvature)):0;
        const bpm=60*hz/(lag+delta),support=.75*c0+.25*stability;
        if(bpm>=55&&bpm<=240)peaks.push({bpm:Math.round(bpm*10)/10,support,lag});
    }
    if(!peaks.length)return no('No stable periodicity across both halves.');
    peaks.sort((a,b)=>b.support-a.support||a.bpm-b.bpm);
    if(peaks[0].support<.40)return no('Rhythmic periodicity is weak or changing.');
    const best=peaks[0],chosen=[];
    // Show strongest candidates including metrical multiples; never auto-resolve half/double time.
    for(const p of peaks){if(p.support<Math.max(.40,best.support*.70)||chosen.some(c=>Math.abs(c.bpm-p.bpm)<2))continue;chosen.push({bpm:p.bpm,periodicity:Math.round(p.support*1000)/1000});if(chosen.length===4)break;}
    return {status:'candidates',candidates:chosen,onsets:events.length,seconds:l.length/rate,requiresConfirmation:true,diagnosticOnly:true,reason:'Verify the beat grid in your DAW; half/double-time and other metrical multiples may be valid.'};
}
