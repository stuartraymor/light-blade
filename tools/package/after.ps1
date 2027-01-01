# Adds the loose files, the launchers and the saved game, then puts the new copy in place. Called by package-game.bat.
param([string]$Root, [string]$Pack)
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path -LiteralPath $Root).Path
$Staged = Join-Path $Pack 'Packaging\Staged\Windows'
$Game = Join-Path $Staged 'LightBlade'
if (-not (Test-Path -LiteralPath (Join-Path $Game 'Binaries\Win64\LightBlade.exe'))) { Write-Host "No packed game in $Staged."; exit 1 }

# Read at run time through the project folder, which in a packed game is the folder LightBlade.
$Loose = @('SourceAssets\world\height.png', 'SourceAssets\world\trees.png', 'SourceAssets\world\mask_Road.png', 'SourceAssets\world\mask_Snow.png',
  'SourceAssets\world\world.json', 'SourceAssets\world\gorge.json', 'SourceAssets\UI\interface.png', 'SourceAssets\UI\lettering.png', 'SourceAssets\UI\lettering.bin',
  'SourceAssets\UI\places.jpg', 'SourceAssets\UI\worldmap.jpg', 'SourceAssets\UI\Barlow-OFL.txt', 'Previews\Frontier-Swordswoman.png')
foreach ($File in $Loose) {
  $To = Join-Path $Game $File
  New-Item -ItemType Directory -Force (Split-Path $To) | Out-Null
  Copy-Item -LiteralPath (Join-Path $Root $File) -Destination $To -Force
}

# The launchers take their picture settings from the project's own, so both look the same.
function Read-Setting($File, $Name) {
  $Line = Select-String -LiteralPath (Join-Path $Root $File) -Pattern ('^set "' + $Name + '=(.+)"') | Select-Object -First 1
  if (-not $Line) { throw "No $Name in $File" }
  $Line.Matches[0].Groups[1].Value
}
$Words = @{ '@ART@' = Read-Setting 'tools\field-art.bat' 'FIELD_ART'; '@BEAUTIFUL@' = Read-Setting 'tools\beautiful-detail.bat' 'DETAIL'; '@QUICK@' = Read-Setting 'native-detail.bat' 'DETAIL' }
$Great = $env:LIGHTBLADE_GREAT -eq '1'
$Art = $Words['@ART@']
# A copy that can trace light also holds the newer shaders. Its ordinary launchers ask for the ones that were tested.
if ($Great) { $Words['@ART@'] = "$Art -sm5" }
foreach ($File in Get-ChildItem -LiteralPath (Join-Path $Root 'tools\package\files')) {
  $Text = [IO.File]::ReadAllText($File.FullName)
  foreach ($Key in $Words.Keys) { $Text = $Text.Replace($Key, $Words[$Key]) }
  $Text = $Text.Replace("`r`n", "`n").Replace("`n", "`r`n")
  [IO.File]::WriteAllText((Join-Path $Staged $File.Name), $Text, (New-Object Text.ASCIIEncoding))
}

# Only a copy packed with package-great-card.bat can trace light, so only that one gets these launchers.
$Words['@ART@'] = $Art
if ($Great) {
  foreach ($Key in 'HIGH', 'MAX', 'LIGHT') { $Words["@GREAT_$Key@"] = Read-Setting 'tools\great-detail.bat' "GREAT_$Key" }
  foreach ($File in Get-ChildItem -LiteralPath (Join-Path $Root 'tools\package\great')) {
    $Text = [IO.File]::ReadAllText($File.FullName)
    foreach ($Key in $Words.Keys) { $Text = $Text.Replace($Key, $Words[$Key]) }
    $Text = $Text.Replace("`r`n", "`n").Replace("`n", "`r`n")
    [IO.File]::WriteAllText((Join-Path $Staged $File.Name), $Text, (New-Object Text.ASCIIEncoding))
  }
}

# Go on with the journey: the saves that were played last, of the copy before this one or of the project.
$Done = Join-Path $Pack 'Playable'
$Saves = Join-Path $Game 'Saved\SaveGames'
New-Item -ItemType Directory -Force $Saves | Out-Null
$Newest = @((Join-Path $Done 'LightBlade\Saved\SaveGames'), (Join-Path $Root 'Saved\SaveGames')) | Where-Object { Test-Path -LiteralPath $_ } |
  ForEach-Object { Get-ChildItem -LiteralPath $_ -Filter 'roads_preview_*.lbs' } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($Newest) {
  Get-ChildItem -LiteralPath $Newest.DirectoryName -Filter 'roads_preview_*.lbs' | ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $Saves -Force }
  Write-Host "Saved journey taken from $($Newest.DirectoryName)."
}

# The old copy is set aside, never deleted here.
if (Test-Path -LiteralPath $Done) { Rename-Item -LiteralPath $Done -NewName ('Playable before ' + (Get-Date -Format 'yyyy-MM-dd HHmm')) }
Move-Item -LiteralPath $Staged -Destination $Done
$Size = (Get-ChildItem -LiteralPath $Done -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ("Packed game ready: {0}, {1:N1} GB. The folder Packaging beside it is only work space." -f $Done, ($Size / 1GB))
