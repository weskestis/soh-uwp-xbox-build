/* Stream a standard or ZIP64 Wii U game into LocalState, one file at a time. */
(function (root) {
    "use strict";
    var codec = typeof module !== "undefined" ? require("./inflate.js") : root.fflate;
    var maxIndex = 32 * 1024 * 1024;
    var chunkSize = 256 * 1024;
    function need(ok, message) { if (!ok) { throw Error(message); } }
    function u16(a, p) { return a[p] | a[p + 1] << 8; }
    function u32(a, p) { return (u16(a, p) + 65536 * u16(a, p + 2)) >>> 0; }
    function u64(a, p) {
        var hi = u32(a, p + 4);
        need(hi < 0x200000, "ZIP offset exceeds the supported range.");
        return hi * 4294967296 + u32(a, p);
    }
    function readAt(source, at, count) {
        need(at >= 0 && count >= 0 && at + count <= source.size, "Incomplete or inconsistent ZIP file.");
        return Promise.resolve(source.read(at, count)).then(function (data) {
            need(data.length === count, "The uploaded ZIP ended early."); return data;
        });
    }
    function safePath(name) {
        need(name.length <= 1024 && !/[\\:\x00-\x1f<>"|?*]/.test(name), "Unsupported path in ZIP.");
        var parts = name.replace(/\/$/, "").split("/");
        parts.forEach(function (s) {
            need(s && s !== "." && s !== ".." && !/[ .]$/.test(s) && s.length <= 255 &&
                !/^(con|prn|aux|nul|com[0-9]|lpt[0-9])(\.|$)/i.test(s), "Invalid file name in ZIP.");
        });
        return name;
    }
    function parseDirectory(bytes, count, boundary, selectEntries) {
        var p = 0, entries = [];
        for (var i = 0; i < count; i++) {
            need(p + 46 <= bytes.length && u32(bytes, p) === 0x02014b50, "Invalid ZIP file directory.");
            var flags = u16(bytes,p+8), method = u16(bytes,p+10), crc = u32(bytes,p+16);
            var values = [u32(bytes,p+24), u32(bytes,p+20), u32(bytes,p+42)];
            var n = u16(bytes,p+28), x = u16(bytes,p+30), c = u16(bytes,p+32), end = p+46+n+x;
            need(end+c <= bytes.length && u16(bytes,p+34) === 0, "Spanned ZIP files are unsupported.");
            var name = safePath(codec.strFromU8(bytes.subarray(p+46,p+46+n)));
            for (var j=p+46+n; j<end;) {
                need(j+4 <= end, "Invalid ZIP extra field.");
                var type = u16(bytes,j), len = u16(bytes,j+2), start = j+4; j=start+len;
                need(j <= end, "Truncated ZIP extra field.");
                if (type === 1) {
                    values = values.map(function (v) {
                        if (v !== 0xffffffff) { return v; }
                        need(start + 8 <= j, "Missing ZIP64 field.");
                        var total = u64(bytes,start); start+=8; return total;
                    });
                }
            }
            need(values[2] < boundary && !(flags & 1) && (method === 0 || method === 8),
                "Use a single, unencrypted ZIP with stored or deflated files.");
            entries.push({name:name,size:values[0],compressed:values[1],offset:values[2],crc:crc,method:method});
            p=end+c;
        }
        need(p === bytes.length, "Unexpected ZIP directory data.");
        if (selectEntries) { return selectEntries(entries); }
        var roots = entries.filter(function (e) { return /(^|\/)code\/cking\.rpx$/i.test(e.name) && e.size; });
        need(roots.length === 1, "ZIP must contain one game with code/cking.rpx.");
        var prefix = roots[0].name.slice(0,-"code/cking.rpx".length), seen = Object.create(null);
        var game = entries.filter(function (e) {
            return e.name.indexOf(prefix) === 0 && /^(code|content|meta)\//i.test(e.name.slice(prefix.length)) && !/\/$/.test(e.name);
        });
        game.forEach(function (e) {
            e.path = e.name.slice(prefix.length);
            var key = e.path.toLowerCase();
            need(!seen[key], "ZIP contains duplicate destination files.");
            seen[key]=true;
        });
        need(seen["meta/meta.xml"] && game.some(function (e) { return /^content\//i.test(e.path) && e.size; }),
            "ZIP must include the extracted content tree and meta/meta.xml.");
        return game;
    }
    function directory(source, selectEntries) {
        var length = Math.min(source.size,65557), begin=source.size-length;
        return readAt(source,begin,length).then(function (a) {
            var i = a.length-22;
            while (i>=0 && !(u32(a,i) === 0x06054b50 && i+22+u16(a,i+20) === a.length)) { i--; }
            need(i >= 0 && u16(a,i+4) === 0 && u16(a,i+6) === 0 && u16(a,i+8) === u16(a,i+10),
                "Use a finished, single-file ZIP archive.");
            var info = {count:u16(a,i+10),bytes:u32(a,i+12),offset:u32(a,i+16)};
            if (info.count !== 65535 && info.bytes !== 0xffffffff && info.offset !== 0xffffffff) { return info; }
            return readAt(source,begin+i-20,20).then(function (locator) {
                need(u32(locator,0) === 0x07064b50 && u32(locator,4) === 0 && u32(locator,16) === 1, "Invalid ZIP64 locator.");
                return readAt(source,u64(locator,8),56);
            }).then(function (z) {
                need(u32(z,0) === 0x06064b50 && !u32(z,16) && !u32(z,20) && u64(z,24) === u64(z,32), "Invalid ZIP64 directory.");
                return {count:u64(z,32),bytes:u64(z,40),offset:u64(z,48)};
            });
        }).then(function (info) {
            need(info.bytes <= maxIndex && info.count <= 200000, "The ZIP directory is too large.");
            return readAt(source,info.offset,info.bytes).then(function (a) {
                return {entries:parseDirectory(a,info.count,info.offset,selectEntries), boundary:info.offset};
            });
        });
    }
    var crcTable = new Uint32Array(256);
    for (var ii=0;ii<256;ii++) {
        var bits=ii;
        for (var jj=0;jj<8;jj++) { bits=(bits>>>1)^((bits&1)?0xedb88320:0); }
        crcTable[ii]=bits;
    }
    function extract(source, entry, boundary, put) {
        var crc=0xffffffff, total=0;
        function output(bytes) {
            total+=bytes.length;
            need(total <= entry.size, "Inflated data exceeds the size in the ZIP directory.");
            for (var i=0;i<bytes.length;i++) { crc=crcTable[(crc ^ bytes[i]) & 255] ^ (crc>>>8); }
        }
        return readAt(source,entry.offset,30).then(function (h) {
            need(u32(h,0)===0x04034b50 && !(u16(h,6)&1) && u16(h,8)===entry.method, "Invalid local ZIP header.");
            var offset=entry.offset+30+u16(h,26)+u16(h,28), end=offset+entry.compressed;
            need(end <= boundary, "File crosses ZIP directory boundary.");
            var pieces, inf = entry.method===8 ? new codec.Inflate(function (data) { output(data); pieces.push(data); }) : null;
            function page() {
                if (offset===end) {
                    need(total===entry.size && ((crc^0xffffffff)>>>0) === entry.crc,"CRC or file size mismatch for "+entry.path);
                    return;
                }
                return readAt(source,offset,Math.min(chunkSize,end-offset)).then(function (data) {
                    if (!inf) { offset+=data.length; output(data); return put(data); }
                    var at=0;
                    function piece() {
                        if (at===data.length) { return; }
                        var next=Math.min(at+16384,data.length);
                        pieces=[]; offset+=next-at; inf.push(data.subarray(at,next),offset===end); at=next;
                        // Flush chunks to disk before expanding more input.
                        return pieces.reduce(function (chain, bytes) {
                            return chain.then(function () { return put(bytes); });
                        },Promise.resolve()).then(piece);
                    }
                    return piece();
                }).then(page);
            }
            return page();
        });
    }
    function readHandle(stream) {
        return {size:stream.size,read:function (offset,count) {
            if (!count) { return Promise.resolve(new Uint8Array(0)); }
            var input=stream.getInputStreamAt(offset);
            var r=new Windows.Storage.Streams.DataReader(input);
            return Promise.resolve(r.loadAsync(count)).then(function (got) {
                var bytes=new Uint8Array(got); r.readBytes(bytes); return bytes;
            }).then(function (v) {r.close();return v;},function (e) {r.close();throw e;});
        }};
    }
    function emptyTree(folder, label) {
        return Promise.resolve(folder.getItemsAsync()).then(function (items) {
            var chain=Promise.resolve();
            for (var i=0;i<items.size;i++) { (function (item) {
                chain=chain.then(function () {
                    need(item.isOfType(Windows.Storage.StorageItemTypes.folder), label + " already contains files. Move the existing folder in Device Portal before importing here.");
                    return emptyTree(item, label);
                });
            }(items.getAt(i))); }
            return chain;
        });
    }
    function publish(stage, parent, label) {
        var collision=Windows.Storage.NameCollisionOption.failIfExists;
        return Promise.resolve(parent.tryGetItemAsync(label)).then(function (old) {
            if (!old) {return stage.renameAsync(label,collision);}
            return emptyTree(old,label).then(function () {
                return old.renameAsync(label+"-empty-"+Date.now(),collision);
            }).then(function () {
                return emptyTree(old,label).then(function () {return stage.renameAsync(label,collision);})
                    .then(null,function (e) {
                        return Promise.resolve(old.renameAsync(label,collision)).then(function () {throw e;});
                    });
            }); // The prior skeleton stays at its new name, including any concurrent Portal upload.
        });
    }
    function writeTreeEntry(st, input, folder, entry, boundary) {
        var pos=entry.path.lastIndexOf("/");
        return folder(pos < 0 ? "" : entry.path.slice(0,pos)).then(function (f) {
            return f.createFileAsync(entry.path.slice(pos+1),st.CreationCollisionOption.failIfExists);
        }).then(function (f) {return f.openAsync(st.FileAccessMode.readWrite);}).then(function (target) {
            var writer=new st.Streams.DataWriter(target);
            function close() { try {writer.detachStream();} finally {writer.close();target.close();} }
            function drain() {
                var pending=writer.unstoredBufferLength;
                if (!pending) {return Promise.resolve();}
                return Promise.resolve(writer.storeAsync()).then(function (n) {need(n===pending,"Incomplete disk write.");});
            }
            return extract(input,entry,boundary,function (data) {
                if (!data.length) {return;}
                writer.writeBytes(data);
                if (writer.unstoredBufferLength >= 524288) {return drain();}
            }).then(drain).then(function () {return writer.flushAsync();}).then(function (ok) {
                need(ok,"Could not flush the extracted file.");
            }).then(close,function (e) {close();throw e;});
        });
    }
    var running=false;
    function importTree(local, progress, spec) {
        if (running) { return Promise.reject(Error("An import is already running.")); }
        running=true;
        var st=Windows.Storage, stream,stage,ww, marker, input, display, displayActive=false;
        var folders=Object.create(null);
        var store=st.ApplicationData.current.localSettings.values;
        var stageKey=spec.stageKey, label=spec.target;
        function folder(path) {
            if (!path) {return Promise.resolve(stage);}
            if (!folders[path]) {
                var split=path.lastIndexOf("/");
                folders[path]=folder(path.slice(0,split<0?0:split)).then(function (f) {
                    return f.createFolderAsync(path.slice(split+1),st.CreationCollisionOption.openIfExists);
                });
            }
            return folders[path];
        }
        function cleanup() {if (displayActive) {display.requestRelease();} if (stream) {stream.close();} running=false;}
        return Promise.resolve().then(function () {
            display=new Windows.System.Display.DisplayRequest(); display.requestActive(); displayActive=true;
            return Promise.resolve(local.getFolderAsync("Imports")).then(function (dir) {
                return dir.tryGetItemAsync(spec.file);
            }).then(function (file) {
                if (!file && spec.fallback) {return spec.fallback(local,progress);}
                need(file && file.isOfType(st.StorageItemTypes.file),"Upload Imports/"+spec.file+" through Device Portal first.");
                return Promise.resolve(file.openReadAsync()).then(function (opened) {
                    var handle=readHandle(opened);
                    handle.close=function () {opened.close();};
                    return handle;
                });
            });
        }).then(function (source) {
            stream=source; input=source; return directory(input,spec.select);
        }).then(function (info) {
            var checked=spec.validate ? spec.validate(input,info) : Promise.resolve();
            return spec.parents.reduce(function (chain,name) {
                return chain.then(function (dir) {return dir.createFolderAsync(name,st.CreationCollisionOption.openIfExists);});
            },Promise.resolve(checked).then(function () {return local;})).then(function (parent) {
                ww=parent;return ww.tryGetItemAsync(label);
            }).then(function (old) {if(old){return emptyTree(old,label);}}).then(function () {
                var previous=store.hasKey(stageKey) ? store.lookup(stageKey) : null;
                if (typeof previous === "string" && /^HD-import-[0-9]+-[0-9]+$/.test(previous)) {
                    return Promise.resolve(ww.tryGetItemAsync(previous)).then(function (stale) {if (stale) {return stale.deleteAsync();}});
                }
            }).then(function () {
                marker="HD-import-"+Date.now()+"-"+Math.floor(Math.random()*1000000000);
                return ww.createFolderAsync(marker,st.CreationCollisionOption.failIfExists);
            }).then(function (dir) {
                stage=dir;store.insert(stageKey,marker);
                var index=0, last=0;
                function next() {
                    if (index===info.entries.length) {return;}
                    var entry=info.entries[index++];
                    if (Date.now()-last>250 || index===1 || index===info.entries.length) {
                        last=Date.now();progress("Importing "+index+" / "+info.entries.length+" · "+entry.path);
                    }
                    return writeTreeEntry(st,input,folder,entry,info.boundary).then(next);
                }
                return next();
            }).then(function () {return publish(stage,ww,label);}).then(function () {stage=null;store.remove(stageKey);});
        }).then(function () {cleanup();return true;},function (e) {
            function finish() {cleanup();throw e;}
            if (!stage || stage.name === label) {return finish();}
            return Promise.resolve(stage.deleteAsync()).then(function () {store.remove(stageKey);return finish();},finish);
        });
    }
    function run(local,progress) {
        return importTree(local,progress,{file:"WindWakerHD.zip",parents:["WWHD"],target:"Games",stageKey:"ZeldaWwhdImportStage",
            fallback:root.ZeldaHdSplit && root.ZeldaHdSplit.getSource});
    }
    var api={run:run,importTree:importTree,directory:directory,extract:extract,readHandle:readHandle,writeTreeEntry:writeTreeEntry};
    if (typeof module !== "undefined" && module.exports) {module.exports=api;} else {root.ZeldaWwhdImport=api;}
}(this));
