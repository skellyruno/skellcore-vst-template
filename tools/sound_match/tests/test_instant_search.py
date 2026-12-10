from dataclasses import replace
import pytest
from skell_match_core.instant_style import Profile
from skell_match_core.instant_search import Measurement, Trial, choose, required_trim

def profile(v=0):
    return Profile((v,)*16,(v,)*12,(v,)*11,(v,)*6,-18.,-6.,4.)

def trial(name,v,peak=-2.,stress=-1.5,recording='a',**kw):
    return Trial(name,(Measurement(recording,replace(profile(v),**kw),peak,stress),))

def test_safety_first():
    r=choose(trial('base',2),[trial('unsafe',0,stress=-.9),trial('safe',1)],{'a':profile()})
    assert r['selected']=='safe'
    assert ('a','peak') in r['trials'][0]['reasons']

def test_reject_component_regression():
    r=choose(trial('base',2),[trial('bad',0,attack=(3.,)*6)],{'a':profile()})
    assert r['selected'] is None
    assert ('a','attack') in r['trials'][0]['reasons']

def test_absolute_level():
    assert choose(trial('base',2),[trial('bad',0,rms_dbfs=-24.)],{'a':profile()})['selected'] is None

def test_disjoint_and_missing():
    with pytest.raises(ValueError):choose(trial('base',2),[trial('bad',0,recording='b')],{'a':profile()})

def test_duplicate_recording():
    b=trial('base',2);b=Trial('base',b.measurements*2)
    with pytest.raises(ValueError):choose(b,[],{'a':profile()})

def test_duplicate_trial():
    a=trial('x',1)
    with pytest.raises(ValueError):choose(trial('base',2),[a,a],{'a':profile()})

def test_trim():
    assert required_trim(-3.,.3)==pytest.approx(-1.5)
    assert required_trim(-3.,-2.)==0
    with pytest.raises(ValueError):required_trim(-3.,float('nan'))

def test_nonfinite_peak():
    with pytest.raises(ValueError):choose(trial('base',2),[trial('bad',0,stress=float('nan'))],{'a':profile()})

def test_all_recordings_gate():
    a=trial('base',2);b=trial('ok',0);c=trial('bad',0,stress=.2,recording='b')
    base=Trial('base',a.measurements+trial('base2',2,recording='b').measurements)
    t=Trial('trial',b.measurements+c.measurements)
    assert choose(base,[t],{'a':profile(),'b':profile()})['selected'] is None
