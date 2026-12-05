from pathlib import Path
import json
import shutil
import sys

campaigns, local = map(Path,sys.argv[1:])
index=json.loads((campaigns/'twilight.json').read_bytes())
room=index['id']
folder=local/'Archipelago'
(folder/'solo').mkdir(parents=True,exist_ok=True)
shutil.copy2(campaigns/f'{room}.json',folder/'solo'/f'{room}.json')
plan=json.loads((campaigns/f'{room}.json').read_bytes())
expected={}
for id, key in [('1','oot'),('2','mm'),('3','tp')]:
    slot=plan['slots'][id]
    outgoing=next((int(location),item) for location,item in slot['locations'].items() if item[1]==int(id)%3+1)
    expected.setdefault(id,{}).update(game=slot['game'],submit=outgoing[0],initial=len(slot['start']))
    item,to,flags=outgoing[1]
    expected.setdefault(str(to),{})['expect']=dict(item=item,player=int(id),location=outgoing[0],flags=flags)
    (folder/f'{key}-solo.json').write_text(json.dumps(dict(enabled=True,url='solo://'+room,
        name=slot['login'],expectedSeed=index['seed'])),encoding='utf-8')
(local/'room-expected.json').write_text(json.dumps(expected),encoding='utf-8')
