// Archipelago client for a packaged UWP JavaScript application (EdgeHTML/Chakra).
// The game saves the session binding and next received-item index atomically
// with its inventory. Reading an item here never grants or marks it consumed.
(function (root, factory) {
    "use strict";
    var api = factory(root);
    if (typeof module === "object" && module.exports) { module.exports = api; }
    else { root.ZeldaAP = api; }
}(typeof window === "undefined" ? global : window, function (root) {
    "use strict";
    var prefix = "zelda-ap.v1.";
    function fail(message) { throw new Error(message); }
    function integer(value) {
        return typeof value === "number" && isFinite(value) &&
            Math.floor(value) === value && Math.abs(value) <= 9007199254740991;
    }
    function index(value) { return integer(value) && value >= 0; }
    function nonempty(value) { return typeof value === "string" && value.length > 0; }
    function checkIds(ids) {
        if (!Array.isArray(ids) || !ids.every(integer)) { fail("Invalid location list."); }
        return ids;
    }
    function normalizeItem(n) {
        if (!n || !integer(n.item) || !integer(n.location) || !index(n.player) || !index(n.flags)) {
            fail("Invalid Archipelago item.");
        }
        return {item: n.item, location: n.location, player: n.player, flags: n.flags};
    }
    function sameItem(a, b) {
        return a.item === b.item && a.location === b.location &&
            a.player === b.player && a.flags === b.flags;
    }
    function makeUuid() {
        var bytes = new Uint8Array(16), crypto = root.crypto || root.msCrypto;
        if (!crypto || !crypto.getRandomValues) { fail("The system UUID generator is unavailable."); }
        crypto.getRandomValues(bytes);
        bytes[6] = (bytes[6] & 15) | 64;
        bytes[8] = (bytes[8] & 63) | 128;
        var hex = Array.prototype.map.call(bytes, function (b) { return ("0" + b.toString(16)).slice(-2); }).join("");
        return [hex.slice(0, 8), hex.slice(8, 12), hex.slice(12, 16), hex.slice(16, 20), hex.slice(20)].join("-");
    }
    function create(options) {
        options = options || {};
        var store = options.storage || root.localStorage;
        var open = options.openSocket || function (url) { return new root.WebSocket(url); };
        var later = options.setTimeout || function (f, n) { return root.setTimeout(f, n); };
        var cancel = options.clearTimeout || function (t) { root.clearTimeout(t); };
        var socket = null, timer = null, watchdog = null, delay = 1000;
        var config = null, seed = "", route = "", pin = null, binding = null;
        var state = "disconnected", message = "Disconnected", ledger = null, slotData = null;
        var checked = Object.create(null), allowed = Object.create(null);
        var syncPending = false, historyReady = false, uuid;
        function snapshot() {
            return {state: state, message: message, seed: seed, team: ledger ? ledger.team : null,
                slot: ledger ? ledger.slot : null, game: config ? config.game : "", binding: binding,
                historyReady: historyReady, itemCount: ledger ? ledger.items.length : 0, pendingCount: ledger ? ledger.pending.length : 0};
        }
        function emit(s, m) {
            state = s; message = m;
            if (options.onStatus) { options.onStatus(snapshot()); }
        }
        function stopTransport() {
            var old = socket;
            socket = null;
            if (timer !== null) { cancel(timer); timer = null; }
            if (watchdog !== null) { cancel(watchdog); watchdog = null; }
            if (old) {
                old.onopen = old.onmessage = old.onerror = old.onclose = null;
                try { old.close(); } catch (ignored) { /* May already be closed. */ }
            }
        }
        function resetSession() {
            binding = null; ledger = null; slotData = null; historyReady = false;
            checked = Object.create(null); allowed = Object.create(null);
        }
        function stopError(m) {
            stopTransport(); resetSession(); config = null;
            emit("error", m);
        }
        function disconnect() {
            stopTransport(); resetSession(); config = null; seed = "";
            emit("disconnected", "Disconnected");
        }
        function read(key) {
            var raw = store.getItem(prefix + key);
            return raw === null || typeof raw === "undefined" ? null : JSON.parse(raw);
        }
        function write(key, value) { store.setItem(prefix + key, JSON.stringify(value)); }
        function send(commands) { socket.send(JSON.stringify(commands)); }
        function schedule() {
            stopTransport();
            if (!config) { return; }
            emit("reconnecting", "Connection lost. Retrying.");
            timer = later(startSocket, delay);
            delay = Math.min(30000, 2 * delay);
        }
        function guardPin(old) {
            if (!old || !nonempty(old.seed) || !index(old.team) || !index(old.slot)) {
                fail("The saved Archipelago slot identity is unreadable.");
            }
        }
        function connect(settings) {
            stopTransport(); resetSession(); config = null; seed = ""; pin = null;
            try {
                if (!settings || !nonempty(settings.url) || !/^wss?:\/\/[^\s#]+$/i.test(settings.url) ||
                    !nonempty(settings.game) || !nonempty(settings.name)) {
                    fail("Enter a ws:// or wss:// room address, game, and slot login.");
                }
                var handling = settings.itemsHandling === undefined ? 7 : settings.itemsHandling;
                if ([1, 3, 5, 7].indexOf(handling) < 0) { fail("Unsupported Archipelago item handling."); }
                config = {url: settings.url, game: settings.game, name: settings.name,
                    password: settings.password || "", expectedSeed: settings.expectedSeed || "", handling: handling};
                route = "slot." + JSON.stringify([config.url, config.game, config.name, handling]);
                pin = read(route);
                if (pin !== null) { guardPin(pin); }
                if (pin && config.expectedSeed && pin.seed !== config.expectedSeed) {
                    // An explicit, exact seed permits a deliberate move to a newly generated room.
                    pin = null;
                }
                uuid = read("uuid");
                if (uuid === null) {
                    uuid = (options.makeUuid || makeUuid)();
                    write("uuid", uuid);
                }
                if (!nonempty(uuid)) { fail("Saved Archipelago UUID is invalid."); }
                delay = 1000;
                startSocket();
            } catch (e) { stopError(e.message || "Could not initialize Archipelago."); }
        }
        function startSocket() {
            timer = null;
            if (!config) { return; }
            var ws;
            try { ws = open(config.url); }
            catch (e) { stopError(e.message || "Could not open WebSocket."); return; }
            socket = ws; syncPending = false;
            emit("connecting", "Waiting for room information");
            watchdog = later(function () { if (socket === ws) { schedule(); } }, 20000);
            ws.onerror = function () { if (socket === ws) { schedule(); } };
            ws.onclose = function () { if (socket === ws) { schedule(); } };
            ws.onmessage = function (e) {
                if (socket !== ws) { return; }
                try {
                    var packets = JSON.parse(e.data);
                    if (!Array.isArray(packets)) { fail("Invalid Archipelago message."); }
                    packets.forEach(function (p) { if (socket === ws) { packet(p); } });
                } catch (err) { stopError(err.message || "Archipelago message failed."); }
            };
        }
        function updatePending(ids) {
            checkIds(ids).forEach(function (id) { checked[id] = true; });
            var pending = ledger.pending.filter(function (id) { return !checked[id]; });
            if (pending.length !== ledger.pending.length) {
                save(ledger.items, pending);
            }
        }
        function save(items, pending) {
            var next = {team: ledger.team, slot: ledger.slot, items: items, pending: pending};
            write("data." + binding, next);
            ledger = next;
        }
        function flush(sync) {
            var actions = [];
            if (sync) { actions.push({cmd: "Sync"}); }
            if (sync || ledger.pending.length) { actions.push({cmd: "LocationChecks", locations: ledger.pending}); }
            if (actions.length) { send(actions); }
        }
        function accept(p) {
            if (!index(p.team) || !index(p.slot) || p.slot === 0) { fail("Invalid team or slot."); }
            if (pin && (pin.team !== p.team || pin.slot !== p.slot)) { fail("The saved team or slot differs from this room."); }
            var descriptor = p.slot_info && p.slot_info[String(p.slot)];
            if (descriptor && descriptor.game !== config.game) { fail("The room assigned another game."); }
            var missing = checkIds(p.missing_locations), done = checkIds(p.checked_locations);
            binding = JSON.stringify([config.url, seed, p.team, p.slot, config.game, config.name, config.handling]);
            var old = read("data." + binding);
            if (old !== null) {
                if (old.team !== p.team || old.slot !== p.slot || !Array.isArray(old.items)) {
                    fail("The saved item journal is unreadable.");
                }
                old.items = old.items.map(normalizeItem);
                checkIds(old.pending);
            }
            ledger = old || {team: p.team, slot: p.slot, items: [], pending: []};
            allowed = Object.create(null); checked = Object.create(null);
            missing.concat(done).forEach(function (id) { allowed[id] = true; });
            if (!ledger.pending.every(function (id) { return allowed[id]; })) {
                fail("The room does not recognize a pending location from this save.");
            }
            updatePending(done);
            pin = {seed: seed, team: p.team, slot: p.slot};
            write(route, pin);
            slotData = p.slot_data || {};
            cancel(watchdog); watchdog = null; delay = 1000;
            // Validate the journal against a full server snapshot before an old
            // save can consume cached items. An empty/rolled-back room may send
            // no ReceivedItems at all, so the gate stays closed in that case.
            historyReady = ledger.items.length === 0;
            syncPending = !historyReady;
            emit("connected", "Connected to " + config.name);
            flush(syncPending);
        }
        function receive(p) {
            if (!index(p.index) || !Array.isArray(p.items)) { fail("Invalid Archipelago item index."); }
            var incoming = p.items.map(normalizeItem);
            var current = ledger.items;
            if (p.index > current.length || (!historyReady && p.index !== 0)) {
                if (!syncPending) { syncPending = true; flush(true); }
                return;
            }
            var i, overlap = Math.min(incoming.length, current.length - p.index);
            for (i = 0; i < overlap; i++) {
                if (!sameItem(incoming[i], current[p.index + i])) {
                    fail("The room's item history differs from this save. Check the room and save.");
                }
            }
            if (p.index === 0) {
                if (incoming.length < current.length) { fail("The room's item history is older than this save."); }
                syncPending = false; historyReady = true;
            }
            if (incoming.length > overlap) {
                save(current.concat(incoming.slice(overlap)), ledger.pending);
                emit("connected", "Received " + ledger.items.length + " items in this slot");
            } else if (p.index === 0) { emit("connected", "Item history synchronized"); }
        }
        function packet(p) {
            if (!p || !nonempty(p.cmd)) { fail("Missing Archipelago command."); }
            if (p.cmd === "RoomInfo") {
                if (state !== "connecting" || !nonempty(p.seed_name)) { fail("Unexpected room information."); }
                seed = p.seed_name;
                if ((config.expectedSeed && seed !== config.expectedSeed) || (pin && seed !== pin.seed)) {
                    fail("This room has a different seed. Verify the room or enter its new seed explicitly.");
                }
                emit("authenticating", "Authenticating slot");
                send([{cmd: "Connect", game: config.game, name: config.name, password: config.password,
                    uuid: uuid, version: {major: 0, minor: 6, build: 0, "class": "Version"},
                    items_handling: config.handling, tags: ["AP"], slot_data: true}]);
            } else if (p.cmd === "ConnectionRefused") {
                fail("Connection refused" + (Array.isArray(p.errors) ? " (" + p.errors.join(", ") + ")" : ""));
            } else if (p.cmd === "Connected") {
                if (state !== "authenticating") { fail("Unexpected Archipelago authentication."); }
                accept(p);
            } else if (p.cmd === "InvalidPacket") {
                fail(p.text || "Archipelago rejected a packet.");
            } else if (p.cmd === "ReceivedItems" || p.cmd === "RoomUpdate") {
                if (state !== "connected") { fail("Archipelago sent game state before authentication."); }
                if (p.cmd === "ReceivedItems") { receive(p); }
                else {
                    if (p.seed_name && p.seed_name !== seed) { fail("Room seed changed during play."); }
                    if (p.checked_locations) { updatePending(p.checked_locations); emit(state, message); }
                }
            }
        }
        function requireBinding(token) {
            if (!ledger || !binding || token !== binding) { fail("Game save is not bound to this Archipelago slot."); }
        }
        function checkLocation(token, id) {
            requireBinding(token);
            if (!integer(id) || !allowed[id]) { fail("Location does not belong to this slot."); }
            if (checked[id] || ledger.pending.indexOf(id) >= 0) { return; }
            save(ledger.items, ledger.pending.concat([id]));
            if (state === "connected") {
                try { send([{cmd: "LocationChecks", locations: [id]}]); }
                catch (error) { schedule(); }
            }
            emit(state, message);
        }
        function getItem(token, nextIndex) {
            requireBinding(token);
            if (!historyReady) { fail("Waiting for the room to confirm this save’s item history."); }
            if (!index(nextIndex) || nextIndex > ledger.items.length) { fail("Save cursor is outside the slot's item history."); }
            return nextIndex === ledger.items.length ? null : normalizeItem(ledger.items[nextIndex]);
        }
        function getSlotData(token) {
            requireBinding(token);
            return JSON.parse(JSON.stringify(slotData));
        }
        return {connect: connect, disconnect: disconnect, snapshot: snapshot,
            checkLocation: checkLocation, getItem: getItem, getSlotData: getSlotData};
    }
    return {create: create};
}));
