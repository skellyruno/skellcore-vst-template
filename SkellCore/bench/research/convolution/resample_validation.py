"""Off-thread IR transfer-function resampling; independent FFT oracle and private recorded holds."""
import argparse,ctypes,json,math
from pathlib import Path
import numpy as np
import soundfile as sf
from scipy.signal import resample_poly,sosfilt,butter,fftconvolve,freqz

def main():
    p=argparse.ArgumentParser();p.add_argument('library');p.add_argument('sources',nargs=2);p.add_argument('--output',required=True);a=p.parse_args()
    ptr=np.ctypeslib.ndpointer(dtype=np.float64,flags='C_CONTIGUOUS');f=ctypes.CDLL(str(Path(a.library).resolve())).resample_ir;f.argtypes=[ptr,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ptr,ctypes.c_uint];f.restype=ctypes.c_uint
    def native(ir,fs,to):
        ir=np.ascontiguousarray(ir,dtype=float);out=np.empty((1920000,4));n=f(ir,len(ir),fs,to,out,len(out));assert n;return out[:n].copy()
    def conv(x,h):return np.column_stack([fftconvolve(x[:,0],h[:,0])+fftconvolve(x[:,1],h[:,1]),fftconvolve(x[:,0],h[:,2])+fftconvolve(x[:,1],h[:,3])])
    def rs(x,fr,to):g=math.gcd(fr,to);return resample_poly(x,to//g,fr//g,axis=0)
    fs=48000;rng=np.random.default_rng(432);n=fs*2;t=np.arange(n)/fs;ir=rng.uniform(-1,1,(n,4))*np.exp(-6.9*t/1.4)[:,None]*.002
    ir=sosfilt(butter(3,10000,fs=fs,output='sos'),ir,axis=0);ir[:fs//100]=0;ir[fs//100]+=[.14,.023,-.018,.16];ir[fs//50]+=[.035,-.02,.03,.045]
    rows=[];holds=[]
    for to in (44100,96000,192000):
        h=native(ir,fs,to);freq=np.linspace(0,.4*min(fs,to),513);orig=np.column_stack([freqz(ir[:,c],worN=freq,fs=fs)[1] for c in range(4)]);new=np.column_stack([freqz(h[:,c],worN=freq,fs=to)[1] for c in range(4)])
        err=float(np.linalg.norm(new-orig)/np.linalg.norm(orig));dc=float(np.max(abs(new[0]-orig[0])));rows.append(dict(target=to,length=len(h),complex_response_relative_rms=err,dc_absolute_error=dc))
        for i,path in enumerate(a.sources):
            x,sr=sf.read(path,always_2d=True);x=x[:sr*2,:2];x=np.repeat(x,2,axis=1) if x.shape[1]==1 else x;x=rs(x,sr,fs);x=sosfilt(butter(8,.30*min(fs,to),fs=fs,output='sos'),x,axis=0)
            # Compare the same convolution transfer at different rates. Both outputs
            # use the same offline reference resampler, no offset or gain fitting.
            z=rs(conv(x,ir),fs,to);y=conv(rs(x,fs,to),h);length=max(len(z),len(y));z=np.pad(z,((0,length-len(z)),(0,0)));y=np.pad(y,((0,length-len(y)),(0,0)));rel=float(np.linalg.norm(y-z)/max(np.linalg.norm(z),1e-12));holds.append(dict(target=to,source=i,relative_waveform_rms=rel,max_absolute=float(np.max(abs(y-z)))))
        print(rows[-1],holds[-2:],flush=True)
    Path(a.output).write_text(json.dumps(dict(scope='original 2s synthetic four-route response, no vendor reference, two reused recordings with common input band limit',transfer=rows,recordings=holds),indent=2,allow_nan=False)+'\n')
if __name__=='__main__':main()
