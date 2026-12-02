// Bounded offline tonal-center candidates, not confirmed key or pitch correction.
const names=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
const profiles=[[6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88],[6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17]];
function fft(re,im){const n=re.length;for(let i=1,j=0;i<n;i++){let bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j){[re[i],re[j]]=[re[j],re[i]];}}
 for(let k=2;k<=n;k*=2){const angle=-2*Math.PI/k,wr=Math.cos(angle),wi=Math.sin(angle);for(let i=0;i<n;i+=k){let ar=1,ai=0;for(let j=0;j<k/2;j++){const a=i+j,b=a+k/2,x=re[b]*ar-im[b]*ai,y=re[b]*ai+im[b]*ar;re[b]=re[a]-x;im[b]=im[a]-y;re[a]+=x;im[a]+=y;const next=ar*wr-ai*wi;ai=ar*wi+ai*wr;ar=next;}}}}
function correlation(a,b){const ma=a.reduce((s,x)=>s+x,0)/a.length,mb=b.reduce((s,x)=>s+x,0)/b.length;let ab=0,aa=0,bb=0;for(let i=0;i<a.length;i++){const x=a[i]-ma,y=b[i]-mb;ab+=x*y;aa+=x*x;bb+=y*y;}return ab/Math.max(Math.sqrt(aa*bb),1e-12);}
export function detectKey(a){
 const r=a?.rate,l=a?.left,right=a?.right;if(!Number.isInteger(r)||r<16000||r>192000||!(l instanceof Float32Array)||!(right==null||right instanceof Float32Array)||l.length<4*r||l.length>30*r||(right&&right.length!==l.length))throw Error('Use 4–30 seconds of mono/stereo musical audio.');
 const no=reason=>({status:'uncertain',reason,candidates:[],requiresConfirmation:true,diagnosticOnly:true});
 // Bounded averaging before decimation, analyzing <= 2.5 kHz only.
 const factor=Math.max(1,Math.floor(r/12000)),rate=r/factor,len=Math.floor(l.length/factor),channels=right?[l,right]:[l];
 const xs=channels.map(x=>{const y=new Float64Array(len);for(let i=0;i<x.length;i++){const v=x[i];if(!Number.isFinite(v)||Math.abs(v)>32)throw Error('Invalid audio sample.');if(i<len*factor)y[Math.floor(i/factor)]+=v/factor;}return y;});
 const n=8192,hop=4096,win=Float64Array.from({length:n},(_,i)=>.5-.5*Math.cos(2*Math.PI*i/(n-1))),chroma=new Float64Array(12),halves=[new Float64Array(12),new Float64Array(12)];let active=0;
 for(let start=0;start+n<=len;start+=hop){const power=new Float64Array(n/2);let energy=0;for(const x of xs){const re=new Float64Array(n),im=new Float64Array(n);for(let i=0;i<n;i++){re[i]=x[start+i]*win[i];energy+=re[i]*re[i];}fft(re,im);for(let i=0;i<n/2;i++)power[i]+=re[i]**2+im[i]**2;}
  if(energy/n<1e-7)continue;const lo=Math.ceil(65*n/rate),hi=Math.min(n/2-2,Math.floor(2500*n/rate));let max=0,total=0;for(let k=lo;k<=hi;k++){max=Math.max(max,power[k]);total+=power[k];}if(max<1e-12||max/Math.max(total,1e-12)<.025)continue;
  const frame=new Float64Array(12);let peaks=0;for(let k=lo;k<=hi;k++){if(power[k]<max*.006||power[k]<=power[k-1]||power[k]<power[k+1])continue;const x=Math.log(Math.max(power[k-1],1e-30)),y=Math.log(power[k]),z=Math.log(Math.max(power[k+1],1e-30)),den=x-2*y+z;const delta=den< -1e-9?Math.max(-.5,Math.min(.5,.5*(x-z)/den)):0,f=(k+delta)*rate/n,midi=69+12*Math.log2(f/440),note=Math.round(midi),distance=Math.abs(note-midi);if(distance>.35)continue;const w=Math.sqrt(power[k]/max)*(1-distance)*Math.min(1,500/f);frame[(note%12+12)%12]+=w;peaks++;}
  const sum=frame.reduce((s,v)=>s+v,0);if(peaks<2||sum<=0)continue;active++;for(let i=0;i<12;i++){const w=frame[i]/sum;chroma[i]+=w;halves[start+n/2<len/2?0:1][i]+=w;}}
 if(active<4)return no('Insufficient stable pitched musical energy.');
 const total=chroma.reduce((s,x)=>s+x,0),normalized=Array.from(chroma,x=>x/total);if(normalized.filter(v=>v>.075).length<3)return no('Too few distinct pitch classes to infer major/minor key.');
 const ranked=[];for(let root=0;root<12;root++)for(let mode=0;mode<2;mode++){const p=Array.from({length:12},(_,i)=>profiles[mode][(i-root+12)%12]);const score=correlation(normalized,p),stability=Math.min(...halves.map(h=>correlation(Array.from(h),p)));ranked.push({root:names[root],mode:mode?'minor':'major',score,stability});}ranked.sort((a,b)=>b.score-a.score);
 if(ranked[0].score<.48||ranked[0].stability<.22)return no('Tonal evidence is weak or changes across the excerpt.');
 const candidates=ranked.filter(x=>x.score>=Math.max(.40,ranked[0].score-.16)&&x.stability>.18).slice(0,4).map(x=>({key:x.root+' '+x.mode,profileCorrelation:Math.round(x.score*1000)/1000}));
 return {status:'candidates',candidates,chroma:normalized,activeWindows:active,requiresConfirmation:true,diagnosticOnly:true,reason:'Check the key against your DAW and ears. Relative keys, modulation and detuned recordings can be ambiguous.'};
}
