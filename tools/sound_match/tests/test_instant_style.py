import numpy as np
import pytest
from dataclasses import replace
from skell_match_core.instant_style import describe, rank, distance, errors, qualifies, Example

SR=32000

def vocal():
    t=np.arange(3*SR)/SR
    env=.03+.12*(.5+.5*np.sin(2*np.pi*2.3*t))**2
    x=env*(np.sin(2*np.pi*175*t)+.35*np.sin(2*np.pi*350*t)+.15*np.sin(2*np.pi*2300*t))
    return np.column_stack((x,x+.02*np.sin(2*np.pi*600*t)))


def p(x): return describe(x,SR,input_kind='vocal_stem')


def test_gain_invariance_and_absolute_level():
    a,b=p(vocal()),p(vocal()*.5)
    assert distance(a,b)<.001
    assert errors(a,b)['rms_dbfs']==pytest.approx(6.020599913)
    assert errors(a,b)['peak_dbfs']==pytest.approx(6.020599913)


def test_stereo_detected():
    x=vocal();a=p(x);b=p(x.mean(1))
    assert errors(a,b)['spatial']>5


def test_mono_shape():
    x=vocal()[:,0];assert distance(p(x),p(x[:,None]))<1e-12


@pytest.mark.parametrize('kind',['song','unknown','mix'])
def test_declared_mix_rejected(kind):
    with pytest.raises(ValueError):describe(vocal(),SR,input_kind=kind)


@pytest.mark.parametrize('x',[np.zeros((64000,2)),np.zeros((100,2)),np.ones((64000,3)),np.full((64000,2),np.nan),np.ones((64000,2))*100])
def test_bad_audio(x):
    with pytest.raises(ValueError):p(x)


def test_narrowband_rejected():
    with pytest.raises(ValueError):describe(vocal(),16000,input_kind='vocal_stem')


def test_exclusion_and_ranking():
    a=p(vocal());b=p(vocal().mean(1))
    e=[Example('A','record1',a),Example('A','record2',a),Example('B','record1',a),Example('B','record2',b)]
    r=rank(a,e,exclude_recording='record1')
    assert r[0]['style']=='A' and r[0]['recordings']==1
    assert rank(a,e+[e[-1]]*10,exclude_recording='record1')==r


def test_invalid_profile():
    a=p(vocal())
    with pytest.raises(ValueError):distance(a,replace(a,tone=(1.,)))


def test_regression_and_safety_gate():
    a=p(vocal());b=replace(a,tone=tuple(v+1 for v in a.tone));c=replace(a,tone=tuple(v+.5 for v in a.tone))
    kw=dict(base_peak=-3,trial_peak=-3,stress_peak=-1.5)
    assert qualifies(b,c,a,**kw)
    assert not qualifies(b,c,a,**{**kw,'stress_peak':-.8})
    assert not qualifies(b,replace(c,rms_dbfs=c.rms_dbfs-2),a,**kw)
    assert not qualifies(b,replace(c,attack=tuple(v+1 for v in c.attack)),a,**kw)
