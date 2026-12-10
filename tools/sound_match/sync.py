"""Sync exact committed Core offline matching code into one pinned consumer.
No network, automatic merging, dependency changes, or production bank edits.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

FILES=('__init__.py','instant_style.py','instant_search.py','chain_diagnosis.py','handoff.py','native_quality.py','native_echo.py','native_stereo.py')
DEST={'sound-match':'skell_sound_match/_shared_match','preset':'tools/skell_match_core'}
SOURCE='tools/sound_match/skell_match_core'


def blob(data):
    return hashlib.sha1(b'blob '+str(len(data)).encode()+b'\0'+data).hexdigest()


def sync(core, consumer_root, consumer, commit, *, apply=False):
    if consumer not in DEST or not re.fullmatch('[a-f0-9]{40}',commit):
        raise ValueError('Explicit Core commit and known consumer required')
    core=Path(core).resolve(strict=True);root=Path(consumer_root).resolve(strict=True)
    out=root/DEST[consumer]
    if not out.resolve().is_relative_to(root):raise ValueError('Destination escapes consumer')
    raw={name:subprocess.check_output(['git','-C',str(core),'show',f'{commit}:{SOURCE}/{name}']) for name in FILES}
    lock={'schema':'skell.shared-match-pin.v1','core_commit':commit,'git_blobs':{name:blob(data) for name,data in raw.items()}}
    prior_path=out/'UPSTREAM.json'
    prior=json.loads(prior_path.read_text()) if prior_path.exists() else None
    if not apply:
        if prior!=lock or any(not (out/name).is_file() or (out/name).read_bytes()!=raw[name] for name in FILES):
            raise ValueError('Consumer does not match requested Core pin')
        return lock
    # Reject dirty vendored source or paths that redirect outside the package.
    for name in (*FILES,'UPSTREAM.json'):
        p=out/name
        if p.is_symlink() or not p.resolve().is_relative_to(root):raise ValueError('Unsafe sync path')
        if name in raw and p.exists() and p.read_bytes()!=raw[name]:
            if prior is None or blob(p.read_bytes())!=prior.get('git_blobs',{}).get(name):
                raise ValueError('Refusing to overwrite modified shared code: '+name)
    out.mkdir(parents=True,exist_ok=True)
    for name,data in raw.items():
        (out/name).write_bytes(data)
    prior_path.write_text(json.dumps(lock,indent=2)+'\n',encoding='utf-8')
    return lock


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('core',type=Path);p.add_argument('consumer_root',type=Path);p.add_argument('consumer',choices=DEST);p.add_argument('commit');p.add_argument('--apply',action='store_true')
    a=p.parse_args();print(json.dumps(sync(a.core,a.consumer_root,a.consumer,a.commit,apply=a.apply),indent=2))

if __name__=='__main__':main()
