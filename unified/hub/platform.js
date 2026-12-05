(function (root) {
    "use strict";
    function platform(w, catalog) {
        var storage = w.Storage, pkg = w.ApplicationModel.Package.current;
        var local = storage.ApplicationData.current.localFolder;
        var collision = storage.CreationCollisionOption, cache = {};
        function folder(path) {
            if (!path) { return Promise.resolve(local); }
            if (!cache[path]) {
                var sep = path.lastIndexOf("/");
                cache[path] = folder(sep < 0 ? "" : path.slice(0,sep)).then(function (parent) {
                    return parent.createFolderAsync(path.slice(sep+1), collision.openIfExists);
                }).catch(function (e) { delete cache[path]; throw e; });
            }
            return cache[path];
        }
        function parentPath(path) { return path.slice(0, Math.max(0,path.lastIndexOf("/"))); }
        function readDisc(file, def) {
            return Promise.resolve(file.openSequentialReadAsync()).then(function (stream) {
                var r = new storage.Streams.DataReader(stream);
                return Promise.resolve(r.loadAsync(8)).then(function (n) {
                    if (n < 8) { return false; }
                    var id = "", i;
                    for (i = 0; i < 6; i++) { id += String.fromCharCode(r.readByte()); }
                    var disc = r.readByte(), version = r.readByte();
                    return id === def.disc && disc === 0 && (def.disc !== "GZLE01" || version === 0);
                }).then(function (ok) { r.close(); return ok; }, function (e) { r.close(); throw e; });
            });
        }
        function inspect(def) {
            if (def.folder) {
                return folder(def.path).then(function (dir) { return dir.getItemsAsync(0,9); }).then(function (items) {
                    var names = [], n = typeof items.size === "number" ? items.size : items.length;
                    for (var i = 0; i < n && i < 8; i++) { names.push((items.getAt ? items.getAt(i) : items[i]).name); }
                    return {ok:n>0, detail: n ? names.join(", ") + (n > 8 ? " …" : "") : "Empty folder"};
                });
            }
            return folder(parentPath(def.path)).then(function (parent) {
                return parent.tryGetItemAsync(def.path.slice(def.path.lastIndexOf("/")+1));
            }).then(function (item) {
                if (!item) { return {ok:false,detail:"Upload needed"}; }
                if (!item.isOfType(storage.StorageItemTypes.file)) { return {ok:false,detail:"Expected a file"}; }
                return Promise.resolve(item.getBasicPropertiesAsync()).then(function (props) {
                    if (!props.size) { return {ok:false,detail:"Empty file"}; }
                    var desc = props.size >= 1048576 ? (props.size/1048576).toFixed(1) + " MiB" : props.size + " bytes";
                    if (!def.disc) { return {ok:true,detail:desc}; }
                    return readDisc(item,def).then(function (ok) {
                        return {ok:ok, detail:ok ? desc : "Incorrect or incomplete disc header"};
                    });
                });
            });
        }
        function scan(games) {
            cache = {};
            var byPath = {}, result = {};
            var imports = folder("Imports");
            games.forEach(function (g) { g.paths.forEach(function (p) { byPath[p.path] = p; }); });
            return Promise.all([imports].concat(Object.keys(byPath).map(function (p) {
                return inspect(byPath[p]).then(function (v) { result[p] = v; },function (e) {
                    result[p]={ok:false,detail:e.message || "Read failed"};
                });
            }))).then(function () { return result; });
        }
        function catalogFile() {
            return Promise.resolve(pkg.installedLocation.getFolderAsync("hub")).then(function (dir) {
                return dir.getFileAsync("engines.json");
            }).then(function (file) { return storage.FileIO.readTextAsync(file); }).then(function (data) {
                return catalog.installed(JSON.parse(data));
            });
        }
        function replaceText(dir, filename, value) {
            return Promise.resolve(dir.createFileAsync("zelda-hub.tmp",collision.generateUniqueName)).then(function (tmp) {
                return Promise.resolve(storage.FileIO.writeTextAsync(tmp,value)).then(function () {
                    return tmp.renameAsync(filename,storage.NameCollisionOption.replaceExisting);
                }).catch(function (e) { return Promise.resolve(tmp.deleteAsync()).then(function () { throw e; }); });
            });
        }
        function selection(value) {
            return folder("soh").then(function (dir) {
                var filename = "fusion-startup.txt";
                if (value !== null) { return replaceText(dir,filename,value); }
                return Promise.resolve(dir.tryGetItemAsync(filename)).then(function (item) {
                    if (!item) { return; }
                    if (!item.isOfType(storage.StorageItemTypes.file)) { throw Error("Startup selector is a directory."); }
                    return item.deleteAsync();
                });
            });
        }
        function nativeConfig(core, config) {
            if (core !== "oot" && core !== "mm") { return Promise.reject(Error("Unknown native game.")); }
            return folder("Archipelago").then(function (dir) {
                return replaceText(dir, core + ".json", JSON.stringify(config,null,2));
            });
        }
        function clearSolo(ids) {
            return folder("Archipelago").then(function (dir) {
                return Promise.all(ids.map(function (id) {
                    return Promise.resolve(dir.tryGetItemAsync(id+"-solo.json")).then(function (file) {
                        if (file) { return file.deleteAsync(); }
                    });
                }));
            });
        }
        function campaignEntry(choice) {
            var imported=/^[a-f0-9]{64}$/.test(choice);
            if (!imported && choice!=="pair" && choice!=="twilight") {
                return Promise.reject(Error("Choose an installed campaign."));
            }
            var directory=imported ? folder("Archipelago/solo/imported") :
                Promise.resolve(pkg.installedLocation.getFolderAsync("hub")).then(function (hub) {
                    return hub.getFolderAsync("campaigns");
                });
            return directory.then(function (dir) {
                var name=imported ? choice+".json" : choice==="twilight" ? "twilight.json" : "index.json";
                return Promise.resolve(dir.getFileAsync(name)).then(function (file) {
                    return storage.FileIO.readTextAsync(file);
                }).then(function (text) {
                    var index=JSON.parse(text), slots=index.players;
                    if (!/^[a-f0-9]{64}$/.test(index.id) || (imported && index.id!==choice) ||
                            typeof index.seed!=="string" || !index.seed || !slots ||
                            typeof slots.oot!=="string" || !slots.oot || typeof slots.mm!=="string" || !slots.mm ||
                            ("tp" in slots && (typeof slots.tp!=="string" || !slots.tp))) {
                        throw Error("The campaign index is incomplete. Import this seed again.");
                    }
                    return {index:index, source:imported ? null : dir};
                });
            });
        }
        function prepareSolo(game, choice) {
            return campaignEntry(choice).then(function (entry) {
                var campaign=entry.index;
                if (!campaign.players[game.id]) { throw Error("This campaign has no slot for this game."); }
                return folder("Archipelago/solo").then(function (dir) {
                    var filename=campaign.id+".json";
                    if (!entry.source) { return dir.getFileAsync(filename); }
                    return Promise.resolve(entry.source.getFileAsync(filename)).then(function (file) {
                        return file.copyAsync(dir,"room-import.tmp",storage.NameCollisionOption.generateUniqueName);
                    }).then(function (tmp) {
                        return Promise.resolve(tmp.renameAsync(filename,storage.NameCollisionOption.replaceExisting))
                            .catch(function (e) {return Promise.resolve(tmp.deleteAsync()).then(function () {throw e;});});
                    });
                }).then(function () {
                    return {enabled:true,url:"solo://"+campaign.id,name:campaign.players[game.id],expectedSeed:campaign.seed};
                });
            });
        }
        function activateSolo(game, config) {
            return folder("Archipelago").then(function (dir) {
                return replaceText(dir,game.id+"-solo.json",JSON.stringify(config));
            });
        }
        function launch(game, target, soloMode, onlineTp) {
            if (!target || target.id !== game.engine || target.scheme !== "wk-zelda-" + game.engine) {
                return Promise.reject(Error("Game engine missing from this package."));
            }
            var prepare = Promise.resolve();
            if (game.engine === "fusion") {
                if (soloMode && (!Array.isArray(target.solo) || ["oot","mm"].indexOf(game.id)<0 ||
                    target.solo.indexOf("oot")<0 || target.solo.indexOf("mm")<0)) {
                    return Promise.reject(Error("This package does not contain both local campaign adapters."));
                }
                prepare=(soloMode ? prepareSolo(game,soloMode) : prepare).then(function (config) {
                    return selection(game.selection).then(function () {
                        if (config) {return activateSolo(game,config);}
                        if (target.solo && target.solo.length) {
                            return clearSolo(game.id==="combo" ? ["oot","mm"] : [game.id==="mm" ? "mm" : "oot"]);
                        }
                    });
                });
            }
            else if (game.engine === "twilight") {
                if (soloMode && (!Array.isArray(target.solo) || target.solo.indexOf("tp")<0)) {
                    return Promise.reject(Error("This package does not contain the Twilight Princess local adapter."));
                }
                if (onlineTp && (!Array.isArray(target.archipelago) || target.archipelago.indexOf("tp")<0)) {
                    return Promise.reject(Error("This package does not contain the Twilight Princess online adapter."));
                }
                prepare=(soloMode ? prepareSolo(game,soloMode) : prepare).then(function (config) {
                    return root.ZeldaEnginePaths.prepareTwilight(local,!!(config || onlineTp)).then(function () {
                        if (config) {return activateSolo(game,config);}
                        if (target.solo && target.solo.length) {return clearSolo(["tp"]);}
                    });
                });
            }
            return prepare.then(function () {
                var opts = new w.System.LauncherOptions();
                opts.targetApplicationPackageFamilyName = pkg.id.familyName;
                var uri = target.scheme + ":play?launchOnExit=" + encodeURIComponent("wk-zelda-hub:home");
                return w.System.Launcher.launchUriAsync(new w.Foundation.Uri(uri), opts);
            }).then(function (success) { if (!success) { throw Error("Xbox could not activate the packaged engine."); } });
        }
        return {scan:scan, catalog:catalogFile, campaignIndex:function (choice) {
            return campaignEntry(choice).then(function (entry) {return entry.index;});
        }, launch:launch, nativeConfig:nativeConfig, local:local, family:pkg.id.familyName};
    }
    if (typeof module !== "undefined" && module.exports) { module.exports=platform; } else { root.ZeldaPlatform=platform; }
}(this));
