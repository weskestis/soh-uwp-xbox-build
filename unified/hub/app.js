(function () {
    "use strict";
    var cat = window.ZeldaCatalog, games = [], targets = {}, files = {}, platform;
    var current = null, page = "games", pending = false, busy = false, importing = false, ap, profile = null;
    var pages = {games:"games-tab",imports:"imports-tab",archipelago:"ap-tab"};
    function el(id) { return document.getElementById(id); }
    function msg(m) { el("message").textContent = m; }
    function empty(n) { while (n.firstChild) { n.removeChild(n.firstChild); } }
    function node(tag, text, cls) { var n=document.createElement(tag); n.textContent=text || ""; if (cls) { n.className=cls; } return n; }
    function show(p) {
        page = p;
        Object.keys(pages).forEach(function (id) {
            el(id).hidden = p !== id;
            if (p === id) { el(pages[id]).setAttribute("aria-current","page"); }
            else { el(pages[id]).removeAttribute("aria-current"); }
        });
        if (p === "imports") { render(); }
        el(pages[p]).focus();
    }
    function drawChoices(id) {
        var list = el(id);
        empty(list);
        games.forEach(function (game) {
            var b=node("button",game.title);
            b.setAttribute("data-game",game.id);
            b.addEventListener("click",function () { current=game; render(); });
            list.appendChild(b);
        });
    }
    function render() {
        var solo=targets.fusion && targets.fusion.solo;
        var soloReady=Array.isArray(solo) && solo.indexOf("oot")>=0 && solo.indexOf("mm")>=0;
        el("solo-campaign").hidden=!soloReady;
        if (soloReady) {
            ["oot","mm"].forEach(function (id) {
                var game=games.filter(function (g) {return g.id===id;})[0];
                el("solo-"+id).disabled=!game || pending || busy || importing || !cat.ready(game,files);
            });
            el("solo-note").textContent=(files["soh/oot.o2r"] && files["soh/oot.o2r"].ok &&
                files["2ship/mm.o2r"] && files["2ship/mm.o2r"].ok) ?
                "Both game archives are available." : "Upload soh/oot.o2r and 2ship/mm.o2r for both worlds.";
        }
        nativeControls();
        if (!current) { el("play").disabled=true; return; }
        var target=targets[current.engine], ready=cat.ready(current,files);
        el("wwhd-zip").hidden=current.id!=="wwhd";
        el("extract-wwhd").disabled=busy || importing || !window.ZeldaWwhdImport;
        el("extract-wwhd-mod").disabled=busy || importing || !window.ZeldaHdModImport;
        var buttons=document.querySelectorAll("[data-game]");
        Array.prototype.forEach.call(buttons,function (b) { b.setAttribute("aria-pressed", b.getAttribute("data-game")===current.id ? "true" : "false"); });
        el("edition").textContent=current.edition+" · "+target.version;
        el("game-title").textContent=el("import-title").textContent=current.title;
        el("description").textContent=current.description;
        el("game-state").textContent=pending ? "Scanning game files…" : ready ? "Required game files found" :
            current.id==="combo" ? "Upload Majora’s Mask and either Ocarina archive." : "Upload the required game files to play.";
        el("play").disabled=pending || busy || importing || !ready;
        el("native-menu").hidden=current.id!=="wwhd" || ready;
        el("native-menu").disabled=busy || importing;
        el("play").textContent=current.id==="combo" ? "Open Fusion menu" : "Play game";
        var paths=el("paths"); empty(paths);
        current.paths.forEach(function (p) {
            var b=node("div"), info=files[p.path];
            var label=p.label;
            if (current.id==="tp" && target.version==="1.4.1.755" && /texture_replacements$/.test(p.path)) {
                label="Upload a texture pack ZIP or loose replacements. Enable Texture Replacements in Dusklight.";
            }
            b.appendChild(node("div",label,"path-caption"));
            b.appendChild(node("code",p.path+(p.folder ? "/" : "")));
            b.appendChild(node("div",info ? info.detail : "Scanning…","path-files")); paths.appendChild(b);
        });
    }
    function scan() {
        if (!platform || pending || !games.length) { return Promise.resolve(); }
        pending=true; el("rescan").disabled=true; render();
        return platform.scan(games).then(function (r) { files=r; msg("File scan complete"); }, function (e) { msg(e.message); })
            .then(function () { pending=false; el("rescan").disabled=false; render(); });
    }
    function launch(nativeMenu,soloId) {
        var chosen=soloId ? games.filter(function (g) {return g.id===soloId;})[0] : current;
        var browse = nativeMenu===true && chosen && chosen.id==="wwhd";
        if (!chosen || busy || pending || importing || (!browse && !cat.ready(chosen,files))) { return; }
        busy=true; render();
        // Recheck the selected game's inputs in case Device Portal changed them.
        platform.scan([chosen]).then(function (fresh) {
            Object.keys(fresh).forEach(function (p) { files[p]=fresh[p]; });
            if (!browse && !cat.ready(chosen,files)) { throw Error("Game data changed. Check the upload paths."); }
            return platform.launch(chosen,targets[chosen.engine],!!soloId);
        }).then(function () { msg("Opened " + chosen.title); },function (e) { msg(e.message || "Launch failed"); })
            .then(function () { busy=false; render(); });
    }
    function coreForGame(name) {
        var id=name==="Ship of Harkinian" ? "oot" : name==="Majora's Mask Recompiled" ? "mm" : "";
        var enabled=targets.fusion && targets.fusion.archipelago;
        return id && Array.isArray(enabled) && enabled.indexOf(id)>=0 ? id : "";
    }
    function nativeControls() {
        var name=el("world").value.trim(), core=coreForGame(name);
        var twilight=targets.twilight && targets.twilight.archipelago;
        var isTwilight=Array.isArray(twilight) && twilight.indexOf("tp")>=0 && name==="Twilight Princess (Dusklight)";
        el("twilight-ap").hidden=!isTwilight;
        if (isTwilight) {
            var tp=games.filter(function (g) { return g.id==="tp"; })[0];
            el("open-twilight-ap").disabled=!tp || busy || pending || !cat.ready(tp,files);
        }
        var status=ap && ap.snapshot(), ready=status && status.state==="connected" && profile && coreForGame(profile.game)===core;
        el("native-ap").hidden=!core;
        el("native-title").textContent=core==="oot" ? "Native Ocarina of Time connection" : "Native Majora’s Mask connection";
        el("save-native").disabled=!ready;
    }
    function apStatus(s) {
        el("room-status").textContent=s.message;
        el("disconnect").disabled=s.state==="disconnected" || s.state==="error";
        var details=el("room-details"); empty(details);
        if (s.state==="disconnected" || s.state==="error") { profile=null; }
        nativeControls();
        if (s.slot===null) { return; }
        [["Seed",s.seed],["Team / slot",s.team+" / "+s.slot],["Received items",s.historyReady ? String(s.itemCount) : "Waiting for server inventory"],["Checks awaiting confirmation",String(s.pendingCount)]].forEach(function (r) {
            details.appendChild(node("dt",r[0])); details.appendChild(node("dd",r[1]));
        });
    }
    function move(key) {
        var active=document.activeElement, rect=active.getBoundingClientRect(), horizontal=key===37 || key===39;
        var sign=key===37 || key===38 ? -1 : 1;
        var x=(rect.left+rect.right)/2, y=(rect.top+rect.bottom)/2, best=null, bestScore=Infinity;
        Array.prototype.forEach.call(document.querySelectorAll("button:not(:disabled),input:not(:disabled)"),function (n) {
            if (n===active || !n.getClientRects().length) { return; }
            var r=n.getBoundingClientRect(), dx=(r.left+r.right)/2-x,dy=(r.top+r.bottom)/2-y;
            var forward=sign*(horizontal ? dx : dy), lateral=Math.abs(horizontal ? dy : dx);
            if (forward <= 2) { return; }
            var score=forward + lateral*3;
            if (score<bestScore) { best=n; bestScore=score; }
        });
        if (best) { best.focus(); }
    }
    function back() {
        if (page!=="games") { show("games"); return true; }
        if (document.activeElement!==el("games-tab")) { el("games-tab").focus(); return true; }
        return false;
    }
    document.addEventListener("keydown",function (e) {
        var k=e.keyCode;
        if (k===27 || k===166 || k===196) { if (back()) { e.preventDefault(); } return; }
        if (k===195 && document.activeElement.tagName==="BUTTON") { e.preventDefault(); document.activeElement.click(); return; }
        var d={203:38,204:40,205:37,206:39,211:38,212:40,213:39,214:37};
        k=d[k] || k;
        if (k>=37 && k<=40 && !(e.target.tagName==="INPUT" && (k===37 || k===39))) { e.preventDefault(); move(k); }
    });
    Object.keys(pages).forEach(function (p) { el(pages[p]).onclick=function () { show(p); }; });
    el("show-paths").onclick=function () { show("imports"); };
    el("rescan").onclick=scan; el("play").onclick=function () { launch(false); };
    el("native-menu").onclick=function () { launch(true); };
    try {
        if ("gamepadInputEmulation" in navigator) { navigator.gamepadInputEmulation="keyboard"; }
        var nav=Windows.UI.Core.SystemNavigationManager.getForCurrentView();
        nav.addEventListener("backrequested",function (e) { if (back()) { e.handled=true; } });
    } catch (ignored) { /* Keyboard and normal DOM input remain available. */ }
    try { ap=window.ZeldaAP.create({onStatus:apStatus}); }
    catch (e) { el("connect").disabled=true; el("room-status").textContent=e.message; }
    el("room-form").onsubmit=function (e) {
        e.preventDefault(); if (!ap) { return; }
        profile={url:el("server").value.trim(),game:el("world").value.trim(),
            name:el("slot").value.trim(),password:el("password").value,expectedSeed:el("seed").value.trim()};
        ap.connect(profile);
        el("password").value="";
    };
    el("disconnect").onclick=function () { ap.disconnect(); };
    el("world").addEventListener("input", nativeControls);
    el("open-twilight-ap").onclick=function () {
        var game=games.filter(function (g) { return g.id==="tp"; })[0];
        if (!game) { return; }
        current=game; render(); launch(false);
    };
    el("save-native").onclick=function () {
        var s=ap && ap.snapshot(), core=profile && coreForGame(profile.game);
        if (!s || s.state!=="connected" || !core) { return; }
        if (profile.password && !el("save-secret").checked) {
            el("native-status").textContent="This room requires its password on the console for native gameplay."; return;
        }
        var cfg={enabled:true,url:profile.url,name:profile.name,expectedSeed:s.seed};
        if (profile.password && el("save-secret").checked) { cfg.password=profile.password; }
        platform.nativeConfig(core,cfg).then(function () { el("native-status").textContent="Connection saved. Open the matching game and seed."; },
            function (e) { el("native-status").textContent=e.message; });
    };
    el("disable-native").onclick=function () {
        var core=coreForGame(el("world").value.trim()); if (!core) { return; }
        platform.nativeConfig(core,{enabled:false}).then(function () { el("native-status").textContent="Saved gameplay connection disabled."; },
            function (e) { el("native-status").textContent=e.message; });
    };
    el("solo-help").onclick=function () {
        var help=el("solo-help-text"); help.hidden=!help.hidden;
        el("solo-help").setAttribute("aria-expanded", help.hidden ? "false" : "true");
    };
    el("solo-oot").onclick=function () {launch(false,"oot");};
    el("solo-mm").onclick=function () {launch(false,"mm");};
    function importZip(tool, statusId, filename) {
        if (busy || importing || !platform || !tool) { return; }
        importing=true; render();
        function progress(message) { el(statusId).textContent=message; }
        progress("Opening Imports/"+filename+"…");
        Promise.resolve().then(function () { return tool.run(platform.local,progress); })
            .then(function (r) {
                var name=r && (r.name || r.id);
                progress((name ? "Imported "+name+"." : "Import complete.")+" You can remove the uploaded ZIP through Device Portal.");
            },function (e) { progress(e.message || "Import failed"); })
            .then(function () { importing=false; render(); return scan(); });
    }
    el("extract-wwhd").onclick=function () { importZip(window.ZeldaWwhdImport,"zip-status","WindWakerHD.zip"); };
    el("extract-wwhd-mod").onclick=function () { importZip(window.ZeldaHdModImport,"wwhd-mod-status","WindWakerHD-Mod.zip"); };
    show("games");
    try {
        Windows.UI.WebUI.WebUIApplication.addEventListener("activated",function (event) {
            if (event.kind === Windows.ApplicationModel.Activation.ActivationKind.protocol &&
                event.uri && event.uri.schemeName === "wk-zelda-hub") {
                show("games"); scan();
            }
        });
    } catch (ignored) { /* A fresh launch already opens Games. */ }
    try {
        platform=window.ZeldaPlatform(Windows,cat); el("family").textContent=platform.family;
        platform.catalog().then(function (data) {
            targets=data; games=cat.games.filter(function (g) { return !!targets[g.engine]; });
            current=games[0] || null;
            if (!current) { throw Error("The installed package has no game engines."); }
            drawChoices("game-list"); drawChoices("import-list"); return scan();
        }).catch(function (e) { el("game-state").textContent=e.message; });
    } catch (e) { el("game-state").textContent="Xbox Dev Mode storage is unavailable."; msg(e.message); }
}());
