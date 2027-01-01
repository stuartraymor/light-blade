# Read-only check of a committed art revision before hydrating its files.
param([string]$Revision = 'feature/aaa-art-assets')
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    $commit = git rev-parse --verify --end-of-options "$Revision^{commit}"
    if ($LASTEXITCODE) { throw 'Cannot resolve the art revision' }
    $raw = git lfs ls-files --json $commit
    if ($LASTEXITCODE) { throw 'Cannot read Git LFS inventory' }
    $files = ($raw | Out-String | ConvertFrom-Json).files
    $packages = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
    [long]$bytes = 0
    foreach ($file in $files) {
        if ($file.name -notmatch '^(Content/LightBlade/ArtExpansion|SourceAssets/ArtExpansion|Reference Art/Monsters)/') { continue }
        if (!$file.downloaded) { throw "Missing LFS object for $($file.name)" }
        if ($file.name.EndsWith('.uasset')) { [void]$packages.Add($file.name) }
        if (!(Test-Path -LiteralPath $file.name)) { $bytes += $file.size }
    }
    $csv = git show "${commit}:SourceAssets/ArtExpansion/Documentation/Monsters.csv"
    if ($LASTEXITCODE) { throw 'Missing monster inventory' }
    $current = @($csv | ConvertFrom-Csv | Where-Object Version -eq Current)
    if (!$current.Count) { throw 'No current meshes in inventory' }
    foreach ($entry in $current) {
        $mesh = ($entry.'UE mesh'.Split('.')[0] -replace '^/Game/', 'Content/') + '.uasset'
        if (!$packages.Contains($mesh)) { throw "Missing mesh package $mesh" }
    }
    $free = (Get-Item .).PSDrive.Free
    [pscustomobject]@{
        Revision = $commit
        Packages = $packages.Count
        CurrentMonsterMeshes = $current.Count
        AdditionalLfsGiB = [Math]::Round($bytes / 1GB, 2)
        FreeGiB = [Math]::Round($free / 1GB, 2)
        FitsBeforeBuild = $bytes -lt $free
    }
} finally {
    Pop-Location
}
