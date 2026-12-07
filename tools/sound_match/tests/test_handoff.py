import copy
import json
import pytest
from skell_match_core.chain_diagnosis import editable_proposal
from skell_match_core.handoff import native_state, select_training


def example():
    p=editable_proposal({'send_high_hz':5800},seed='test',reference_sha256='a'*64,engine_sha256='b'*64)
    r={k:p[k] for k in ('recipe_sha256','engine_sha256','reference_sha256')}
    r.update(scope='full_nominal_plus6',selection_qualified=True,recordings=[dict(recording=str(i),source_sha256=str(i)*64,input_gain_db=float(i),nominal_dbtp=-3.,stress_dbtp=-1.2,stress_input_db=6) for i in (1,2,3)])
    return p,r


def test_state():
    p,r=example(); state=json.loads(native_state(p,r,input_gain_db=2.))
    assert state['schema']=='skell.native-vocal-style.v1'
    assert len(state['recipe']['send_sos'])==2
    assert 'send_sos' not in p['recipe']


@pytest.mark.parametrize('failure',['digest','unsafe','duplicate','gain','stress','scope','nan'])
def test_refuse(failure):
    p,r=example();g=2.
    if failure=='digest':p['recipe']['send_high_hz']=5000
    if failure=='unsafe':r['recordings'][0]['stress_dbtp']=-.9
    if failure=='duplicate':r['recordings'][1]['source_sha256']=r['recordings'][0]['source_sha256']
    if failure=='gain':g=4.
    if failure=='stress':r['recordings'][0]['stress_input_db']=0
    if failure=='scope':r['scope']='excerpt'
    if failure=='nan':r['recordings'][0]['stress_dbtp']=float('nan')
    with pytest.raises(ValueError):native_state(p,r,input_gain_db=g)


def test_train_only():
    a=dict(id='a',training_score=1.,diagnostic={'training_estimated_peak_db':-2,'holdout':999})
    b=dict(id='b',training_score=.1,diagnostic={'training_estimated_peak_db':0})
    c=dict(id='c',training_score=float('nan'),diagnostic={'training_estimated_peak_db':-2})
    assert select_training([a,b,c])==a
    assert select_training([b,c]) is None
    assert select_training([dict(id='missing',training_score=.1)]) is None


def test_duplicate_training():
    with pytest.raises(ValueError):select_training([dict(id='a'),dict(id='a')])
