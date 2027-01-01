# Where the shader cache of package-great-card.bat goes, and afterwards whether it really went there.
param([string]$Cache, [switch]$After)
$ErrorActionPreference = 'Stop'
$Zen = Join-Path $Cache 'Zen'
if ($After) {
  $Size = 0
  if (Test-Path -LiteralPath $Zen) { $Size = (Get-ChildItem -LiteralPath $Zen -Recurse -File | Measure-Object Length -Sum).Sum }
  Write-Host ("Shader cache in {0}: {1:N1} GB." -f $Zen, ($Size / 1GB))
  if ($Size -lt 100MB) { Write-Host 'That is next to nothing, so the cache probably went to its usual place on C: instead.' }
  exit 0
}
# The engine's cache server outlives the editor for a while and would go on writing to its old place.
for ($Try = 0; $Try -lt 24 -and (Get-Process zenserver -ErrorAction SilentlyContinue); ++$Try) { Start-Sleep 5 }
if (Get-Process zenserver -ErrorAction SilentlyContinue) {
  Write-Host 'The cache server zenserver.exe is still running and would write to C:. Close everything of Unreal and the Epic launcher, then start again.'
  exit 1
}
$Drive = [IO.Path]::GetPathRoot($Cache)
if (-not (Test-Path -LiteralPath $Drive)) { Write-Host "$Drive is not there. Is the USB drive plugged in?"; exit 1 }
$Free = (New-Object IO.DriveInfo $Drive).AvailableFreeSpace
Write-Host ("Shader cache: {0}. {1} {2:N0} GB free." -f $Cache, $Drive, ($Free / 1GB))
# On its own 25 GB. On the drive that also takes the packed game, package-game.bat wants 45 GB more.
if ($Free -lt 25GB) { Write-Host "Less than 25 GB free on $Drive for the shader cache."; exit 1 }
New-Item -ItemType Directory -Force $Cache | Out-Null
