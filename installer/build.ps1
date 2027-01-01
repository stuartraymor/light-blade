# Builds LightBlade-Setup.exe. Fetches Inno Setup 6.7.4 from its own GitHub release once, and checks its hash.
param([string]$Manifest = (Join-Path $PSScriptRoot 'manifest.iss'), [string]$Out = (Join-Path $PSScriptRoot 'Output'), [string]$Tools = (Join-Path $env:LOCALAPPDATA 'LightBladeTools'))
$ErrorActionPreference = 'Stop'
$Compiler = Join-Path $Tools 'Inno\ISCC.exe'
if (-not (Test-Path -LiteralPath $Compiler)) {
  New-Item -ItemType Directory -Force $Tools | Out-Null
  $Setup = Join-Path $Tools 'innosetup-6.7.4.exe'
  $ProgressPreference = 'SilentlyContinue'
  Invoke-WebRequest -UseBasicParsing 'https://github.com/jrsoftware/issrc/releases/download/is-6_7_4/innosetup-6.7.4.exe' -OutFile $Setup
  if ((Get-FileHash -LiteralPath $Setup).Hash -ne 'A549929319F9120716677C685535CA4671E4B937B5FDC87E2585F32D8EB30E8C') { throw 'Inno Setup has an unexpected hash.' }
  Start-Process -Wait -FilePath $Setup -ArgumentList '/VERYSILENT', '/PORTABLE=1', '/CURRENTUSER', '/NORESTART', "/DIR=`"$Tools\Inno`""
}
& $Compiler /Qp "/DManifest=$Manifest" "/O$Out" (Join-Path $PSScriptRoot 'LightBlade.iss')
if ($LASTEXITCODE) { throw 'The setup file did not compile.' }
Get-FileHash -LiteralPath (Join-Path $Out 'LightBlade-Setup.exe') | Format-List
