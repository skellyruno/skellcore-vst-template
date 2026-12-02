// Offline browser-compatible analysis. No capture, uploads, DSP writes or file access.
// Approximate filter-bank proxies, not LUFS, true peak or perceptual classification.
export function analyzeVocal(left,right,rate){
    if(!(left instanceof Float32Array)||!(right==null||right instanceof Float32Array)||!Number.isInteger(rate)||rate<16000||rate>192000||left.length<rate||left.length>rate*30||(right&&right.length!==left.length))throw Error('Expected 1–30 seconds of 16–192 kHz mono/stereo PCM.');
    const size=Math.floor(rate*.02),coeff=[250,800,2000,5000].map(f=>1-Math.exp(-2*Math.PI*f/rate));
    const filters=[new Float64Array(4),new Float64Array(4)],bands=new Float64Array(5),levels=[];
    let energy=0,side=0,lenergy=0,renergy=0,cross=0,peak=0,active=0;
    for(let start=0;start<left.length;start+=size){
      const count=Math.min(size,left.length-start),b=new Float64Array(5);
      let e=0,s=0,l=0,r=0,lr=0;
      for(let i=start;i<start+count;i++){
        const x=left[i],y=right?right[i]:x;
        if(!Number.isFinite(x)||!Number.isFinite(y)||Math.abs(x)>32||Math.abs(y)>32)throw Error('Invalid sample.');
        peak=Math.max(peak,Math.abs(x),Math.abs(y));e+=(x*x+y*y)/2;s+=((x-y)/2)**2;l+=x*x;r+=y*y;lr+=x*y;
        for(let ch=0;ch<2;ch++){
          const v=ch?y:x;let prev=0;
          for(let j=0;j<4;j++){const f=filters[ch][j]+=coeff[j]*(v-filters[ch][j]);b[j]+=(f-prev)**2;prev=f;}
          b[4]+=(v-prev)**2;
        }
      }
      if(count!==size||e/count<1e-6)continue;
      active+=count;levels.push(10*Math.log10(e/count));energy+=e;side+=s;lenergy+=l;renergy+=r;cross+=lr;
      for(let j=0;j<5;j++)bands[j]+=b[j];
    }
    if(levels.length<5)throw Error('Not enough active audio.');
    levels.sort((a,b)=>a-b);const percentile=p=>levels[Math.max(0,Math.ceil(p*levels.length)-1)];
    const db=p=>10*Math.log10(Math.max(p,1e-12));
    return {sampleRate:rate,rmsDb:db(energy/active),peakDb:db(peak*peak),dynamicDb:percentile(.95)-percentile(.1),correlation:Math.max(-1,Math.min(1,cross/Math.max(Math.sqrt(lenergy*renergy),1e-20))),sideFraction:side/energy,sibilanceDb:db(bands[4]/Math.max(bands[2]+bands[3],1e-20)),bands:Array.from(bands,p=>p/Math.max(bands.reduce((a,b)=>a+b,0),1e-20)),activeFrames:levels.length,diagnosticOnly:true};
}
