$ErrorActionPreference = 'Stop'
$sourceRoot = 'D:/JoJoEngine/FluidNinjaLIVE/FluidNinjaLIVE'
$targetRoot = 'D:/JoJoEngine/ProjectAscend'
$sourceCode = Join-Path $sourceRoot 'Source/FluidNinjaCpp'
$targetCode = Join-Path $targetRoot 'Plugins/FluidNinjaCpp/Source/FluidNinjaCpp'
$sourceAssets = Join-Path $sourceRoot 'Content/FluidNinjaLive'
$targetAssets = Join-Path $targetRoot 'Content/FluidNinjaLive'
if ((Test-Path -LiteralPath $targetCode) -or (Test-Path -LiteralPath $targetAssets)) {
    throw 'Destination already exists. This migration never overwrites existing source or assets.'
}
if (Get-Process UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    throw 'Save and close editors before migrating.'
}
$skip = @('FluidNinjaCppRuntimeSmoke.cpp','FluidNinjaPerformance.cpp','FluidNinjaCpp.cpp')
$records = @()
foreach ($file in Get-ChildItem -LiteralPath $sourceCode -Recurse -File) {
    if ($file.Name -in $skip) { continue }
    $relative = [IO.Path]::GetRelativePath($sourceCode, $file.FullName)
    $destination = Join-Path $targetCode $relative
    New-Item -ItemType Directory -Path (Split-Path $destination) -Force | Out-Null
    Copy-Item -LiteralPath $file.FullName -Destination $destination
    $records += [pscustomobject]@{path=[IO.Path]::GetRelativePath($targetRoot,$destination);sha256=(Get-FileHash -LiteralPath $destination).Hash}
}
Copy-Item -LiteralPath $sourceAssets -Destination $targetAssets -Recurse
foreach ($file in Get-ChildItem -LiteralPath $sourceAssets -Recurse -File) {
    $relative = [IO.Path]::GetRelativePath($sourceAssets, $file.FullName)
    $destination = Join-Path $targetAssets $relative
    $expected = (Get-FileHash -LiteralPath $file.FullName).Hash
    if ((Get-FileHash -LiteralPath $destination).Hash -ne $expected) { throw "Asset hash mismatch: $relative" }
    $records += [pscustomobject]@{path=[IO.Path]::GetRelativePath($targetRoot,$destination);sha256=$expected}
}
# Generated evidence, not project configuration.
New-Item -ItemType Directory -Path "$targetRoot/Saved/FluidNinjaMigration" -Force | Out-Null
$records | ConvertTo-Json -Depth 4 | Set-Content "$targetRoot/Saved/FluidNinjaMigration/files.json" -Encoding utf8
Write-Output "Copied and hashed $($records.Count) files. No existing assets overwritten."
