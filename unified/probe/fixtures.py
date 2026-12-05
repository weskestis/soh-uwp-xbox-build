"""Write small, synthetic Portal uploads for the WWAHost integration test."""
from pathlib import Path
import hashlib
import json
import sys
from zipfile import ZipFile, ZIP_DEFLATED

local=Path(sys.argv[1])
imports=local/'Imports'
imports.mkdir(parents=True,exist_ok=True)
content=bytes(range(256))*8192
textures=b'WWHD-probe-resource'*43119
with ZipFile(imports/'WindWakerHD.zip','w',compression=ZIP_DEFLATED) as z:
    z.writestr('ProbeGame/code/cking.rpx',b'synthetic executable placeholder')
    z.writestr('ProbeGame/content/inventory.bin',content)
    z.writestr('ProbeGame/meta/meta.xml',b'<menu type="probe"/>')
with ZipFile(imports/'WindWakerHD-Mod.zip','w',compression=ZIP_DEFLATED) as z:
    z.writestr('ProbeMod/manifest.json',json.dumps(dict(format_version=1,game_id='wwhd',id='probe-test',name='Smoke test',version='1.0',kind='content',content_dir='content')))
    z.writestr('ProbeMod/content/textures.bin',textures)
files={'WWHD/Games/content/inventory.bin':hashlib.sha256(content).hexdigest(),
       'WWHD/ModManager/Mods/probe-test/content/textures.bin':hashlib.sha256(textures).hexdigest()}
(local/'fixture-sha.json').write_text(json.dumps(files),encoding='utf-8')
