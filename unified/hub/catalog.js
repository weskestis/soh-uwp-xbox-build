(function (root) {
    "use strict";
    function file(path, label, disc) { return {path:path, label:label || "Game archive", disc:disc}; }
    function folder(path, label, required) { return {path:path, label:label, folder:true, optional:!required}; }
    var oot = file("soh/oot.o2r"), mq = file("soh/oot-mq.o2r"), mm = file("2ship/mm.o2r");
    var sohMods = folder("soh/mods", "Ocarina mods and texture archives (.otr / .o2r)");
    var mmMods = folder("2ship/mods", "Majora mods and texture archives (.otr / .o2r)");
    var games = [
        {id:"oot",engine:"fusion",title:"Ocarina of Time",edition:"Ship of Harkinian",description:"Start the original Hyrule adventure through the Fusion engine.", selection:"oot-mm oot",paths:[oot,sohMods]},
        {id:"mq",engine:"fusion",title:"Ocarina of Time · Master Quest",edition:"Ship of Harkinian",description:"Open the Master Quest archive. If both Ocarina archives are installed, choose Master Quest on the native file screen.", selection:"oot-mq-mm oot-mq",paths:[mq,sohMods]},
        {id:"mm",engine:"fusion",title:"Majora’s Mask",edition:"2 Ship 2 Harkinian",description:"Start in Termina through the Fusion engine.", selection:"oot-mm mm",paths:[mm,mmMods]},
        {id:"combo",engine:"fusion",title:"Ocarina + Majora Fusion",edition:"Fusion",description:"Open the native Fusion menu to choose a pairing and manage your shared-gear story.",selection:null,paths:[oot,mq,mm,sohMods,mmMods]},
        {id:"tp",engine:"twilight",title:"Twilight Princess",edition:"Dusklight · GameCube",description:"Launch Dusklight with the USA GameCube disc image and its randomizer.",paths:[
            file("Games/TwilightPrincess/GZ2E01.iso","USA GameCube disc image","GZ2E01"),
            folder("TwilitRealm/Dusklight/mods","Upload individual .dusk files or complete mod folders containing mod.json"),
            folder("TwilitRealm/Dusklight/texture_replacements","Dusklight texture pack ZIPs or loose replacements")]},
        {id:"ww",engine:"wwgc",title:"The Wind Waker",edition:"GameCube · Preview",description:"Launch the GameCube preview with the uncompressed USA revision 0 disc image.",paths:[file("Games/WindWaker/GZLE01.iso","USA revision 0 GameCube disc image","GZLE01"),
            folder("WindWaker/user/hd_textures","Dolphin-format DDS/PNG textures or converted index.bin + data bins. Enable HD textures in the game’s Graphics menu.")]},
        {id:"wwhd",engine:"wwhd",title:"The Wind Waker HD",edition:"Wii U",description:"Use the extracted USA version 0 game, or open the native menu to select a prepared game or your own WUD/WUX disc image.",paths:[
            file("WWHD/Games/code/cking.rpx","Game executable"),folder("WWHD/Games/content","Extracted content tree",true),file("WWHD/Games/meta/meta.xml","Extracted meta folder, including meta.xml"),folder("WWHD/ModManager/Mods","HD mod or graphics pack, one manifest.json package per subfolder")]}
    ];
    function ready(game, scans) {
        function present(p) { return !!(scans[p.path] && scans[p.path].ok); }
        if (game.id === "combo") { return present(mm) && (present(oot) || present(mq)); }
        return game.paths.every(function (p) { return p.optional || present(p); });
    }
    function installed(data) {
        if (!data || data.schema !== 1 || !Array.isArray(data.engines)) { throw Error("Unreadable engine catalog."); }
        var result = {};
        data.engines.forEach(function (e) {
            if (e && ["fusion","twilight","wwgc","wwhd"].indexOf(e.id) >= 0 && e.scheme === "wk-zelda-" + e.id) {
                result[e.id] = e;
            }
        });
        return result;
    }
    var api = {games:games, ready:ready, installed:installed};
    if (typeof module !== "undefined" && module.exports) { module.exports=api; } else { root.ZeldaCatalog=api; }
}(this));
