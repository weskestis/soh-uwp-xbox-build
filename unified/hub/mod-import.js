/* Install a manifested WWHD data mod. The native mod manager owns enable/disable. */
(function (root) {
    "use strict";
    var zip = typeof module !== "undefined" ? require("./wwhd-import.js") : root.ZeldaWwhdImport;
    var codec = typeof module !== "undefined" ? require("./inflate.js") : root.fflate;
    function requireValue(ok, message) { if (!ok) { throw Error(message); } }

    function modEntries(raw) {
        var files = raw.filter(function (entry) {
            return !/\/$/.test(entry.name) && !/(^|\/)(__MACOSX\/|\.DS_Store$)/.test(entry.name);
        });
        var manifests = files.filter(function (entry) { return /(^|\/)manifest\.json$/i.test(entry.name); });
        requireValue(manifests.length === 1, "Include one WWHD mod with a manifest.json.");
        var prefix = manifests[0].name.slice(0, -"manifest.json".length);
        var seen = Object.create(null);
        files.forEach(function (entry) {
            requireValue(entry.name.indexOf(prefix) === 0, "Pack contains files outside its mod folder.");
            entry.path = entry.name.slice(prefix.length);
            var key = entry.path.toLowerCase();
            requireValue(!seen[key], "Duplicate file in mod ZIP.");
            seen[key] = true;
            requireValue(!/\.(exe|dll|sys|com|msi|msix|appx|bat|cmd|ps1|vbs|vbe|js|jse|wsf|scr|sh|py|lua|so|dylib|rpx|rpl|elf|obj|o|a|wasm|jar|class|lnk|url|asm)$/i.test(entry.path),
                "This importer accepts data-only mods. The archive contains " + entry.path);
        });
        return files;
    }
    function validFolder(path) {
        return typeof path === "string" && path.split("/").every(function (s) {
            return s && s !== "." && s !== ".." && !/[\\:\x00-\x1f]/.test(s);
        });
    }
    function validate(manifest, entries) {
        requireValue(manifest && manifest.format_version === 1 && (manifest.game_id === "wwhd" || manifest.game_id === "wwhd-usa"),
            "The manifest must target WWHD using format_version 1.");
        requireValue(typeof manifest.id === "string" && /^[a-z0-9_-][a-z0-9_.-]{0,63}$/.test(manifest.id) &&
            !/[.]$/.test(manifest.id) && !/^(con|prn|aux|nul|com[0-9]|lpt[0-9])(\.|$)/i.test(manifest.id),
            "Invalid WWHD mod ID.");
        requireValue(typeof manifest.name === "string" && manifest.name.trim() && typeof manifest.version === "string" && manifest.version,
            "Missing mod name or version.");
        requireValue(["content","cemu","settings"].indexOf(manifest.kind) >= 0 && !manifest.binaries && !manifest.guest &&
            (!manifest.setup || (Array.isArray(manifest.setup) && manifest.setup.length === 0)),
            "Use a content, graphics or settings mod without executable setup steps.");
        var payload = "";
        if (manifest.kind === "content") { payload = manifest.content_dir; }
        if (manifest.kind === "cemu") { payload = manifest.cemu_dir; }
        if (manifest.kind !== "settings") {
            requireValue((manifest.kind === "cemu" && payload === "") || validFolder(payload), "Missing or invalid mod payload directory.");
            var base = payload ? payload.toLowerCase() + "/" : "";
            requireValue(entries.some(function (entry) {
                var path = entry.path.toLowerCase();
                return manifest.kind === "cemu" ? path === base + "rules.txt" :
                    path !== "manifest.json" && path.indexOf(base) === 0 && entry.size > 0;
            }), "The mod's content or graphics rules are missing.");
        }
        return manifest;
    }
    function inspect(source) {
        return zip.directory(source, modEntries).then(function (info) {
            var file = info.entries.filter(function (entry) { return entry.path.toLowerCase() === "manifest.json"; })[0];
            requireValue(file.size > 0 && file.size <= 1048576, "Invalid manifest size.");
            var bytes = new Uint8Array(file.size), at=0;
            return zip.extract(source,file,info.boundary,function (chunk) { bytes.set(chunk,at); at += chunk.length; })
                .then(function () {
                    info.mod = validate(JSON.parse(codec.strFromU8(bytes).replace(/^\uFEFF/,"")), info.entries);
                    return info;
                });
        });
    }

    var busy = false;
    function run(local, progress) {
        if (busy) { return Promise.reject(Error("A mod import is already running.")); }
        busy = true;
        var st = Windows.Storage, stream, stage, parent, marker, info, source, active = false, display;
        var collision = st.CreationCollisionOption;
        var stageKey = "ZeldaHdModImportStage";
        var store = st.ApplicationData.current.localSettings.values;
        var folders = Object.create(null);
        function folder(path) {
            if (!path) { return Promise.resolve(stage); }
            if (!folders[path]) {
                var at = path.lastIndexOf("/");
                folders[path] = folder(at < 0 ? "" : path.slice(0,at)).then(function (dir) {
                    return dir.createFolderAsync(path.slice(at+1), collision.openIfExists);
                });
            }
            return folders[path];
        }
        function release() {
            busy = false;
            if (active) { display.requestRelease(); }
            if (stream) { stream.close(); }
        }
        return Promise.resolve().then(function () {
            display = new Windows.System.Display.DisplayRequest(); display.requestActive(); active = true;
            return local.getFileAsync("Imports\\WindWakerHD-Mod.zip");
        }).then(function (file) { return file.openReadAsync(); }).then(function (opened) {
            stream = opened; source = zip.readHandle(stream); return inspect(source);
        }).then(function (result) {
            info = result;
            return ["WWHD","ModManager","Mods"].reduce(function (chain, name) {
                return chain.then(function (dir) { return dir.createFolderAsync(name,collision.openIfExists); });
            },Promise.resolve(local));
        }).then(function (dir) {
            parent = dir; return dir.tryGetItemAsync(info.mod.id);
        }).then(function (present) {
            requireValue(!present, "Mod already installed: " + info.mod.id + ". Its files were kept.");
            var old = store.hasKey(stageKey) ? store.lookup(stageKey) : null;
            if (typeof old === "string" && /^\.portal-[0-9]+-[0-9]+$/.test(old)) {
                return Promise.resolve(parent.tryGetItemAsync(old)).then(function (item) { if (item) {return item.deleteAsync();} });
            }
        }).then(function () {
            marker = ".portal-" + Date.now() + "-" + Math.floor(Math.random()*1000000000);
            return parent.createFolderAsync(marker,collision.failIfExists);
        }).then(function (dir) {
            stage = dir; store.insert(stageKey,marker);
            var next = 0, last = 0;
            function copy() {
                if (next === info.entries.length) { return; }
                var entry = info.entries[next++];
                if (Date.now()-last > 250 || next===1 || next===info.entries.length) {
                    last = Date.now(); progress("Importing " + next + " / " + info.entries.length + " · " + entry.path);
                }
                return zip.writeTreeEntry(st,source,folder,entry,info.boundary).then(copy);
            }
            return copy();
        }).then(function () {
            return stage.renameAsync(info.mod.id,st.NameCollisionOption.failIfExists);
        }).then(function () {
            stage = null; store.remove(stageKey); release();
            return {id:info.mod.id,name:info.mod.name};
        },function (e) {
            function finish() { release(); throw e; }
            if (!stage || stage.name !== marker) { return finish(); }
            return Promise.resolve(stage.deleteAsync()).then(function () { store.remove(stageKey); return finish(); }, finish);
        });
    }
    var api = {run:run,inspect:inspect,validate:validate};
    if (typeof module !== "undefined" && module.exports) { module.exports=api; } else { root.ZeldaHdModImport=api; }
}(this));
