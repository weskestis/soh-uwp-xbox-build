$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$source=$PSScriptRoot
$work=Join-Path $env:RUNNER_TEMP 'activation-probe'
$layout=Join-Path $work 'image'
New-Item -ItemType Directory -Force "$layout/probe",$work | Out-Null
Copy-Item "$source/index.html","$source/probe.js" "$layout/probe"
Copy-Item -Recurse "$source/../hub" "$layout/hub"
Copy-Item "$source/observe.js" "$layout/hub"
$ui=Get-Content -Raw -Encoding UTF8 "$layout/hub/index.html"
$ui=$ui.Replace('<head>','<head><script src="observe.js"></script>')
if($ui -notlike '*src="solo-import.js"*'){
    $ui=$ui.Replace('</head>','<script defer src="solo-import.js"></script></head>')
}
[IO.File]::WriteAllText("$layout/hub/index.html",$ui,(New-Object Text.UTF8Encoding($false)))
$engines=@('fusion','twilight','wwhd','wwgc')|ForEach-Object{
    $entry=@{id=$_;scheme="wk-zelda-$_";version='1.0.0.0'}
    if($_ -eq 'fusion'){$entry['archipelago']=@('oot','mm');$entry['solo']=@('oot','mm')}
    $entry
}
$catalog=@{schema=1;engines=$engines}
[IO.File]::WriteAllText("$layout/hub/engines.json",($catalog|ConvertTo-Json -Depth 4))
Copy-Item "$source/../tiles/*.png" "$layout"
python "$source/manifest.py" "$layout/AppxManifest.xml"
if($LASTEXITCODE){throw 'manifest failed'}
$sdk=Join-Path $env:WindowsSdkDir "bin/$($env:WindowsSDKVersion.TrimEnd('\'))/x64"
$store=Join-Path $env:VCToolsInstallDir 'lib/x64/store'
$inc=Join-Path $env:WindowsSdkDir "Include/$($env:WindowsSDKVersion.TrimEnd('\'))/cppwinrt"
Set-Location $work
function Run([string]$command,[string[]]$arguments) { & $command @arguments; if($LASTEXITCODE){throw "$command exited $LASTEXITCODE"} }
$ap=Join-Path $source '../archipelago/native'
$vendor="$work/headers/nlohmann"
New-Item -ItemType Directory -Force $vendor | Out-Null
Invoke-WebRequest -UseBasicParsing -Uri 'https://raw.githubusercontent.com/nlohmann/json/v3.10.5/single_include/nlohmann/json.hpp' -OutFile "$vendor/json.hpp"
if((Get-FileHash "$vendor/json.hpp").Hash.ToLower() -ne 'e832d339d9e0c042e7dff807754769d778cf5d6ae9730ce21eed56de99cb5e86'){throw 'JSON header digest mismatch'}
$compile=@('/nologo','/EHsc','/std:c++20','/MD','/O1','/DUNICODE','/D_UNICODE','/DWINAPI_FAMILY=WINAPI_FAMILY_APP','/DNOMINMAX',"/I$inc","/I$ap","/I$source/../archipelago/tp","/I$work/headers")
Run 'cl' ($compile + @('/c',"$source/room.cpp","$ap/Session.cpp"))
foreach ($id in 1,2,3){
  $folder="$layout/Native/probe$id"
  New-Item -ItemType Directory -Force $folder | Out-Null
  Run 'cl' @('/nologo','/GS-','/O1','/LD',"/DPROBE_ID=$id","$source/dll.cpp",'/link','/noentry','/nodefaultlib','/machine:x64','/appcontainer',"/out:$folder/slotprobe.dll","/implib:$work/probe$id.lib")
  Run 'cl' ($compile + @("/DPROBE_ID=$id","$source/probe.cpp","$work/room.obj","$work/Session.obj",'/link',"/libpath:$store","$work/probe$id.lib",'windowsapp.lib','/nodefaultlib:kernel32.lib','/subsystem:windows','/machine:x64','/appcontainer',"/out:$folder/probe$id.exe"))
}
Run "$sdk/makeappx.exe" @('pack','/o','/d',$layout,'/p',"$work/probe.msix")
$sign=New-SelfSignedCertificate -Type Custom -Subject 'CN=Zelda Activation Probe' -KeyUsage DigitalSignature -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3','2.5.29.19={text}') -CertStoreLocation Cert:\CurrentUser\My
Export-Certificate -Cert $sign -FilePath "$work/test.cer" | Out-Null
Import-Certificate -FilePath "$work/test.cer" -CertStoreLocation Cert:\LocalMachine\TrustedPeople | Out-Null
Run "$sdk/signtool.exe" @('sign','/fd','SHA256','/sha1',$sign.Thumbprint,"$work/probe.msix")
Write-Host "Windows build $([Environment]::OSVersion.Version), session $((Get-Process -Id $PID).SessionId), user $([Security.Principal.WindowsIdentity]::GetCurrent().Name)"
if(-not (Get-AppxPackage Microsoft.VCLibs.140.00 | Where-Object Architecture -eq X64)){
  $vc=Get-ChildItem 'C:\Program Files (x86)\Microsoft SDKs\Windows Kits\10\ExtensionSDKs\Microsoft.VCLibs' -Recurse -Filter 'Microsoft.VCLibs.x64.14.00.appx' | Where-Object FullName -like '*Retail*' | Select-Object -First 1
  if(-not $vc){throw 'x64 Store VC runtime unavailable'}
  Add-AppxPackage -Path $vc.FullName
}
$vclibDeps=@(Get-ChildItem 'C:\Program Files (x86)\Microsoft SDKs\Windows Kits\10\ExtensionSDKs\Microsoft.VCLibs' -Recurse -Filter 'Microsoft.VCLibs.x64.14.00.appx' | Where-Object FullName -like '*Retail*')
foreach($appx in $vclibDeps){
    $digest=(Get-FileHash $appx.FullName).Hash.ToLower()
    Write-Host "Installed SDK VCLibs framework: $digest $($appx.FullName)"
    if($digest -eq '9c17b521f9d690a1f504da5108ed6eec5669eb3a8fd1331eef43e40d84e74283'){
        if(-not (Get-AppxPackage Microsoft.VCLibs.140.00 | Where-Object { $_.Architecture -eq 'X64' -and [version]$_.Version -ge [version]'14.0.33519.0'})){
            Add-AppxPackage $appx.FullName
        }
    }
}
Get-AppxPackage Microsoft.VCLibs.140.00 | Where-Object Architecture -eq X64 | ForEach-Object {
    $version=(Get-Item "$($_.InstallLocation)/msvcp140_app.dll").VersionInfo.FileVersion
    Write-Host "Probe framework $($_.PackageFullName), MSVCP140_APP $version"
}
Add-AppxPackage -Path "$work/probe.msix"
$registered=Get-AppxPackage -Name WesKestis.MultiworldActivationProbe
if(-not $registered){throw 'Registered package missing'}
Write-Host "Package registered: $($registered.PackageFullName)"
Add-Type -Path "$source/activate.cs"
$local=Join-Path $env:LOCALAPPDATA "Packages/$($registered.PackageFamilyName)/LocalState"
New-Item -ItemType Directory -Force $local | Out-Null
Run python @("$source/room-fixture.py","$source/../hub/campaigns",$local)
$step=0
foreach($id in 1,2,3,1,2,3){
  $step++
  [IO.File]::WriteAllText("$local/step.txt","$step")
  if(Test-Path "$local/$id.txt"){Remove-Item "$local/$id.txt"}
  [IO.File]::WriteAllText("$local/request.txt","$id")
  $hubPid=[StartProbe]::Run("$($registered.PackageFamilyName)!Hub")
  Write-Host "Hub PID $hubPid, request $id"
  $deadline=[datetime]::UtcNow.AddSeconds(40)
  while(-not (Test-Path "$local/$id.txt") -and [datetime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 500}
  Get-ChildItem $local -Filter '*.txt' | ForEach-Object { Write-Host "$($_.Name) => $(Get-Content -Raw $_.FullName)" }
  if(-not (Test-Path "$local/$id.txt")){throw "No native marker for $id"}
  if(Test-Path "$local/room-failure.txt"){throw (Get-Content -Raw "$local/room-failure.txt")}
  if(-not (Test-Path "$local/room-step-$step.json")){throw "Missing native room evidence for step $step"}
  Write-Host "Native room step: $(Get-Content -Raw "$local/room-step-$step.json")"
  $lines=[IO.File]::ReadAllLines("$local/$id.txt")
  if($lines.Count -ne 3 -or $lines[0] -ne "$id" -or $lines[1] -notlike "*\Native\probe$id\slotprobe.dll" -or $lines[2] -ne "wk-native-probe-${id}:test"){throw "Wrong native marker or DLL path for $id"}
  $hub=Get-Process -Id $hubPid -ErrorAction SilentlyContinue
  if($hub -and $hub.ProcessName -eq 'WWAHost'){Stop-Process -Id $hubPid -Force; $hub.WaitForExit()}
}
$journal=Get-ChildItem "$local/Archipelago/solo/*.team0.progress.json"
if(@($journal).Count -ne 1){throw 'Missing or ambiguous native journal'}
$saved=Get-Content -Raw $journal.FullName | ConvertFrom-Json
if($saved.checks.Count -ne 3){throw 'Native room recorded duplicate or missing checks'}
Write-Host 'PASS: three-game native solo delivery and duplicate suppression across six independent process launches.'
Write-Host 'PASS: all hidden native targets produced distinct markers and reported the expected DLL path.'

Run python @("$source/fixtures.py",$local)
$serverSource=Join-Path $env:GITHUB_WORKSPACE 'official-ap'
Run python @("$source/generate-room.py",$serverSource,(Join-Path $env:GITHUB_WORKSPACE 'soh-ap'),$work)
Copy-Item (Get-Content -Raw "$work/online-package.txt") "$local/Imports/Zelda-Seed.zip"
$uiProcess=[StartProbe]::Run("$($registered.PackageFamilyName)!Ui")
Write-Host "Production hub UI PID $uiProcess"
$end=[datetime]::UtcNow.AddSeconds(70)
while(-not (Test-Path "$local/ui-evidence.json") -and [datetime]::UtcNow -lt $end){Start-Sleep -Milliseconds 500}
if(-not (Test-Path "$local/ui-evidence.json")){throw 'Windows web host produced no UI evidence'}
$uiReport=Get-Content -Raw "$local/ui-evidence.json" | ConvertFrom-Json
Write-Host "UI evidence: $($uiReport | ConvertTo-Json -Depth 5 -Compress)"
if(-not $uiReport.success){throw "Production UI failed: $($uiReport.detail)"}
foreach($dir in 'soh','2ship','Games','WWHD','Imports'){
    if(-not (Test-Path "$local/$dir" -PathType Container)){throw "Portal folder $dir missing"}
}
Write-Host 'PASS: real hub UI performed storage setup, inventory, page switching and rescan under Windows WWAHost.'

$fixture=(Get-Content -Raw "$local/fixture-sha.json" | ConvertFrom-Json).PSObject.Properties
foreach($entry in $fixture){
    $actual=(Get-FileHash -Algorithm SHA256 "$local/$($entry.Name)").Hash.ToLower()
    if($actual -ne $entry.Value){throw "Fixture differs after import: $($entry.Name)"}
    Write-Host "Imported file SHA-256 matched for $($entry.Name)"
}

# Select the newly imported room and its real named slots through the production UI.
$env:SKIP_REQUIREMENTS_UPDATE='1'
$env:PYTHONUTF8='1'
Run python @("$source/online-fixture.py",$serverSource,$work,$local,'imported')
$uiHost=Get-Process -Id $uiProcess -ErrorAction SilentlyContinue
if($uiHost -and $uiHost.ProcessName -eq 'WWAHost'){Stop-Process -Id $uiProcess -Force; $uiHost.WaitForExit()}
$importedId='5588e1a18f565b16fba4e27ff0ae2399772a2252c01fc97199a53e982d87689c'
$step=0
foreach($game in 'oot','mm','oot','mm'){
    $step++
    Remove-Item -ErrorAction SilentlyContinue "$local/room-step-$step.json","$local/1.txt"
    [IO.File]::WriteAllText("$local/step.txt","$step")
    [IO.File]::WriteAllText("$local/imported-request.json",(@{id=$importedId;game=$game}|ConvertTo-Json -Compress))
    $uiProcess=[StartProbe]::Run("$($registered.PackageFamilyName)!Ui")
    $deadline=[datetime]::UtcNow.AddSeconds(35)
    while(-not (Test-Path "$local/1.txt") -and [datetime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 250}
    if(Test-Path "$local/room-failure.txt"){throw (Get-Content -Raw "$local/room-failure.txt")}
    if(-not (Test-Path "$local/room-step-$step.json")){throw "Imported seed failed to launch native $game via its UI"}
    $evidence=Get-Content -Raw "$local/room-step-$step.json" | ConvertFrom-Json
    if($evidence.binding -notlike "*$importedId*" -or $evidence.binding -notlike "*$(if($game -eq 'oot'){'Ocarina'}else{'Mask'})*"){throw 'Wrong imported slot'}
    if((Get-Content -Raw "$local/1.txt") -notlike '*wk-zelda-fusion:*'){throw 'Wrong imported campaign protocol'}
    Write-Host "Imported campaign native: $(Get-Content -Raw "$local/room-step-$step.json")"
    $uiHost=Get-Process -Id $uiProcess -ErrorAction SilentlyContinue
    if($uiHost -and $uiHost.ProcessName -eq 'WWAHost'){Stop-Process -Id $uiProcess -Force; $uiHost.WaitForExit()}
}
Remove-Item "$local/imported-request.json"
Write-Host 'PASS: WWAHost selected imported generated slots and its native package protocol exchanged both real items after cold relaunch.'
$beforeUpgrade=(Get-FileHash $journal.FullName).Hash
$document=[xml](Get-Content -Raw -Encoding UTF8 "$layout/AppxManifest.xml")
$document.Package.Identity.Version='1.0.1.0'
$document.Save("$layout/AppxManifest.xml")
Run "$sdk/makeappx.exe" @('pack','/o','/d',$layout,'/p',"$work/upgrade.msix")
Run "$sdk/signtool.exe" @('sign','/fd','SHA256','/sha1',$sign.Thumbprint,"$work/upgrade.msix")
Add-AppxPackage -Path "$work/upgrade.msix" -ForceApplicationShutdown
$updated=Get-AppxPackage -Name WesKestis.MultiworldActivationProbe
if($updated.Version -ne '1.0.1.0' -or $updated.PackageFamilyName -ne $registered.PackageFamilyName){throw 'In-place update did not retain the family'}
if((Get-FileHash $journal.FullName).Hash -ne $beforeUpgrade){throw 'Update changed solo progress'}
foreach($entry in $fixture){
    if((Get-FileHash "$local/$($entry.Name)").Hash.ToLower() -ne $entry.Value){throw 'Update lost Portal content'}
}
Write-Host 'PASS: in-place version update preserved family, room journal and both imported payloads.'
# Renew the development key without changing the manifest publisher or any user data.
$renewed=New-SelfSignedCertificate -Type Custom -Subject 'CN=Zelda Activation Probe' -KeyUsage DigitalSignature -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3','2.5.29.19={text}') -CertStoreLocation Cert:\CurrentUser\My
if($renewed.Thumbprint -eq $sign.Thumbprint){throw 'Replacement signer unexpectedly has the old thumbprint'}
Export-Certificate -Cert $renewed -FilePath "$work/replacement.cer" | Out-Null
Import-Certificate -FilePath "$work/replacement.cer" -CertStoreLocation Cert:\LocalMachine\TrustedPeople | Out-Null
$document.Package.Identity.Version='1.0.2.0'
$document.Save("$layout/AppxManifest.xml")
Run "$sdk/makeappx.exe" @('pack','/o','/d',$layout,'/p',"$work/renewal.msix")
Run "$sdk/signtool.exe" @('sign','/fd','SHA256','/sha1',$renewed.Thumbprint,"$work/renewal.msix")
Add-AppxPackage -Path "$work/renewal.msix" -ForceApplicationShutdown
$renewedPackage=Get-AppxPackage -Name WesKestis.MultiworldActivationProbe
if($renewedPackage.Version -ne '1.0.2.0' -or $renewedPackage.PackageFamilyName -ne $registered.PackageFamilyName){throw 'Renewed signer did not retain the app identity'}
if((Get-FileHash $journal.FullName).Hash -ne $beforeUpgrade){throw 'Renewed signer lost the room journal'}
foreach($entry in $fixture){
    if((Get-FileHash "$local/$($entry.Name)").Hash.ToLower() -ne $entry.Value){throw 'Renewed signer update lost Portal content'}
}
Write-Host 'PASS: update signed with a newly trusted development certificate with matching subject preserved identity, room and imports.'
# Run the actual WinRT MessageWebSocket backend against the stock AP 0.6.7 server.
$env:SKIP_REQUIREMENTS_UPDATE='1'
$env:PYTHONUTF8='1'
Run python @("$source/online-fixture.py",$serverSource,$work,$local)
Run 'CheckNetIsolation' @('LoopbackExempt','-a',"-n=$($registered.PackageFamilyName)")
$serverPort=(Get-Content -Raw "$work/server-port.txt").Trim()
$server=Start-Process -FilePath (Get-Command python).Source -WorkingDirectory $serverSource -PassThru -NoNewWindow -ArgumentList @('-u','MultiServer.py',"$work/room.archipelago",'--host','127.0.0.1','--port',$serverPort,'--disable_save') -RedirectStandardOutput "$work/server.log" -RedirectStandardError "$work/server-errors.log"
try {
    $deadline=[datetime]::UtcNow.AddSeconds(15)
    while(-not (Select-String -Quiet -Path "$work/server.log","$work/server-errors.log" -Pattern 'Hosting game at') -and [datetime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 200}
    $step=0
    foreach($id in 1,2,1,2){
        $step++
        [IO.File]::WriteAllText("$local/step.txt","$step")
        [IO.File]::WriteAllText("$local/request.txt","$id")
        Remove-Item -Force -ErrorAction SilentlyContinue "$local/$id.txt"
        $hubPid=[StartProbe]::Run("$($registered.PackageFamilyName)!Hub")
        $deadline=[datetime]::UtcNow.AddSeconds(40)
        while(-not (Test-Path "$local/$id.txt") -and [datetime]::UtcNow -lt $deadline){Start-Sleep -Milliseconds 300}
        if(Test-Path "$local/room-failure.txt"){throw (Get-Content -Raw "$local/room-failure.txt")}
        if(-not (Test-Path "$local/online-step-$step.json")){
            Get-ChildItem "$local/*.txt","$local/Archipelago/*-status.txt" | ForEach-Object {Write-Host "$($_.Name): $(Get-Content -Raw $_.FullName)"}
            Get-Process -Name 'probe*','WWAHost' -ErrorAction SilentlyContinue | Select-Object Id,ProcessName,Responding | Format-Table
            Get-WinEvent -FilterHashtable @{LogName='Application'; StartTime=(Get-Date).AddMinutes(-2)} -ErrorAction SilentlyContinue | Where-Object {$_.Id -in 1000,1001,1002} | ForEach-Object { Write-Host $_.Message }
            throw "Missing online native room step $step"
        }
        $online=Get-Content -Raw "$local/online-step-$step.json" | ConvertFrom-Json
        $frameworkPath=$online.runtime
        if($frameworkPath -notlike '*Microsoft.VCLibs.140.00_14.0.33519.0_x64__8wekyb3d8bbwe\MSVCP140_APP.dll'){throw "Unexpected loaded framework: $frameworkPath"}
        Write-Host "Live Archipelago room: $($online|ConvertTo-Json -Compress -Depth 4)"
        $hub=Get-Process -Id $hubPid -ErrorAction SilentlyContinue
        if($hub -and $hub.ProcessName -eq 'WWAHost'){Stop-Process -Id $hubPid -Force; $hub.WaitForExit()}
    }
    Write-Host 'PASS: native MessageWebSocket transports delivered both generated AP items through stock MultiServer 0.6.7 across four cold game launches.'
} finally {
    Get-Content "$work/server.log","$work/server-errors.log"
    if(-not $server.HasExited){Stop-Process -Id $server.Id -Force}
}
