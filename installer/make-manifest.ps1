# Writes the list of game parts that the setup file carries: names, sizes and SHA-256 hashes.
#   make-manifest.ps1 -Parts "E:\Light Blade\Release" -UnpackedBytes 21474836480 -Version 0.2.0
param([Parameter(Mandatory)][string]$Parts, [Parameter(Mandatory)][long]$UnpackedBytes, [Parameter(Mandatory)][string]$Version,
  [string]$BaseUrl = '', [string]$Out = (Join-Path $PSScriptRoot 'manifest.iss'))
$ErrorActionPreference = 'Stop'
if (-not $BaseUrl) { $BaseUrl = "https://github.com/stuartraymor/light-blade/releases/download/v$Version/" }
$Files = @(Get-ChildItem -LiteralPath $Parts -Filter 'LightBlade-win64.7z.*' | Sort-Object Name)
if (-not $Files) { throw "No LightBlade-win64.7z parts in $Parts" }
# LightBlade.iss includes this file twice: first for the definitions, then for the list inside its code.
$Lines = @('#ifndef GameVersion', '; Written by make-manifest.ps1. Do not edit by hand.', "#define GameVersion `"$Version`"", "#define BaseUrl `"$BaseUrl`"",
  "#define UnpackedBytes `"$UnpackedBytes`"", '#else', 'procedure FillParts;', 'begin')
foreach ($File in $Files) {
  $Hash = (Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash.ToLower()
  $Lines += "  AddPart('$($File.Name)', '$($File.Length)', '$Hash');"
}
$Lines += 'end;', '#endif'
Set-Content -LiteralPath $Out -Value $Lines -Encoding ascii
Write-Host "$($Files.Count) parts listed in $Out"
