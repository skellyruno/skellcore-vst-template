import subprocess
from pathlib import Path
import pytest
from sync import sync, FILES, SOURCE


def test_sync(tmp_path):
    core=tmp_path/'core';core.mkdir();root=tmp_path/'consumer';root.mkdir()
    def git(*args):return subprocess.check_output(['git','-C',str(core),*args],stderr=subprocess.STDOUT).decode().strip()
    git('init');git('config','user.email','test@example.invalid');git('config','user.name','test');d=core/SOURCE;d.mkdir(parents=True)
    for name in FILES:(d/name).write_text(name+'\n')
    git('add','.');git('commit','-m','initial');c1=git('rev-parse','HEAD')
    with pytest.raises(ValueError):sync(core,root,'preset',c1)
    a=sync(core,root,'preset',c1,apply=True);assert sync(core,root,'preset',c1)==a
    (d/FILES[0]).write_text('second\n');git('add','.');git('commit','-m','second');c2=git('rev-parse','HEAD')
    sync(core,root,'preset',c2,apply=True);assert sync(core,root,'preset',c2)['core_commit']==c2
    f=root/'tools/skell_match_core'/FILES[0];f.write_text('local edit\n')
    with pytest.raises(ValueError):sync(core,root,'preset',c1,apply=True)
    assert f.read_text()=='local edit\n'
