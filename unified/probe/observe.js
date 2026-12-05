(function () {
    "use strict";
    var errors=[], done=false, count=0, phase=0;
    var local=Windows.Storage.ApplicationData.current.localFolder;
    window.addEventListener("error", function (e) { errors.push(String(e.message || "script error")); });
    function id(s) { return document.getElementById(s); }
    function report(ok, detail) {
        if (done) return;
        done=true;
        var content={success:ok, detail:detail, errors:errors, userAgent:navigator.userAgent,
            state:id("game-state") && id("game-state").textContent,
            message:id("message") && id("message").textContent,
            games:[].map.call(document.querySelectorAll("#game-list button"),function(b){return b.textContent;})};
        local.createFileAsync("ui-evidence.json", Windows.Storage.CreationCollisionOption.replaceExisting)
          .then(function(f){return Windows.Storage.FileIO.writeTextAsync(f,JSON.stringify(content));});
    }
    setInterval(function(){
        if (done) return;
        try {
            if (++count>100) {report(false,"timed out before the hub finished its scan"); return;}
            if (!id("message") || !id("game-list") || !id("game-list").children.length) return;
            if (!phase && id("message").textContent==="File scan complete") {
                if (id("game-list").children.length<6) throw Error("missing game cards");
                id("imports-tab").click();
                if (id("imports").hidden || !id("paths").children.length) throw Error("missing upload paths");
                id("ap-tab").click();
                if (id("archipelago").hidden) throw Error("AP page did not open");
                id("games-tab").click(); id("rescan").click(); phase=1; return;
            }
            if (phase && id("message").textContent==="File scan complete" && !id("rescan").disabled)
                report(!errors.length,"render, upload paths, Archipelago tab and second scan complete");
        } catch(e) {report(false,String(e.message||e));}
    },200);
}());
