import hashlib
import os
from pathlib import Path
import numpy as np
import pytest
from native_echo import NativeSparseEcho


@pytest.fixture
def engine():
    p=Path(os.environ['SKELL_SPARSE_ECHO_LIBRARY'])
    return NativeSparseEcho(p,sha256=hashlib.sha256(p.read_bytes()).hexdigest())


def test_delay(engine):
    x=np.zeros((1000,2),'f');x[0,0]=1.;m=np.zeros((8,2));m[0,0]=1.;m[4,1]=.3
    y=engine.render(x,44100,recipe_rate=44100,lags=[0,441],matrix=m)
    assert y[0,0]==1 and y[441,1]==np.float32(.3) and np.count_nonzero(y)==2
    assert np.array_equal(y,engine.render(x,44100,recipe_rate=44100,lags=[0,441],matrix=m))


@pytest.mark.parametrize('lags',[[1],[0,0],[0,-1],[0,1000000],[0,True],[]])
def test_lags(engine,lags):
    with pytest.raises(ValueError):engine.render(np.zeros((20,2)),44100,recipe_rate=44100,lags=lags,matrix=np.zeros((4*len(lags),2)))


@pytest.mark.parametrize('audio',[np.zeros((1,3)),np.full((5,2),np.nan),np.ones((5,2))*17,np.ones((5,2))*1j])
def test_audio(engine,audio):
    with pytest.raises(ValueError):engine.render(audio,44100,recipe_rate=44100,lags=[0],matrix=np.zeros((4,2)))


def test_hash():
    with pytest.raises(ValueError):NativeSparseEcho(os.environ['SKELL_SPARSE_ECHO_LIBRARY'],sha256='0'*64)
