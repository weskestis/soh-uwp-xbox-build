"""Prepare profiles and expectations using only this runner's freshly generated room."""
import json
import socket
from pathlib import Path
import sys
from zipfile import ZipFile

server, work, local = map(Path, sys.argv[1:4])
imported = sys.argv[4:] == ["imported"]
sys.path.insert(0, str(server))
from MultiServer import Context

data = Context.decompress((work / "room.archipelago").read_bytes())
profiles = {"Ship of Harkinian": (1, "oot"), "Majora's Mask Recompiled": (2, "mm")}
# Windows may reserve arbitrary high TCP ranges for Hyper-V. Request an ephemeral
# port from Winsock and pass that same number to the stock server and both clients.
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as allocator:
    allocator.bind(("127.0.0.1", 0))
    port = allocator.getsockname()[1]
(work / "server-port.txt").write_text(str(port), encoding="ascii")
expectations = {}
for slot, info in data["slot_info"].items():
    probe_id, key = profiles[info.game]
    login, = [name for name, team_slot in data["connect_names"].items() if tuple(team_slot) == (0, slot)]
    if imported:
        # Hub readiness only needs an available payload. These ZIPs contain a fixture marker
        # and are confined to the test package; the native transport probe never opens them.
        archive = local / ("soh/oot.o2r" if key == "oot" else "2ship/mm.o2r")
        with ZipFile(archive, "w") as generated:
            generated.writestr("probe.txt", "WWAHost imported campaign launch fixture")
    else:
        folder = local / "Archipelago"
        (folder / f"{key}-solo.json").unlink(missing_ok=True)
        profile = dict(enabled=True, url=f"ws://127.0.0.1:{port}", name=login, expectedSeed=data["seed_name"])
        (folder / f"{key}.json").write_text(json.dumps(profile), encoding="utf-8")
    picked = next((location, item) for location, item in sorted(data["locations"][slot].items()) if item[1] != slot)
    location, (item, target, flags) = picked
    other, _ = profiles[data["slot_info"][target].game]
    expectations.setdefault(str(probe_id), {}).update(game=info.game, submit=location, initial=len(data["precollected_items"][slot]))
    expectations.setdefault(str(other), {})["expect"] = dict(item=item, location=location, player=slot, flags=flags)
(local / ("room-expected.json" if imported else "online-room.json")).write_text(json.dumps(expectations), encoding="utf-8")
