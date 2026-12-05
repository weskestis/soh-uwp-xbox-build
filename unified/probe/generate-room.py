"""Generate the external test ZIP using the public AP server and Zelda worlds."""
import ast
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import urllib.request
from zipfile import ZipFile

ap,soh,work=map(Path,sys.argv[1:])
players=Path(__file__).parent/'players'
worlds=ap/'worlds'
# Use only the installed worlds this test exercises. The stock generator also imports ALttP.
for path in worlds.iterdir():
    if path.is_dir() and path.name not in {'generic','alttp'}:
        shutil.move(str(path), str(work/('unused-world-'+path.name)))
shutil.copytree(soh/'worlds/oot_soh',worlds/'oot_soh')
custom=ap/'custom_worlds'
custom.mkdir(exist_ok=True)
url='https://github.com/xirba13/2ship2harkinian-archipelago/releases/download/v1.0.0-archipelago/mm_recomp.apworld'
data=urllib.request.urlopen(url,timeout=60).read()
if hashlib.sha256(data).hexdigest()!='222ed8282ab88a89a44f2926cc78f32709c40e189eb17db5c24460fa3744414a':
    raise RuntimeError('Unexpected MM APWorld release')
(custom/'mm_recomp.apworld').write_bytes(data)
# Ship 1.4.2 expects Range._RANDOM_OPTS from its upstream fork. Copy precisely that declaration.
settings_path=ap/'Options.py'
upstream=(soh/'Options.py').read_text(encoding='utf-8')
tree=ast.parse(upstream)
declaration=next(stmt for c in tree.body if isinstance(c,ast.ClassDef) and c.name=='Range'
                 for stmt in c.body if isinstance(stmt,ast.Assign) and any(getattr(target,'id','')=='_RANDOM_OPTS' for target in stmt.targets))
stable=ast.literal_eval(declaration.value)
current=settings_path.read_text(encoding='utf-8')
begin=current.index('class Range('); at=current.index('    range_end = 1\n',begin)+len('    range_end = 1\n')
settings_path.write_text(current[:at]+f'    _RANDOM_OPTS = {stable!r}\n'+current[at:],encoding='utf-8')
env=dict(os.environ,SKIP_REQUIREMENTS_UPDATE='1',PYTHONUTF8='1')
out=work/'generated'
subprocess.run([sys.executable,'Generate.py','--seed','2026120512','--spoiler','0','--player_files_path',str(players),'--outputpath',str(out)],
               cwd=ap,env=env,check=True,stdin=subprocess.DEVNULL)
archive,=out.glob('*.zip')
with ZipFile(archive) as z:
    member,=[n for n in z.namelist() if n.endswith('.archipelago')]
    (work/'room.archipelago').write_bytes(z.read(member))
(work/'online-package.txt').write_text(str(archive),encoding='utf-8')
