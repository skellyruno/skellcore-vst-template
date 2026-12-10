import hashlib
import os
from pathlib import Path
import pytest
from native_quality import NativeQualityGate


@pytest.fixture
def gate():
    path = Path(os.environ['SKELL_QUALITY_GATE_LIBRARY'])
    return NativeQualityGate(path, sha256=hashlib.sha256(path.read_bytes()).hexdigest())


def test_regression(gate):
    b={'tone':1.,'level':2.,'crest':.5};t={'tone':0.,'level':2.5,'crest':.8};tol={'tone':.125,'level':.25,'crest':.25}
    assert gate.regressions(b,t,tol)==('level','crest')
    assert gate.regressions(b,b,tol)==()


def test_boundary(gate):
    assert gate.regressions({'a':1.},{'a':1.25},{'a':.25})==()
    assert gate.regressions({'a':1.},{'a':1.25001},{'a':.25})==('a',)


@pytest.mark.parametrize('bad', [float('nan'),float('inf'),-1.,True])
def test_bad(gate,bad):
    with pytest.raises(ValueError):gate.regressions({'a':bad},{'a':0.},{'a':0.})


def test_coverage(gate):
    with pytest.raises(ValueError):gate.regressions({'a':0.},{'b':0.},{'a':0.})


def test_hash():
    with pytest.raises(ValueError):NativeQualityGate(os.environ['SKELL_QUALITY_GATE_LIBRARY'],sha256='0'*64)
