# Use the same resolver as the batch launchers without editing user settings.
$ErrorActionPreference = 'Stop'
$enginePath = & $env:ComSpec /d /v:on /c "call `"$PSScriptRoot\engine.bat`" && echo !LIGHTBLADE_UE!"
if ($LASTEXITCODE -or !$enginePath) { throw ($enginePath -join [Environment]::NewLine) }
return $enginePath.Trim()
