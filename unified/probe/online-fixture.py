"""Prepare profiles and expectations using only this runner's freshly generated room."""
import json
from pathlib import Path
import sys

server, work, local = map(Path, sys.argv[1:])
sys.path.insert(0, str(server))
from MultiServer import Context

data = Context.decompress((work / "room.archipelago").read_bytes())
profiles = {"Ship of Harkinian": (1, "oot"), "Majora's Mask Recompiled": (2, "mm")}
expectations = {}
for slot, info in data["slot_info"].items():
    probe_id, key = profiles[info.game]
    login, = [name for name, team_slot in data["connect_names"].items() if tuple(team_slot) == (0, slot)]
    folder = local / "Archipelago"
    (folder / f"{key}-solo.json").unlink(missing_ok=True)
    profile = dict(enabled=True, url="ws://127.0.0.1:49873", name=login, expectedSeed=data["seed_name"])
    (folder / f"{key}.json").write_text(json.dumps(profile), encoding="utf-8")
    picked = next((location, item) for location, item in sorted(data["locations"][slot].items()) if item[1] != slot)
    location, (item, target, flags) = picked
    other, _ = profiles[data["slot_info"][target].game]
    expectations.setdefault(str(probe_id), {}).update(game=info.game, submit=location)
    expectations.setdefault(str(other), {})["expect"] = dict(item=item, location=location, player=slot, flags=flags)
(local / "online-room.json").write_text(json.dumps(expectations), encoding="utf-8")
