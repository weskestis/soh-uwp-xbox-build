/* Read the stored game package straight from the owner's four original backup parts. */
(function (root) {
    "use strict";
    var node=typeof module!=="undefined" && module.exports;
    var zip=node?require("./wwhd-import.js"):root.ZeldaWwhdImport;
    var prefix="Wind_Waker_HD_Series_X_0.2.2.0.";
    var parts=[
        {ext:"z01",size:445644800,sha:"7a68f55c72c95ab152e5ae8be0061f408e074abb01ec024f1a2ea3726c0063d5"},
        {ext:"z02",size:445644800,sha:"f26639f667e48a8480c5469fe0203d1b04638eeee3aeaa97773f987d503cd10a"},
        {ext:"z03",size:445644800,sha:"eed8614c8eda9abb0528ec81909322244c5de3f1a1d8b4a3e5622b07c7c3c0c9"},
        {ext:"zip",size:228856716,sha:"76d107174963bceb6dd4e06902428ee58b238a10c14dcd9bae166b55beb62bb0"}
    ];
    // Outer ZIP local record follows the four-byte split signature. The package member is stored.
    var memberStart=4+30+39+28, memberSize=1564892816;
    function need(ok,message) {if(!ok){throw Error(message);}}
    function segments(handles,start,size) {
        var positions=[0], closed=false;
        handles.forEach(function (fh) {positions.push(positions[positions.length-1]+fh.size);});
        need(start>=0 && start+size<=positions[handles.length],"The original game package is incomplete.");
        function read(at,n) {
            return Promise.resolve().then(function () {
                need(!closed && at===Math.floor(at) && n===Math.floor(n) && at>=0 && n>=0 && n<=32*1024*1024 && at+n<=size,
                    "The backup read is outside the game package.");
                if (!n) {return new Uint8Array(0);}
                var begin=start+at, end=begin+n, first=0;
                while (positions[first+1]<=begin) {first++;}
                // Most reads stay inside a single file and can return its buffer directly.
                if (end<=positions[first+1]) {
                    return Promise.resolve(handles[first].read(begin-positions[first],n)).then(function (data) {
                        need(data.length===n,"A backup part ended early.");return data;
                    });
                }
                var output=new Uint8Array(n);
                function copy(i,cursor) {
                    if (cursor===end) {return output;}
                    var count=Math.min(end,positions[i+1])-cursor;
                    return Promise.resolve(handles[i].read(cursor-positions[i],count)).then(function (data) {
                        need(data.length===count,"A backup part ended early.");output.set(data,cursor-begin);return copy(i+1,cursor+count);
                    });
                }
                return copy(first,begin);
            });
        }
        return {size:size,read:read,close:function () {
            if (!closed) {closed=true;handles.forEach(function (fh) {fh.close();});}
        }};
    }
    function checksum(stream,onPercent) {
        var crypt=Windows.Security.Cryptography, core=crypt.Core, reader=new Windows.Storage.Streams.DataReader(stream.getInputStreamAt(0));
        var hash=core.HashAlgorithmProvider.openAlgorithm(core.HashAlgorithmNames.sha256).createHash(), at=0, last=-1;
        function page() {
            if (at===stream.size) {return crypt.CryptographicBuffer.encodeToHexString(hash.getValueAndReset()).toLowerCase();}
            var count=Math.min(2*1024*1024,stream.size-at);
            return Promise.resolve(reader.loadAsync(count)).then(function (got) {
                need(got===count,"A backup part ended early.");hash.append(reader.readBuffer(got));at+=got;
                var percent=Math.floor(at*100/stream.size);
                if (percent!==last) {last=percent;onPercent(percent);}
                return page();
            });
        }
        return Promise.resolve().then(page).then(function (value) {reader.close();return value;},function (err) {reader.close();throw err;});
    }
    function openBackup(open,progress) {
        var handles=[];
        var opened=parts.reduce(function (chain,part) {
            var filename=prefix+part.ext;
            return chain.then(function () {return open(filename);}).then(function (fh) {
                need(fh,"Upload WindWakerHD.zip or all four original 0.2.2.0 parts to Imports. Missing "+filename+".");
                handles.push(fh);need(fh.size===part.size,filename+" has the wrong size. Upload the complete original part.");
            });
        },Promise.resolve());
        // Confirm the entire upload is present before reading any complete part.
        return parts.reduce(function (chain,part,index) {
            return chain.then(function () {
                function report(percent) {if (progress) {progress("Verifying backup part "+(index+1)+" / 4 · "+percent+"%");}}
                report(0);
                return Promise.resolve(handles[index].checksum(report)).then(function (sha) {
                    need(sha===part.sha,prefix+part.ext+" does not match the original 0.2.2.0 backup. Upload this part again.");
                });
            });
        },opened).then(function () {return segments(handles,memberStart,memberSize);}).then(null,function (err) {
            handles.forEach(function (fh) {fh.close();});throw err;
        });
    }
    function getSource(local,progress) {
        return Promise.resolve(local.getFolderAsync("Imports")).then(function (dir) {
            return openBackup(function (name) {
                return Promise.resolve(dir.tryGetItemAsync(name)).then(function (file) {
                    if (!file) {return null;}
                    need(typeof file.openReadAsync==="function",name+" must be a file.");
                    return Promise.resolve(file.openReadAsync()).then(function (stream) {
                        var input=zip.readHandle(stream);
                        return {size:input.size,read:input.read,close:function () {stream.close();},
                            checksum:function (report) {return checksum(stream,report);}};
                    });
                });
            },progress);
        });
    }
    if (node) {module.exports={getSource:getSource,segments:segments,openBackup:openBackup,checksum:checksum};}
    else {root.ZeldaHdSplit={getSource:getSource};}
}(this));
