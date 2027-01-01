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

# Fonts and the instruments in the music ask that their licences travel with the game.
$Licences = Join-Path $Staged 'Licences'
New-Item -ItemType Directory -Force $Licences | Out-Null
foreach ($File in 'SourceAssets\UI\Barlow-OFL.txt', 'SourceAssets\fonts\Cinzel-OFL.txt', 'SourceAssets\fonts\AlegreyaSans-OFL.txt', 'SourceAssets\sound\MuseScore_General_License.md') {
  Copy-Item -LiteralPath (Join-Path $Root $File) -Destination $Licences -Force
}
$Notice = "Light Blade uses Unreal$([char]0xAE) Engine. Unreal$([char]0xAE) is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.`r`n`r`nUnreal$([char]0xAE) Engine, Copyright 1998 - 2027, Epic Games, Inc. All rights reserved.`r`n"
[IO.File]::WriteAllText((Join-Path $Licences 'Unreal Engine.txt'), $Notice, (New-Object Text.UTF8Encoding $true))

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

# LightBlade.exe opened by itself reads the same start line from this file.
$Play = [IO.File]::ReadAllText((Join-Path $Staged 'Play Light Blade.bat'))
if ($Play -notmatch '(?m)^set "LOOK=(.+)"') { throw 'Play Light Blade.bat has no LOOK line.' }
$Look = $Matches[1].Trim()
if ($Play -notmatch '(?m)^set "DETAIL=(.+)"') { throw 'Play Light Blade.bat has no DETAIL line.' }
[IO.File]::WriteAllText((Join-Path $Game 'DefaultStart.txt'), "/Game/LightBlade/World/Frontier $Look -fullscreen -NoSplash -ExecCmds=`"$($Matches[1].Trim()),t.MaxFPS 60`"", (New-Object Text.ASCIIEncoding))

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

# The build tool writes the engine's folder, with the Windows user name in it, into the program. Same length, neutral name.
$Exe = Join-Path $Game 'Binaries\Win64\LightBlade.exe'
$User = [IO.Path]::GetFileName($env:USERPROFILE)
$Latin = [Text.Encoding]::GetEncoding(28591)
$Code = $Latin.GetString([IO.File]::ReadAllBytes($Exe))
$Length = $Code.Length
foreach ($Slash in '\', '/') {
  $Code = $Code.Replace("Users$Slash$User$Slash", "Users$Slash$('x' * $User.Length)$Slash")
  $Old = $Latin.GetString([Text.Encoding]::Unicode.GetBytes("Users$Slash$User$Slash"))
  $Code = $Code.Replace($Old, $Latin.GetString([Text.Encoding]::Unicode.GetBytes("Users$Slash$('x' * $User.Length)$Slash")))
}
if ($Code.Length -ne $Length) { throw 'The program changed its length.' }
[IO.File]::WriteAllBytes($Exe, $Latin.GetBytes($Code))
$Code = $null

# Files that only developers need. The game does not ask for them, and the first one is not meant to be passed on.
foreach ($File in 'LightBlade\Binaries\Win64\D3D12\x64\d3d12SDKLayers.dll', 'Engine\Binaries\ThirdParty\Vulkan') {
  $Path = Join-Path $Staged $File
  if (Test-Path -LiteralPath $Path) { Remove-Item -LiteralPath $Path -Recurse -Force }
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
