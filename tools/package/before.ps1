# Is there room, and is nothing else using the memory? Called by package-game.bat.
param([string]$Pack, [string]$Engine, [int]$Room = 10)
$ErrorActionPreference = 'Stop'
function Stop-Here($Why) { Write-Host $Why; exit 1 }
if (Get-Process UnrealEditor, UnrealEditor-Cmd, LightBlade -ErrorAction SilentlyContinue) { Stop-Here 'Close Unreal and the game first.' }
if (-not (Test-Path (Join-Path $Engine 'Engine\Build\BatchFiles\RunUAT.bat'))) { Stop-Here "No RunUAT.bat in $Engine." }
$Drive = [IO.Path]::GetPathRoot($Pack)
if (-not (Test-Path $Drive)) { Stop-Here "$Drive is not there. Is the USB drive plugged in?" }
$Info = New-Object IO.DriveInfo $Drive
$Home1 = New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($env:SystemDrive + '\'))
Write-Host ("{0} {1}, {2:N0} GB free. {3} {4:N0} GB free." -f $Drive, $Info.DriveFormat, ($Info.AvailableFreeSpace / 1GB), $Home1.Name, ($Home1.AvailableFreeSpace / 1GB))
# The packed game is one file far over 4 GB, which FAT32 cannot hold.
if ($Info.DriveFormat -eq 'FAT32') { Stop-Here "$Drive is FAT32 and cannot hold files over 4 GB. Set LIGHTBLADE_PACK to a folder on another drive. Do not format this one." }
if ($Info.AvailableFreeSpace -lt 45GB) { Stop-Here "Less than 45 GB free on $Drive." }
if ($Home1.AvailableFreeSpace -lt ($Room * 1GB)) { Stop-Here "Less than $Room GB free on $($Home1.Name). Compiling needs a few GB there." }
New-Item -ItemType Directory -Force (Join-Path $Pack 'Packaging') | Out-Null
