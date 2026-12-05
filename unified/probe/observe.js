(function () {
    "use strict";
    var errors=[], done=false, count=0, phase=0, activity="";
    var local=Windows.Storage.ApplicationData.current.localFolder;
    var loadedRequest=false, importedRequest=null;
    local.tryGetItemAsync("imported-request.json").then(function(file){
        return file ? Windows.Storage.FileIO.readTextAsync(file) : "";
    }).then(function(raw){if(raw) importedRequest=JSON.parse(raw);loadedRequest=true;},function(error){report(false,String(error));});
    window.addEventListener("error", function (e) { errors.push(String(e.message || "script error")); });
    function id(s) { return document.getElementById(s); }
    function report(ok, detail) {
        if (done) return;
        done=true;
        var content={success:ok, detail:detail, errors:errors, activity:activity, userAgent:navigator.userAgent,
            state:id("game-state") && id("game-state").textContent,
            message:id("message") && id("message").textContent,
            games:[].map.call(document.querySelectorAll("#game-list button"),function(b){return b.textContent;})};
        local.createFileAsync("ui-evidence.json", Windows.Storage.CreationCollisionOption.replaceExisting)
          .then(function(f){return Windows.Storage.FileIO.writeTextAsync(f,JSON.stringify(content));});
    }
    setInterval(function(){
        if (done) return;
        try {
            if (++count>300) {report(false,"timed out before the hub finished its scan"); return;}
            if (!id("message") || !id("game-list") || !id("game-list").children.length) return;
            if (!loadedRequest) return;
            if (importedRequest) {
                if (id("message").textContent!=="File scan complete") return;
                var choice=document.querySelector("#solo-imported [data-campaign='"+importedRequest.id+"']");
                if (!choice) return;
                id("ap-tab").click();
                choice.click();
                var enter=id("solo-"+importedRequest.game);
                if (!enter || enter.disabled) return;
                done=true;
                enter.click();
                return;
            }
            if (!phase && id("message").textContent==="File scan complete") {
                if (id("game-list").children.length<6) throw Error("missing game cards");
                id("imports-tab").click();
                if (id("imports").hidden || !id("paths").children.length) throw Error("missing upload paths");
                id("ap-tab").click();
                if (id("archipelago").hidden) throw Error("AP page did not open");
                id("games-tab").click(); id("rescan").click(); phase=1; return;
            }
            if (phase===1 && id("message").textContent==="File scan complete" && !id("rescan").disabled) {
                phase=2;
                var progress=function(message){activity=String(message);};
                activity="starting native storage game import";
                window.ZeldaWwhdImport.run(local,progress).then(function(){
                    activity="starting native storage mod import";
                    return window.ZeldaHdModImport.run(local,progress);
                }).then(function(){
                    activity="importing the server generation output";
                    return window.ZeldaSoloImport.run(local,progress);
                }).then(function(entry){
                    if (entry.id!=="5588e1a18f565b16fba4e27ff0ae2399772a2252c01fc97199a53e982d87689c" ||
                        entry.players.oot!=="Ocarina" || entry.players.mm!=="Mask")
                        throw Error("The imported seed or slot mapping differs: "+JSON.stringify(entry));
                    return window.ZeldaSoloImport.list(local).then(function(saved){
                        if (!saved.some(function(s){return s.id===entry.id;})) throw Error("Imported room was not listed");
                        activity=JSON.stringify(entry);
                        report(!errors.length,"UI, scans and verified game/mod/Archipelago ZIP imports complete");
                    });
                }).catch(function(error){report(false,"ZIP import: "+String(error.message||error));});
            }
        } catch(e) {report(false,String(e.message||e));}
    },200);
}());
