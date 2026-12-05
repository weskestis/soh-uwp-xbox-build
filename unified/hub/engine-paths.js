// Dusklight reads a flat JSON preference file under SDL's WinRT preference path.
(function (root) {
    "use strict";

    var archipelagoEnabled="mod.com_noahsmaximum_dusklight__archipelago.enabled";
    function updateDiscPreference(text, path, isNewFile, enableArchipelago) {
        if (isNewFile && text.length === 0) {
            text = "{}";
        }
        var settings = JSON.parse(text.replace(/^\uFEFF/, ""));
        if (!settings || Array.isArray(settings) || typeof settings !== "object") {
            throw new Error("Dusklight config.json must contain a JSON object.");
        }
        if (settings["backend.isoPath"] === path && (!enableArchipelago || settings[archipelagoEnabled] === true)) {
            return null;
        }
        settings["backend.isoPath"] = path;
        if (enableArchipelago) { settings[archipelagoEnabled] = true; }
        return JSON.stringify(settings, null, 2) + "\n";
    }

    function setDiscPreference(file, discPath, isNewFile, enableArchipelago) {
        var streams = Windows.Storage.Streams;
        return file.openTransactedWriteAsync().then(function (transaction) {
            var stream = transaction.stream;
            var reader = new streams.DataReader(stream.getInputStreamAt(0));
            var writer = null;
            function close() {
                if (writer) { writer.close(); }
                if (reader) { reader.close(); }
                transaction.close();
            }
            return Promise.resolve().then(function () {
                return reader.loadAsync(stream.size);
            }).then(function (bytes) {
                if (bytes !== stream.size) {
                    throw new Error("Dusklight config.json could not be read completely.");
                }
                var updated = updateDiscPreference(reader.readString(bytes), discPath, isNewFile, enableArchipelago);
                reader.close();
                reader = null;
                if (updated === null) { return; }
                stream.size = 0;
                writer = new streams.DataWriter(stream.getOutputStreamAt(0));
                writer.writeString(updated);
                return writer.storeAsync().then(function () {
                    return writer.flushAsync();
                }).then(function () {
                    writer.close();
                    writer = null;
                    return transaction.commitAsync();
                });
            }).then(close, function (error) { close(); throw error; });
        });
    }

    function readPreferences(folder, discPath, enableArchipelago) {
        return folder.tryGetItemAsync("config.json").then(function (existing) {
            if (existing) {
                return folder.getFileAsync("config.json").then(function (file) {
                    return setDiscPreference(file, discPath, false, enableArchipelago);
                });
            }
            var storage = Windows.Storage;
            return folder.createFileAsync("zelda-hub-config.tmp", storage.CreationCollisionOption.generateUniqueName)
                .then(function (temporary) {
                    // Publish a completely written file. If the engine created its
                    // own preferences meanwhile, reopening it preserves its other keys.
                    return storage.FileIO.writeTextAsync(temporary, updateDiscPreference("", discPath, true, enableArchipelago))
                        .then(function () {
                            return temporary.renameAsync("config.json", storage.NameCollisionOption.failIfExists);
                        }).then(null, function (error) {
                            return temporary.deleteAsync(storage.StorageDeleteOption.permanentDelete)
                                .then(function () {
                                    return folder.tryGetItemAsync("config.json");
                                }).then(function (winner) {
                                    if (!winner) { throw error; }
                                    return folder.getFileAsync("config.json").then(function (file) {
                                        return setDiscPreference(file, discPath, false, enableArchipelago);
                                    });
                                });
                        });
                });
        });
    }

    function findPreferences(standard) {
        var storage = Windows.Storage;
        return standard.tryGetItemAsync("data_location.json").then(function (descriptor) {
            if (!descriptor) { return standard; }
            return storage.FileIO.readTextAsync(descriptor).then(function (text) {
                var location = JSON.parse(text.replace(/^\uFEFF/, ""));
                if (location.mode === "portable") {
                    throw new Error("Choose a writable data folder in Dusklight before linking this disc.");
                }
                if (location.mode !== "custom" || !location.customPath) { return standard; }
                return storage.StorageFolder.getFolderFromPathAsync(location.customPath);
            });
        });
    }

    function prepareTwilight(local, enableArchipelago) {
        var collision = Windows.Storage.CreationCollisionOption.openIfExists;
        // Resolve the real Xbox absolute path each time, including after a move.
        return local.getFileAsync("Games\\TwilightPrincess\\GZ2E01.iso").then(function (disc) {
            return local.createFolderAsync("TwilitRealm", collision).then(function (org) {
                return org.createFolderAsync("Dusklight", collision);
            }).then(function (standard) {
                return findPreferences(standard);
            }).then(function (folder) {
                return readPreferences(folder, disc.path, enableArchipelago);
            });
        });
    }

    var api = { prepareTwilight: prepareTwilight, updateDiscPreference: updateDiscPreference };
    root.ZeldaEnginePaths = api;
    if (typeof module !== "undefined" && module.exports) { module.exports = api; }
}(typeof window !== "undefined" ? window : {}));
