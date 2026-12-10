import pytest
from skell_match_core.chain_diagnosis import STAGES, probe_recipe, recipe_digest, editable_proposal

def recipe():
    return {'direct':{'bells':[[1000.,1.,-3.]],'post_bells':[[2000.,1.,2.]],'compressor':[2.,80.,-18.,.8,6.,0.,1.,1.2],'deess':.3,'drive':.2},'motion_mix':.2,'echo_mix':.3,'room_mix':.4,'flangus':[0]*8,'output_db':-4}

@pytest.mark.parametrize('stage', STAGES)
def test_noop(stage):
    r=recipe(); assert probe_recipe(r,stage,1)==r

@pytest.mark.parametrize('stage', STAGES)
def test_no_mutation(stage):
    r=recipe(); q=probe_recipe(r,stage,0); assert r==recipe(); assert q!=r; assert q['flangus']==r['flangus']; assert q['output_db']==r['output_db']

def test_compressor():
    r=recipe(); q=probe_recipe(r,'compression',1.5); assert q['direct']['compressor'][3]==.98; assert q['direct']['compressor'][4:]==r['direct']['compressor'][4:]

def test_eq():
    q=probe_recipe(recipe(),'eq',.5);assert q['direct']['bells'][0]==[1000.,1.,-1.5];assert q['direct']['post_bells'][0][2]==1

@pytest.mark.parametrize('factor',[-1,2,float('nan'),True])
def test_invalid(factor):
    with pytest.raises(ValueError):probe_recipe(recipe(),'eq',factor)

def test_unknown():
    with pytest.raises(ValueError):probe_recipe(recipe(),'pitch',.5)

def test_export():
    r=recipe(); p=editable_proposal(r,seed='s',reference_sha256='a'*64,engine_sha256='b'*64);assert p['recipe_sha256']==recipe_digest(r);assert p['original_effect_identity']=='unknown';p['recipe']['output_db']=1;assert r['output_db']==-4;assert recipe_digest(p['recipe'])!=p['recipe_sha256']
