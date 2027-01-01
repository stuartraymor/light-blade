# Builds the setup file around a small stand-in game and tries it out on this PC: install with a broken connection,
# start, update from files beside it, damaged files, a running game, uninstall. Leaves pictures of every page in test\out.
# Made for a throwaway Windows machine; it refuses to run where Light Blade is installed.
#   test.ps1 files    only the installs, without looking
#   test.ps1 pages    only the pages
param([string]$Part = 'all')
$ErrorActionPreference = 'Stop'
$Here = $PSScriptRoot; $Root = Split-Path $Here; $Out = Join-Path $Here 'out'
$App = Join-Path $env:LOCALAPPDATA 'Programs\Light Blade'
if (Test-Path -LiteralPath $App) { throw "Light Blade is installed in $App. This test is only for a clean PC." }
$Work = Join-Path $env:LOCALAPPDATA 'lightblade-test'   # not TEMP, which can be a short 8.3 path
if (Test-Path $Work) { Remove-Item -Recurse -Force $Work }
$Game = "$Work\game"; $Parts = "$Work\parts"
New-Item -ItemType Directory -Force $Out, $Parts, "$Game\LightBlade\Binaries\Win64", "$Game\LightBlade\Content\Paks", "$Game\LightBlade\SourceAssets\world\empty folder", "$Game\Engine\Extras" | Out-Null
$script:Failed = 0
function Check([string]$What, [bool]$Ok) { if ($Ok) { Write-Host "ok    $What" } else { Write-Host "FAIL  $What"; $script:Failed++ } }

# --- The stand-in game: the real launchers, and a program that writes down how it was started ---
Add-Type -OutputAssembly "$Game\LightBlade.exe" -OutputType WindowsApplication -TypeDefinition 'class P { static void Main(string[] a) { System.IO.File.WriteAllText(System.AppDomain.CurrentDomain.BaseDirectory + "started.txt", string.Join(" ", a)); } }'
Copy-Item "$Game\LightBlade.exe" "$Game\LightBlade\Binaries\Win64\LightBlade.exe"
foreach ($File in Get-ChildItem -LiteralPath (Join-Path (Split-Path $Root) 'tools\package\files')) { Copy-Item -LiteralPath $File.FullName $Game }
$Random = New-Object Random 7
foreach ($Name in 'LightBlade\Content\Paks\pakchunk0-Windows.ucas', 'LightBlade\Content\Paks\pakchunk0-Windows.utoc', 'LightBlade\SourceAssets\world\world.json', 'Engine\Extras\note.txt') {
  $Data = New-Object byte[] $(if ($Name -like '*.ucas') { 14MB } else { 200KB }); $Random.NextBytes($Data); [IO.File]::WriteAllBytes("$Game\$Name", $Data)
}
$Unpacked = (Get-ChildItem -Recurse -File $Game | Measure-Object Length -Sum).Sum
Push-Location $Game; & 7z a -mx1 -v5m "$Parts\LightBlade-win64.7z" * | Out-Null; Pop-Location
& "$Root\make-manifest.ps1" -Parts $Parts -UnpackedBytes $Unpacked -Version 0.2.0 -BaseUrl 'http://127.0.0.1:8123/' -Out "$Work\manifest.iss"
& "$Root\build.ps1" -Manifest "$Work\manifest.iss" -Out "$Work\online"
$Setup = "$Work\online\LightBlade-Setup.exe"
function Start-Server([int]$Rate) { Start-Process python -ArgumentList "`"$Here\server.py`"", "`"$Parts`"", 8123, $Rate -PassThru -WindowStyle Hidden -RedirectStandardOutput "$Out\server-$Rate.txt" }
function Run-Setup([string]$Exe, [string]$Log) {
  $P = Start-Process $Exe -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', "/LOG=`"$Out\$Log.txt`"" -PassThru
  if (-not $P.WaitForExit(180000)) { $P.Kill(); throw "$Log took too long" }
  if ($P.ExitCode) { Get-Content "$Out\$Log.txt" -Tail 25 | ForEach-Object { Write-Host "  | $_" } }
  $P.ExitCode
}
function Same {
  foreach ($File in Get-ChildItem -Recurse -File $Game) {
    $There = $App + $File.FullName.Substring($Game.Length)
    if (-not (Test-Path -LiteralPath $There) -or (Get-FileHash -LiteralPath $There).Hash -ne (Get-FileHash -LiteralPath $File.FullName).Hash) { Write-Host "  differs: $There"; return $false }
  }
  $true
}
# The uninstaller goes on as a copy of itself after the first program ends.
function Uninstall { $P = Start-Process "$App\unins000.exe" -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES' -PassThru; $P.WaitForExit(); for ($i = 0; $i -lt 60 -and ((Test-Path "$App\unins000.exe") -or (Test-Path "$App\LightBlade\Saved\Logs")); $i++) { Start-Sleep -Milliseconds 250 } ; $P.ExitCode }
$Key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{6B1E7C52-5B0C-4D0E-9C64-2E1F3A9D7B41}_is1'
$Menu = Join-Path ([Environment]::GetFolderPath('Programs')) 'Light Blade.lnk'; $Desk = Join-Path ([Environment]::GetFolderPath('Desktop')) 'Light Blade.lnk'

if ($Part -ne 'pages') {
Write-Host '--- First install, with a connection that breaks once'
$Server = Start-Server 0; Start-Sleep 2
Check 'setup ends well' ((Run-Setup $Setup 'install') -eq 0)
Stop-Process $Server
Check 'the connection did break' ((Get-Content "$Out\server-0.txt" -Raw) -match 'cut')
Check 'every file is there and unchanged' (Same)
Check 'the downloads are cleared away' (-not (Test-Path "$App\Setup downloads"))
Check 'shortcuts in the Start menu and on the desktop' ((Test-Path $Menu) -and (Test-Path $Desk))
Check 'listed in Windows settings' ((Test-Path $Key) -and (Get-ItemProperty $Key).DisplayVersion -eq '0.2.0')

Write-Host '--- Play'
Start-Process $Menu
for ($i = 0; $i -lt 60 -and -not (Test-Path "$App\started.txt"); $i++) { Start-Sleep -Milliseconds 500 }
Check 'the shortcut starts the game' (Test-Path "$App\started.txt")
if (Test-Path "$App\started.txt") { Remove-Item "$App\started.txt" }

Write-Host '--- Update without internet, from parts beside the setup file'
New-Item -ItemType Directory -Force "$App\LightBlade\Saved\SaveGames", "$App\LightBlade\Saved\Logs", "$Work\offline" | Out-Null
Set-Content "$App\LightBlade\Saved\SaveGames\journey.sav" 'level 5'; Set-Content "$App\LightBlade\Saved\Logs\a.log" 'x'
Set-Content "$App\LightBlade\Content\Paks\pakchunk9-old.pak" 'old'; Set-Content "$App\LightBlade\Content\Paks\pakchunk0-Windows.utoc" 'damaged'
Copy-Item $Setup, "$Parts\*" "$Work\offline"
Check 'setup ends well' ((Run-Setup "$Work\offline\LightBlade-Setup.exe" 'update') -eq 0)
Check 'every file is there and unchanged' (Same)
Check 'files of the old version are gone' (-not (Test-Path "$App\LightBlade\Content\Paks\pakchunk9-old.pak"))
Check 'the saved journey is kept' ((Get-Content "$App\LightBlade\Saved\SaveGames\journey.sav") -eq 'level 5')
Check 'the parts beside setup are kept' ((Get-ChildItem "$Work\offline").Count -eq (Get-ChildItem $Parts).Count + 1)

Write-Host '--- A damaged part and no internet'
$Bytes = [IO.File]::ReadAllBytes("$Work\offline\LightBlade-win64.7z.002"); $Bytes[1000] = $Bytes[1000] -bxor 255; [IO.File]::WriteAllBytes("$Work\offline\LightBlade-win64.7z.002", $Bytes)
Check 'setup refuses' ((Run-Setup "$Work\offline\LightBlade-Setup.exe" 'damaged') -ne 0)
Check 'the installed game is untouched' (Same)

Write-Host '--- While the game is running'
$Lock = [IO.File]::Open("$App\LightBlade\Binaries\Win64\LightBlade.exe", 'Open', 'Read', 'Read')
Check 'setup refuses' ((Run-Setup $Setup 'running') -ne 0)
Check 'and says why' ((Get-Content "$Out\running.txt" -Raw) -match 'Light Blade is running')
$Lock.Close()

Check 'no script errors in any log' (-not (Select-String -Path "$Out\*.txt" -Pattern 'Exception message' -Quiet))

Write-Host '--- Uninstall'
New-Item -ItemType Directory -Force "$App\Engine\Saved\Config\Windows" | Out-Null; Set-Content "$App\Engine\Saved\Config\Windows\Manifest.ini" '[x]'
Check 'it ends well' ((Uninstall) -eq 0)
$Left = @(Get-ChildItem -Recurse -File $App -ErrorAction SilentlyContinue | ForEach-Object FullName)
Check 'only the saved journey is left' ($Left.Count -eq 1 -and $Left[0] -like '*journey.sav')
if ($Left.Count -ne 1) { $Left | Write-Host }
Check 'the Engine folder is gone' (-not (Test-Path "$App\Engine"))
Check 'shortcuts and the settings entry are gone' (-not (Test-Path $Menu) -and -not (Test-Path $Desk) -and -not (Test-Path $Key))
Remove-Item -Recurse -Force $App
}

if ($Part -ne 'files') {
Write-Host '--- The pages, as a person sees them'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Text; using System.Drawing; using System.Runtime.InteropServices;
public static class Win {
  delegate bool E(IntPtr h, IntPtr l); public struct R { public int L, T, Rt, B; }
  [DllImport("user32")] static extern bool EnumWindows(E e, IntPtr l); [DllImport("user32")] static extern bool EnumChildWindows(IntPtr p, E e, IntPtr l);
  [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n); [DllImport("user32")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr h, StringBuilder s, int n);
  [DllImport("user32")] static extern bool GetWindowRect(IntPtr h, out R r); [DllImport("user32")] static extern bool PostMessage(IntPtr h, int m, IntPtr w, IntPtr l); [DllImport("user32")] static extern bool SetForegroundWindow(IntPtr h);
  static string Text(IntPtr h) { var s = new StringBuilder(300); GetWindowText(h, s, 300); return s.ToString(); }
  static string Class(IntPtr h) { var s = new StringBuilder(300); GetClassName(h, s, 300); return s.ToString(); }
  public static IntPtr Form() { IntPtr f = IntPtr.Zero; EnumWindows((h, l) => { if (IsWindowVisible(h) && Class(h) == "TWizardForm") f = h; return true; }, IntPtr.Zero); return f; }
  public static string Texts() { var s = new StringBuilder(); EnumChildWindows(Form(), (h, l) => { if (IsWindowVisible(h)) s.Append(Class(h) + "=" + Text(h) + "; "); return true; }, IntPtr.Zero); return s.ToString(); }
  public static bool Click(string text) { bool ok = false; EnumChildWindows(Form(), (h, l) => { if (!ok && IsWindowVisible(h) && Text(h).Replace("&", "") == text) { PostMessage(h, 0xF5, IntPtr.Zero, IntPtr.Zero); ok = true; } return true; }, IntPtr.Zero); return ok; }
  public static void Shot(string file) { R r; var f = Form(); SetForegroundWindow(f); System.Threading.Thread.Sleep(500); GetWindowRect(f, out r); using (var b = new Bitmap(r.Rt - r.L, r.B - r.T)) { using (var g = Graphics.FromImage(b)) g.CopyFromScreen(r.L, r.T, 0, 0, b.Size); b.Save(file); if (System.Environment.GetEnvironmentVariable("GITHUB_ACTIONS") == "true") Log(b, file); } }
  // In GitHub's run each picture also goes into the log, small, so it can be seen there without a download.
  static void Log(Bitmap b, string file) { using (var m = new System.IO.MemoryStream()) { b.Save(m, System.Drawing.Imaging.ImageFormat.Jpeg); Console.WriteLine("picture " + System.IO.Path.GetFileName(file) + " " + Convert.ToBase64String(m.ToArray())); } }
}
'@
function Wait-Click([string]$Text, [int]$Seconds) { for ($i = 0; $i -lt $Seconds * 4; $i++) { if ([Win]::Click($Text)) { return $true }; Start-Sleep -Milliseconds 250 }; $false }
$Server = Start-Server 1200000; Start-Sleep 2
$Person = Start-Process $Setup -ArgumentList "/LOG=`"$Out\pages.txt`"" -PassThru
for ($i = 0; $i -lt 80 -and [Win]::Form() -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250 }
Start-Sleep 2; [Win]::Shot("$Out\1-start.png")
Write-Host "Window: $([Win]::Form()), $([Win]::Texts())"
Check 'Install is there' (Wait-Click 'Install' 5)
if ($script:Failed) { Stop-Process $Person, $Server -Force; exit 1 }
Start-Sleep 6; [Win]::Shot("$Out\2-download.png")
Check 'Pause works' (Wait-Click 'Pause' 5)
Start-Sleep 3; [Win]::Shot("$Out\3-paused.png")
Check 'the finished part is kept' (Test-Path "$App\Setup downloads\LightBlade-win64.7z.001")
Check 'Continue works' (Wait-Click 'Continue' 5)
Start-Sleep 3; [Win]::Shot("$Out\4-continued.png")
for ($i = 0; $i -lt 240 -and -not (Test-Path $Key); $i++) { Start-Sleep -Milliseconds 250 }
Start-Sleep 3; [Win]::Shot("$Out\5-finished.png")
Check 'Finish works' (Wait-Click 'Finish' 20)
for ($i = 0; $i -lt 60 -and -not (Test-Path "$App\started.txt"); $i++) { Start-Sleep -Milliseconds 500 }
Check 'the game starts after Finish' (Test-Path "$App\started.txt")
if (-not $Person.HasExited) { Start-Sleep 3 }; if (-not $Person.HasExited) { Stop-Process $Person -Force }
Stop-Process $Server
Check 'every file is there and unchanged' (Same)
if (Test-Path "$App\unins000.exe") { Uninstall | Out-Null }
}
if ($script:Failed -and (Test-Path "$Out\pages.txt")) { Get-Content "$Out\pages.txt" -Tail 25 | ForEach-Object { Write-Host "  | $_" } }
if ($script:Failed) { Write-Host "$($script:Failed) checks failed."; exit 1 }
Write-Host 'All checks passed.'
