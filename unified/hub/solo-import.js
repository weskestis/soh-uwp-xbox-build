/* Import a generated Archipelago 0.6.7 room without loading Python objects. */
(function (root) {
    "use strict";
    var node = typeof module !== "undefined" && module.exports;
    var zip = node ? require("./wwhd-import.js") : root.ZeldaWwhdImport;
    var codec = node ? require("./inflate.js") : root.fflate;
    var maxPickle = 2 * 1024 * 1024, maxMember = 1024 * 1024;
    var worlds = {"Ship of Harkinian":"oot", "Majora's Mask Recompiled":"mm", "Twilight Princess (Dusklight)":"tp"};
    var itemHashes = {
        oot:"bde10abe1083eb6c8b25794aa146ab3e1f64f59c5b480315aabf5ef5dbfb246e",
        mm:"d2eebcaea406135e7586a2451e1de937826b016c0cd86447d2af8d381ee17429",
        tp:"f7be404eaa559af03305f934520077d55670a1f6b2a65ac00fcec25e9ad82103"
    };
    // All 26 exclusions in the shipped Termina.yaml, expressed as offsets from the MM AP base.
    var excludedMm = [17354,148020,399872,459230,466002,466004,468998,508930,508932,508933,508935,524453,533122,
        533124,589835,589836,589837,589838,589839,589840,589841,589842,589848,589857,589858,589859];
    function need(ok, reason) { if (!ok) { throw Error(reason); } }
    function own(obj,key) { return Object.prototype.hasOwnProperty.call(obj,key); }
    function integer(n) { return typeof n === "number" && isFinite(n) && Math.floor(n)===n && Math.abs(n)<=9007199254740991; }
    function dict(x) { return x !== null && typeof x === "object" && !Array.isArray(x); }
    function name(s) { return typeof s==="string" && s.length>0 && s.length<=64 && !/[\x00-\x1f\x7f]/.test(s); }
    function sameKeys(a,b) {
        return dict(a) && dict(b) && Object.keys(a).length===Object.keys(b).length &&
            Object.keys(a).every(function (k) {return own(b,k);});
    }
    function stable(value) {
        // JS enumerates integer-looking keys numerically. The native exporter sorts their string forms.
        var out=[], bytes=0, visits=0;
        function write(s) { bytes+=s.length; need(bytes<=maxPickle,"Room data is too large."); out.push(s); }
        function visit(v,depth) {
            need(++visits<=100000 && depth<=64,"Room data is too complex.");
            var arr=Array.isArray(v);
            if (arr || dict(v)) {
                write(arr?"[":"{");
                (arr ? v : Object.keys(v).sort()).forEach(function (item,i) {
                    if (i) {write(",");}
                    if (!arr) {write(JSON.stringify(item));write(":");}
                    visit(arr?item:v[item],depth+1);
                });
                write(arr?"]":"}");
            } else {
                need(typeof v==="string" || typeof v==="boolean" || v===null || integer(v),"Unsupported room value.");
                write(JSON.stringify(v));
            }
        }
        visit(value,0);return out.join("");
    }

    // Only the binary data forms actually needed by the generator are recognized.
    // The two allowed type names are private sentinel identities and are never resolved as callables.
    function decode(bytes) {
        var invalid="Invalid or unsupported generator data.", stack=[], marks=[], memo=[], meta=new WeakMap();
        var slotClass={}, typeClass={}, mark={}, at=0, end=bytes.length, frameEnd=0, ops=0;
        need(end>2 && end<=maxPickle && bytes[0]===128 && (bytes[1]===4 || bytes[1]===5),invalid);
        at=2;
        function read(n) { need(n>=0 && at+n<=end && (!frameEnd || at+n<=frameEnd),invalid);var p=at;at+=n;return p; }
        function octet() { return bytes[read(1)]; }
        function uint(n) { var p=read(n), v=0;for(var i=n-1;i>=0;i--){v=v*256+bytes[p+i];} need(integer(v),invalid);return v; }
        function longValue() {
            var n=octet();need(n<=7,"An integer exceeds the supported range.");var p=read(n), v=n && bytes[p+n-1]>=128?-1:0;
            for(var i=n-1;i>=0;i--){v=v*256+bytes[p+i];}
            need(integer(v),"An integer exceeds the supported range.");return v;
        }
        function string(n) {
            need(n<=65536,"A room string exceeds the supported length.");var p=read(n), raw=bytes.subarray(p,p+n);
            var s=codec.strFromU8(raw), check=codec.strToU8(s);
            need(check.length===n && check.every(function (v,i) {return v===raw[i];}),"Invalid UTF-8 in room data.");return s;
        }
        function collection(kind,values) {
            var v=kind==="dict"?Object.create(null):values||[];
            meta.set(v,{kind:kind,seen:0});return v;
        }
        function isKind(v,kind) {return v && typeof v==="object" && meta.has(v) && meta.get(v).kind===kind;}
        function pop() {need(stack.length && stack[stack.length-1]!==mark,invalid);return stack.pop();}
        function group() {need(marks.length,invalid);var i=marks.pop(), values=stack.splice(i+1);stack.pop();return values;}
        function top() {need(stack.length && stack[stack.length-1]!==mark,invalid);return stack[stack.length-1];}
        function append(kind,values) {
            var dst=top();need(isKind(dst,kind) && dst.length+values.length<=40000,invalid);
            values.forEach(function (v) {dst.push(v);});
        }
        function assign(values) {
            var dst=top();need(isKind(dst,"dict") && !(values.length%2),invalid);
            for(var i=0;i<values.length;i+=2) {
                var key=values[i];need((typeof key==="string" || integer(key)) && !own(dst,key),invalid);
                need(key!=="__proto__" && key!=="prototype" && key!=="constructor",invalid);
                dst[key]=values[i+1];
            }
        }
        function completed(v,depth) {
            need(depth<=64,"Nested room data exceeds the supported depth.");
            if (!v || typeof v!=="object") {return;}
            need(meta.has(v),invalid);
            var info=meta.get(v);need(info.seen!==1,"Cyclic room data is unsupported.");
            if (info.seen===2) {return;}
            info.seen=1;Object.keys(v).forEach(function (k) {completed(v[k],depth+1);});info.seen=2;
        }
        while (at<end) {
            if (frameEnd===at) {frameEnd=0;}
            need(++ops<=180000 && stack.length<=10000 && memo.length<=40000 && marks.length<=64,invalid);
            var op=octet(), a,b,c,n;
            switch(op) {
            case 149: // FRAME
                need(frameEnd===0,invalid);n=uint(8);need(n>0 && n<=end-at,invalid);frameEnd=at+n;break;
            case 40: marks.push(stack.length); stack.push(mark);break;
            case 78: stack.push(null);break;
            case 136: case 137: stack.push(op===136);break;
            case 75: stack.push(octet());break;
            case 77: stack.push(uint(2));break;
            case 74: stack.push(uint(4)|0);break;
            case 138: stack.push(longValue());break;
            case 140: case 88: n=op===140?octet():uint(4);stack.push(string(n));break;
            case 148: memo.push(top());break;
            case 104: case 106: n=op===104?octet():uint(4);need(n<memo.length,invalid);stack.push(memo[n]);break;
            case 125: stack.push(collection("dict"));break;
            case 93: stack.push(collection("list"));break;
            case 143: stack.push(collection("set"));break;
            case 41: stack.push(collection("tuple"));break;
            case 116: stack.push(collection("tuple",group()));break;
            case 133: a=pop();stack.push(collection("tuple",[a]));break;
            case 134: b=pop();a=pop();stack.push(collection("tuple",[a,b]));break;
            case 135: c=pop();b=pop();a=pop();stack.push(collection("tuple",[a,b,c]));break;
            case 97: a=pop();append("list",[a]);break;
            case 101: append("list",group());break;
            case 144: append("set",group());break;
            case 117: assign(group());break;
            case 115: b=pop();a=pop();assign([a,b]);break;
            case 147: // STACK_GLOBAL
                b=pop();a=pop();need(a==="NetUtils" && (b==="SlotType" || b==="NetworkSlot"),"Unsupported object type in seed ZIP.");
                stack.push(b==="SlotType"?typeClass:slotClass);break;
            case 82: // REDUCE encodes SlotType.player as a single integer.
                b=pop();a=pop();need(a===typeClass && isKind(b,"tuple") && b.length===1 && b[0]===1,
                    "Group slots and unsupported room objects cannot be imported.");stack.push(1);break;
            case 129: // NEWOBJ encodes the four plain fields of the NetworkSlot named tuple.
                b=pop();a=pop();need(a===slotClass && isKind(b,"tuple") && b.length===4 && name(b[0]) && name(b[1]) &&
                    b[2]===1 && isKind(b[3],"tuple") && !b[3].length,invalid);stack.push(b);break;
            case 46:
                need(at===end && !marks.length && stack.length===1 && isKind(top(),"dict"),invalid);
                completed(top(),0);return top();
            default: throw Error("Unsupported generator opcode "+op+".");
            }
        }
        throw Error(invalid);
    }

    function unzlib(bytes) {
        need(bytes.length>7 && bytes.length<=maxMember && bytes[0]===3,"Use an Archipelago 0.6.7 generator ZIP.");
        var data=bytes.subarray(1), chunks=[], length=0, s1=1, s2=0;
        var stream=new codec.Unzlib(function (part) {
            length+=part.length;need(length<=maxPickle,"The expanded room is too large.");chunks.push(part);
            for (var i=0;i<part.length;i++) {s1=(s1+part[i])%65521;s2=(s2+s1)%65521;}
        });
        for (var i=0;i<data.length;i+=1024) {stream.push(data.subarray(i,i+1024),i+1024>=data.length);}
        var n=data.length-4;
        need(s2*65536+s1===data[n]*16777216+data[n+1]*65536+data[n+2]*256+data[n+3],"Room checksum failed.");
        var all=new Uint8Array(length), at=0;chunks.forEach(function (v) {all.set(v,at);at+=v.length;});return all;
    }
    function readRoom(source) {
        need(source.size<=4*1024*1024,"The seed ZIP exceeds 4 MiB.");
        return zip.directory(source,function (entries) {
            var matches=entries.filter(function (e) {return /\.archipelago$/i.test(e.name);});
            need(matches.length===1,"The generator ZIP must contain exactly one .archipelago file.");
            need(matches[0].size<=maxMember,"The compressed room exceeds 1 MiB.");return matches;
        }).then(function (info) {
            var e=info.entries[0], data=new Uint8Array(e.size), at=0;
            return zip.extract(source,e,info.boundary,function (bytes) {data.set(bytes,at);at+=bytes.length;})
                .then(function () {return decode(unzlib(data));});
        });
    }

    function textBuffer(text) {
        var crypt=Windows.Security.Cryptography;
        return crypt.CryptographicBuffer.convertStringToBinary(text,crypt.BinaryStringEncoding.utf8);
    }
    function digest(text) {
        if (node) {return require("crypto").createHash("sha256").update(text,"utf8").digest("hex");}
        var crypt=Windows.Security.Cryptography, core=crypt.Core;
        var alg=core.HashAlgorithmProvider.openAlgorithm(core.HashAlgorithmNames.sha256);
        return crypt.CryptographicBuffer.encodeToHexString(alg.hashData(textBuffer(text))).toLowerCase();
    }
    function supportedVersion(v) {
        return Array.isArray(v) && v.length===3 && v.every(function (part) {return integer(part) && part>=0;}) &&
            v[0]===0 && (v[1]<6 || (v[1]===6 && v[2]<=7));
    }
    function build(room,reference) {
        var slots=room.slot_info, seed=room.seed_name;
        need(stable(room.version)==="[0,6,7]" && room.race_mode===0,"Use a non-race Archipelago 0.6.7 room.");
        need(name(seed) && dict(slots) && (Object.keys(slots).length===2 || Object.keys(slots).length===3),
            "Use Ocarina of Time and Majora’s Mask slots, optionally with Twilight Princess.");
        var minimum=room.minimum_versions;
        need(stable(room.tags)==='["AP"]' && dict(minimum) && supportedVersion(minimum.server) &&
            sameKeys(slots,minimum.clients) && Object.keys(slots).every(function (s) {return supportedVersion(minimum.clients[s]);}),
            "This room requires another server, client version or game mode.");
        var keys=Object.keys(slots), logins=Object.create(null), players=Object.create(null);
        var byGame=Object.create(null), itemNames=Object.create(null), plan={format:1,seed:seed,slots:Object.create(null)};
        Object.keys(reference.slots).forEach(function (s) {var v=reference.slots[s];byGame[v.game]=v;});
        need(sameKeys(slots,room.locations) && sameKeys(slots,room.slot_data) && sameKeys(slots,room.precollected_items) &&
            dict(room.connect_names),"Each player must have one slot and an item table.");
        Object.keys(room.connect_names).forEach(function (login) {
            var p=room.connect_names[login];
            need(name(login) && Array.isArray(p) && p.length===2 && p[0]===0 && integer(p[1]) && own(slots,p[1]) && !own(logins,p[1]),
                "Use one team with one login per player.");logins[p[1]]=login;
        });
        keys.forEach(function (s) {
            var info=slots[s], code=Array.isArray(info) && own(worlds,info[1]) && worlds[info[1]];
            need(/^[1-3]$/.test(s) && code && !own(players,code) && own(byGame,info[1]) &&
                info.length===4 && name(info[0]) && info[2]===1 && Array.isArray(info[3]) && !info[3].length && own(logins,s),
                "Use one player per supported game and disable item links.");
            players[code]=logins[s];var trusted=byGame[info[1]], locs=room.locations[s], options=room.slot_data[s];
            need(sameKeys(trusted.locations,locs),"This room uses different checks from the supplied "+info[1]+" player settings.");
            need(sameKeys(trusted.options,options),"Unsupported "+info[1]+" options.");
            var variable=code==="oot"?["archipelago_seed","static_hints","hintable_items"]:
                code==="mm"?["random_seed"]:["seed","placements"];
            Object.keys(options).forEach(function (key) {
                if (variable.indexOf(key)<0) {
                    need(stable(options[key])===stable(trusted.options[key]),"Generate with the supplied "+info[1]+" settings. Different option: "+key+".");
                }
            });
            var pkg=room.datapackage && room.datapackage[info[1]], items=pkg && pkg.item_name_to_id;
            need(dict(items) && digest(stable(items))===itemHashes[code],"The installed engine uses another "+info[1]+" item table.");
            var names=Object.create(null);Object.keys(items).forEach(function (n) {names[items[n]]=n;});itemNames[s]=names;
            var start=room.precollected_items[s];
            need(Array.isArray(start) && start.length<=1024 && start.every(function (n) {return integer(n) && own(names,n);}),
                "Unknown starting item for "+info[1]+".");
            plan.slots[s]={game:info[1],name:info[0],login:logins[s],options:options,locations:locs,start:start};
        });
        need(players.oot && players.mm && (keys.length===2 || players.tp),"Missing an Ocarina of Time or Majora’s Mask player.");
        keys.forEach(function (s) {
            var slot=plan.slots[s], code=worlds[slot.game], o=slot.options, locs=slot.locations;
            Object.keys(locs).forEach(function (id) {
                var row=locs[id];
                need(Array.isArray(row) && row.length===3 && integer(row[0]) && integer(row[1]) && own(slots,row[1]) &&
                    own(itemNames[row[1]],row[0]) && integer(row[2]) && row[2]>=0 && row[2]<=7,
                    "Location "+id+" contains an unknown item, player, or classification.");
                if (code==="mm" && excludedMm.indexOf(Number(id)-0x3469420000000)>=0) {
                    need(!(row[2]&1),"MM progression is at an unsupported native check. Generate with the supplied Termina.yaml exclusions.");
                }
            });
            if (code==="oot" || code==="mm") {
                var random=code==="oot"?o.archipelago_seed:o.random_seed;
                need(integer(random) && random>=0 && random<=4294967295,"Invalid game random seed.");
            }
            if (code==="oot") {
                need(Array.isArray(o.hintable_items) && o.hintable_items.length<=256 &&
                    o.hintable_items.every(function (id) {return integer(id) && own(itemNames[s],id);}),"Invalid hint item list.");
                need(sameKeys(o.static_hints,byGame[slot.game].options.static_hints),"Unsupported Ocarina of Time hint table.");
                Object.keys(o.static_hints).forEach(function (k) {
                    var list=o.static_hints[k];
                    need(Array.isArray(list) && list.length<=32 && list.every(function (pair) {
                        return Array.isArray(pair) && pair.length===2 && integer(pair[0]) && integer(pair[1]) &&
                            own(slots,pair[0]) && own(room.locations[pair[0]],pair[1]);
                    }),"Unsupported hint location in "+k+".");
                });
            }
            if (code==="tp") {
                need(o.seed===seed && sameKeys(o.placements,o.location_ids),"The Twilight Princess placements do not match this room.");
                Object.keys(o.placements).forEach(function (loc) {
                    var v=o.placements[loc], row=locs[o.location_ids[loc]], expected=itemNames[row[1]][row[0]];
                    var ok=row[1]===Number(s) ? v===expected : dict(v) && v.item==="Archipelago Item" &&
                        v.name===expected && v.player===slots[row[1]][0] && integer(v.flags) && v.flags>=0 && v.flags<16 &&
                        (v.flags&7)===row[2];
                    need(ok,"Twilight Princess has an inconsistent placement at "+loc+".");
                });
            }
        });
        var text=stable(plan);return {text:text,entry:{id:digest(text),seed:seed,players:players}};
    }

    function folders(local) {
        var open=Windows.Storage.CreationCollisionOption.openIfExists;
        return Promise.resolve(local.createFolderAsync("Archipelago",open)).then(function (a) {
            return a.createFolderAsync("solo",open);
        }).then(function (solo) {
            return Promise.resolve(solo.createFolderAsync("imported",open)).then(function (index) {return {solo:solo,index:index};});
        });
    }
    function reference(room) {
        var pkg=Windows.ApplicationModel.Package.current, dir;
        return Promise.resolve(pkg.installedLocation.getFolderAsync("hub")).then(function (hub) {return hub.getFolderAsync("campaigns");})
            .then(function (d) {dir=d;return d.getFileAsync(Object.keys(room.slot_info||{}).length===3?"twilight.json":"index.json");})
            .then(function (f) {return Windows.Storage.FileIO.readTextAsync(f);})
            .then(function (t) {
                var id=JSON.parse(t).id;need(/^[a-f0-9]{64}$/.test(id),"Missing the installed generator profile.");
                return dir.getFileAsync(id+".json");
            }).then(function (f) {return Windows.Storage.FileIO.readTextAsync(f);}).then(JSON.parse);
    }
    function atomic(dir,fileName,body) {
        var st=Windows.Storage, tmp;
        return Promise.resolve(dir.createFileAsync("seed-import.tmp",st.CreationCollisionOption.generateUniqueName))
            .then(function (file) {tmp=file;return st.FileIO.writeBufferAsync(tmp,textBuffer(body));})
            .then(function () {return tmp.renameAsync(fileName,st.NameCollisionOption.replaceExisting);})
            .then(null,function (err) {
                if (!tmp) {throw err;}
                return Promise.resolve(tmp.deleteAsync()).then(function () {throw err;},function () {throw err;});
            });
    }
    function validEntry(entry,id) {
        if (!dict(entry) || entry.id!==id || !name(entry.seed) || !dict(entry.players)) {return false;}
        var p=entry.players, ks=Object.keys(p);
        return (ks.length===2 || ks.length===3) && own(p,"oot") && own(p,"mm") &&
            ks.every(function (k) {return (k==="oot" || k==="mm" || k==="tp") && name(p[k]);});
    }
    function list(local) {
        var st=Windows.Storage;
        return folders(local).then(function (dirs) {
            var query=st.Search.CommonFileQuery.defaultQuery, entries=[];
            function page(offset) {
                return Promise.resolve(dirs.index.getFilesAsync(query,offset,32)).then(function (files) {
                    var chain=Promise.resolve(), count=files.size;
                    for (var i=0;i<count;i++) {(function (f) {
                        var id=f.name.slice(0,-5);
                        if (!/^[a-f0-9]{64}\.json$/.test(f.name)) {return;}
                        chain=chain.then(function () {
                            return Promise.resolve(f.getBasicPropertiesAsync()).then(function (p) {
                                if (p.size>4096) {return;}
                                return Promise.resolve(st.FileIO.readTextAsync(f)).then(function (text) {
                                    var e=JSON.parse(text);
                                    if (validEntry(e,id)) {return Promise.resolve(dirs.solo.tryGetItemAsync(id+".json"))
                                        .then(function (plan) {if (plan) {entries.push(e);}});}
                                });
                            }).then(null,function () { /* A removed or unreadable entry does not hide other rooms. */ });
                        });
                    }(files.getAt(i)));}
                    return chain.then(function () {return count===32?page(offset+count):entries;});
                });
            }
            return page(0);
        });
    }
    function run(local,progress) {
        var stream=null;progress=progress||function () {};
        return Promise.resolve().then(function () {
            progress("Reading the generator ZIP…");return local.getFolderAsync("Imports");
        }).then(function (dir) {return dir.tryGetItemAsync("Zelda-Seed.zip");})
            .then(function (file) {need(file && file.openReadAsync,"Upload Imports/Zelda-Seed.zip through Device Portal first.");return file.openReadAsync();})
            .then(function (opened) {stream=opened;return readRoom(zip.readHandle(opened));})
            .then(function (room) {
                stream.close();stream=null;progress("Checking player settings, items and locations…");
                return reference(room).then(function (profile) {return build(room,profile);});
            }).then(function (result) {
                progress("Saving the campaign…");var id=result.entry.id;
                return folders(local).then(function (dirs) {
                    return atomic(dirs.solo,id+".json",result.text).then(function () {
                        return atomic(dirs.index,id+".json",stable(result.entry));
                    });
                }).then(function () {return result.entry;});
            }).then(null,function (err) {if (stream) {stream.close();}throw err;});
    }
    if (node) {module.exports={readRoom:readRoom,decode:decode,build:build,stable:stable,unzlib:unzlib,run:run,list:list};}
    else {root.ZeldaSoloImport={run:run,list:list};}
}(this));
