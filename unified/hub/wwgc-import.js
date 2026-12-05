/* Import either native GameCube texture format into the game's stock texture directory. */
(function (root) {
    "use strict";
    var zip = typeof module !== "undefined" ? require("./wwhd-import.js") : root.ZeldaWwhdImport;
    function requireValue(ok,message) {if (!ok) {throw Error(message);}}
    function choose(entries) {
        var files=entries.filter(function (entry) {return entry.size > 0 && !/(^|\/)__MACOSX\//.test(entry.name);});
        var indexes=files.filter(function (entry) {return /(^|\/)index\.bin$/i.test(entry.name);});
        var seen=Object.create(null), selected;
        requireValue(indexes.length<=1,"Choose a ZIP with one converted pack or one Dolphin texture collection.");
        if (indexes.length) {
            var prefix=indexes[0].name.slice(0,-"index.bin".length);
            selected=files.filter(function (entry) {
                return entry.name.indexOf(prefix)===0 && /^(index\.bin|data[0-9]{2}\.bin)$/i.test(entry.name.slice(prefix.length));
            });
            selected.forEach(function (entry) {entry.path=entry.name.slice(prefix.length).toLowerCase();});
        } else {
            selected=files.filter(function (entry) {return /(^|\/)tex1_[^/]+\.(dds|png)$/i.test(entry.name);});
            requireValue(selected.some(function (entry) {return !/_mip\d+\.(dds|png)$/i.test(entry.name);}),
                "Include Dolphin tex1_ DDS or PNG textures, or a converted pack with index.bin and data00.bin.");
            selected.forEach(function (entry) {entry.path=entry.name;});
        }
        selected.forEach(function (entry) {
            var key=entry.path.toLowerCase();
            requireValue(!seen[key],"Duplicate texture path in ZIP.");
            seen[key]=true;
        });
        return selected;
    }
    function verifyIndex(source,info) {
        var index=info.entries.filter(function (entry) {return entry.path==="index.bin";})[0];
        if (!index) {return Promise.resolve();}
        requireValue(index.size>=40 && index.size<256*1024*1024,"Unsupported converted texture index.");
        var header=new Uint8Array(40), at=0;
        return zip.extract(source,index,info.boundary,function (bytes) {
            var count=Math.min(header.length-at,bytes.length);
            header.set(bytes.subarray(0,count),at); at+=count;
        }).then(function () {
            var fields=new DataView(header.buffer);
            var count=fields.getUint32(12,true), files=fields.getUint32(16,true), names=fields.getUint32(32,true);
            requireValue(String.fromCharCode.apply(null,header.subarray(0,8))==="COSHDIX1" && fields.getUint32(8,true)===1 &&
                count>0 && names>0 && 40+count*32+names<=index.size && files>0 && files<=64,
                "This ZIP has an incomplete or unrecognized GameCube texture index.");
            var paths=info.entries.map(function (entry) {return entry.path;});
            for (var n=0;n<files;n++) {
                requireValue(paths.indexOf("data"+("0"+n).slice(-2)+".bin")>=0,
                    "The converted GameCube texture pack is missing a data file.");
            }
            requireValue(paths.length===files+1,"The ZIP contains data files from a different converted pack.");
        });
    }
    function run(local,progress) {
        return zip.importTree(local,progress,{file:"WindWaker-Textures.zip",parents:["WindWaker","user"],
            target:"hd_textures",stageKey:"ZeldaGcTextureImportStage",select:choose,validate:verifyIndex});
    }
    var api={run:run,selectEntries:choose,verifyIndex:verifyIndex};
    if (typeof module!=="undefined" && module.exports) {module.exports=api;} else {root.ZeldaWwgcImport=api;}
}(this));
