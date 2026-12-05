# Preserve only the audited, ROM-free core. An immutable branch per run keeps
# retrieval independent of GitHub Actions artifact retention and storage quotas.
$ErrorActionPreference = "Stop"
$repo = $env:GITHUB_REPOSITORY
if ($repo -ne "weskestis/soh-uwp-xbox-build" -or $env:GITHUB_REF_NAME -ne "codex/zelda-unified-mm-ap-20261205") {
    throw "Unexpected MM build source or branch"
}
$output = Join-Path $env:RUNNER_TEMP "zelda-mm-delivery"
New-Item -ItemType Directory -Force $output | Out-Null
$binary = (Resolve-Path "scratch/fusion-mm-diagnostics/mm_core.dll").Path
$zip = Join-Path $output "mm_core.zip"
Compress-Archive -LiteralPath $binary -DestinationPath $zip -CompressionLevel Optimal -Force
$run = $env:GITHUB_RUN_ID
$attempt = $env:GITHUB_RUN_ATTEMPT
$branch = "codex/zelda-unified-mm-core-$run-$attempt"
$utf8 = [Text.UTF8Encoding]::new($false)
function Post-GitData([string]$Api, $Body) {
    $file = Join-Path $output "request.json"
    [IO.File]::WriteAllText($file, ($Body | ConvertTo-Json -Depth 12 -Compress), $utf8)
    $reply = gh api --method POST "repos/$repo/git/$Api" --input $file
    if ($LASTEXITCODE -ne 0) { throw "GitHub transfer failed on $Api" }
    return ($reply | ConvertFrom-Json)
}
$proof = [ordered]@{
    source = $env:GITHUB_SHA
    run = "$run"
    run_attempt = "$attempt"
    file = "mm_core.dll"
    bytes = (Get-Item $binary).Length
    sha256 = (Get-FileHash $binary).Hash.ToLowerInvariant()
    archive_bytes = (Get-Item $zip).Length
    archive_sha256 = (Get-FileHash $zip).Hash.ToLowerInvariant()
}
$zipBlob = Post-GitData "blobs" @{encoding="base64";content=[Convert]::ToBase64String([IO.File]::ReadAllBytes($zip))}
$tree = Post-GitData "trees" @{tree=@(
    @{path="mm_core.zip";mode="100644";type="blob";sha=$zipBlob.sha},
    @{path="verification.json";mode="100644";type="blob";content=($proof | ConvertTo-Json)}
)}
$commit = Post-GitData "commits" @{message="Preserve audited Xbox MM core from run $run";tree=$tree.sha;parents=@()}
$ref = Post-GitData "refs" @{ref="refs/heads/$branch";sha=$commit.sha}
if ($ref.object.sha -ne $commit.sha) { throw "Transfer branch points to an unexpected commit" }
"Transfer ref: $branch"
"Commit: $($commit.sha)"
$proof | ConvertTo-Json
