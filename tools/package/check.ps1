# Starts the packed game without a window, loads the whole world, walks a few steps, takes pictures and reads the log.
param([string]$Root, [string]$Pack, [string]$Launcher = 'Play in a window.bat', [string]$Expect = '')
$ErrorActionPreference = 'Stop'
$Done = Join-Path $Pack 'Playable'
$Exe = Join-Path $Done 'LightBlade\Binaries\Win64\LightBlade.exe'
if (-not (Test-Path -LiteralPath $Exe)) { Write-Host "No packed game in $Done."; exit 1 }
$Test = Join-Path $Done 'LightBlade\Saved\Test'
New-Item -ItemType Directory -Force $Test | Out-Null
Copy-Item -LiteralPath (Join-Path $Root 'Tests\package.txt') -Destination $Test -Force
$Log = Join-Path $Test 'package.log'
if (Test-Path -LiteralPath $Log) { Remove-Item -LiteralPath $Log }
if (-not (Test-Path -LiteralPath (Join-Path $Done $Launcher))) { Write-Host "This copy has no launcher '$Launcher'."; exit 1 }
$Play = [IO.File]::ReadAllText((Join-Path $Done $Launcher))
if ($Play -notmatch '(?m)^set "LOOK=(.+)"' ) { Write-Host 'The launcher has no LOOK line.'; exit 1 }
$Look = $Matches[1].Trim()
if ($Play -notmatch '(?m)^set "DETAIL=(.+)"') { Write-Host 'The launcher has no DETAIL line.'; exit 1 }
$Detail = $Matches[1].Trim()
# FrontierTest keeps the saved journey out of it.
$Line = '/Game/LightBlade/World/Frontier ' + $Look.Replace('-FieldPreview -VillageRoads', '-StartTraveller') + ' -FrontierTest -FreshFrontierTest -RenderOffscreen -windowed -ResX=1280 -ResY=720 -unattended -NoSplash -NoSound -ExecCmds="' + $Detail + ',t.MaxFPS 60,DBScript package.txt" -abslog="' + $Log + '"'
$Run = Start-Process -FilePath $Exe -ArgumentList $Line -PassThru
if (-not $Run.WaitForExit(900000)) { $Run.Kill(); Write-Host "The packed game did not finish in 15 minutes. Read $Log."; exit 1 }
if (-not (Test-Path -LiteralPath $Log)) { Write-Host 'The packed game wrote no log.'; exit 1 }
$Bad = Select-String -LiteralPath $Log -Pattern 'Fatal error', 'Invalid world raster', 'Cannot read', 'Interface picture missing', 'Interface lettering missing', 'Ensure condition failed', 'FAIL:', 'Failed to find object', 'keeps its old look', 'no model ', 'Default Material will be used', 'missing: (?!none)[a-z]'
$Bad | Select-Object -First 30 | ForEach-Object { Write-Host $_.Line }
$Ended = Select-String -LiteralPath $Log -Pattern 'shot PackageNight' -SimpleMatch -Quiet
if (-not $Ended) { Write-Host "The script did not reach its end. Read $Log."; exit 1 }
if ($Expect -and -not (Select-String -LiteralPath $Log -Pattern $Expect -SimpleMatch -Quiet)) { Write-Host "The log has no line '$Expect'. Read $Log."; exit 1 }
if ($Bad) { Write-Host "The packed game runs, with the lines above to look at. Pictures and log: $Test"; exit 2 }
Write-Host "The packed game runs. Look at PackageDay.png, PackageForest.png and PackageNight.png in $Test"
