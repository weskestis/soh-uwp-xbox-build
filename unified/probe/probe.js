(function () {
    "use strict";
    var st = Windows.Storage, fol = st.ApplicationData.current.localFolder, choice;
    function log(name, text) {
        return fol.createFileAsync(name, st.CreationCollisionOption.replaceExisting).then(function (file) {
            return st.FileIO.writeTextAsync(file, text);
        });
    }
    fol.getFileAsync("request.txt").then(st.FileIO.readTextAsync.bind(st.FileIO)).then(function (text) {
        choice = text.trim();
        if (choice !== "1" && choice !== "2" && choice !== "3") throw Error("Unexpected choice");
        return log("hub-" + choice + ".txt", "JS hub activated for " + choice);
    }).then(function () {
        var options = new Windows.System.LauncherOptions();
        options.targetApplicationPackageFamilyName = Windows.ApplicationModel.Package.current.id.familyName;
        return Windows.System.Launcher.launchUriAsync(new Windows.Foundation.Uri("wk-native-probe-" + choice + ":test"), options);
    }).then(function (result) {
        return log("launch-" + choice + ".txt", String(result));
    }, function (error) { return log("error.txt", String(error.message || error)); });
}());
