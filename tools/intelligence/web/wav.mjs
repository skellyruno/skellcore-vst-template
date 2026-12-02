// Bounded local RIFF/WAVE decoder. No resampling, browser codec or network.
export function decodeWav(bytes){
    if(!(bytes instanceof ArrayBuffer)||bytes.byteLength<44||bytes.byteLength>64*1024*1024)throw Error('Expected a WAV file up to 64 MiB.');
    const v=new DataView(bytes),str=(p,n)=>String.fromCharCode(...new Uint8Array(bytes,p,n));
    if(str(0,4)!=='RIFF'||str(8,4)!=='WAVE'||v.getUint32(4,true)+8!==bytes.byteLength)throw Error('Invalid RIFF/WAVE length.');
    let fmt=null,data=null,p=12,chunks=0;
    while(p+8<=v.byteLength){
      if(++chunks>256)throw Error('Too many WAV chunks.');
      const id=str(p,4),size=v.getUint32(p+4,true),start=p+8,end=start+size;
      if(end+(size&1)>v.byteLength)throw Error('Truncated WAV chunk.');
      if(id==='fmt '){if(fmt||size<16)throw Error('Invalid WAV format chunk.');fmt={type:v.getUint16(start,true),channels:v.getUint16(start+2,true),rate:v.getUint32(start+4,true),byteRate:v.getUint32(start+8,true),align:v.getUint16(start+12,true),bits:v.getUint16(start+14,true)};
        if(fmt.type===65534&&size>=40&&v.getUint16(start+16,true)>=22){const sub=v.getUint32(start+24,true),guid=Array.from(new Uint8Array(bytes,start+28,12)).join(',');if(guid==='0,0,16,0,128,0,0,170,0,56,155,113'&&v.getUint16(start+18,true)===fmt.bits)fmt.type=sub;}
      }
      if(id==='data'){if(data)throw Error('Duplicate WAV data.');data={start,size};}
      p=end+(size&1);
    }
    if(p!==v.byteLength||!fmt||!data||![1,2].includes(fmt.channels)||fmt.rate<16000||fmt.rate>192000||!((fmt.type===1&&[16,24,32].includes(fmt.bits))||(fmt.type===3&&fmt.bits===32))||fmt.align!==fmt.channels*fmt.bits/8||fmt.byteRate!==fmt.rate*fmt.align||data.size%fmt.align)throw Error('Expected mono/stereo PCM16/24/32 or float32 WAV, 16–192 kHz.');
    const originalFrames=data.size/fmt.align,frames=Math.min(originalFrames,fmt.rate*30);
    if(frames<fmt.rate)throw Error('At least one second of audio required.');
    const left=new Float32Array(frames),right=fmt.channels===2?new Float32Array(frames):null;
    const sample=offset=>{if(fmt.type===3)return v.getFloat32(offset,true);if(fmt.bits===16)return v.getInt16(offset,true)/32768;if(fmt.bits===32)return v.getInt32(offset,true)/2147483648;let x=v.getUint8(offset)|(v.getUint8(offset+1)<<8)|(v.getUint8(offset+2)<<16);if(x&0x800000)x-=0x1000000;return x/8388608;};
    for(let i=0;i<frames;i++){const offset=data.start+i*fmt.align;left[i]=sample(offset);if(right)right[i]=sample(offset+fmt.bits/8);}
    return {left,right,rate:fmt.rate,frames,originalFrames,truncated:frames<originalFrames};
}
export function compareProfiles(a,b){
    const valid=m=>m&&Array.isArray(m.bands)&&m.bands.length===5&&m.bands.every(x=>Number.isFinite(x)&&x>=0&&x<=1)&&['rmsDb','dynamicDb','sideFraction'].every(k=>Number.isFinite(m[k]));
    if(!valid(a)||!valid(b))throw Error('Two valid profiles required.');
    if(!Number.isInteger(a.sampleRate)||a.sampleRate<16000||a.sampleRate>192000||a.sampleRate!==b.sampleRate)throw Error('Use the same sample rate for comparable spectral profiles.');
    return {levelDeltaDb:b.rmsDb-a.rmsDb,dynamicDeltaDb:b.dynamicDb-a.dynamicDb,sideFractionDelta:b.sideFraction-a.sideFraction,bandShareDeltaDb:b.bands.map((x,i)=>10*Math.log10(Math.max(x,1e-12)/Math.max(a.bands[i],1e-12))),diagnosticOnly:true,requiresNativeRender:true};
}
