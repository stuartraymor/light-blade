# Run from any directory. Record the same route before and after changing a build.
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [ValidateSet('Benchmark','Traffic','Populated','Deliveries','Lighting','Moor','GPU','Craft','Wildlife','Bounty','Escort','Survey','Antler','Lanterns','Crossroads','Spider','Recovery','Deepwood','Lairs','Daylight','Ground','Weather','Dread')][string]$RouteName='Benchmark',
    [int]$WildlifeSeed=41239,
    [ValidateRange(0,10000000)][int]$PatrolSeed=0
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$engine = & "$root/tools/Find-Engine.ps1"
$game = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
$report = Join-Path $root "Saved\FieldRuns\$Label"
if (Get-Process -Name 'UnrealEditor*','LightBlade*' -ErrorAction SilentlyContinue) {
    throw 'An editor or game is open. The benchmark did not start.'
}
if (!(Test-Path "$root\Binaries\Win64\UnrealEditor-LightBlade.dll")) { throw 'Run build-unreal.bat first.' }
if (Test-Path -LiteralPath $report) { throw "Choose another label to preserve $report" }
$detail = (Select-String -Path "$root\native-detail.bat" -Pattern '^set "DETAIL=(.+)"').Matches.Groups[1].Value
if ($detail -notmatch 'r.ScreenPercentage 100') { throw 'Expected native rendering settings.' }
New-Item -ItemType Directory -Path $report | Out-Null
$test = New-Item -ItemType Directory -Path "$root\Saved\Test" -Force
$python = Join-Path $engine 'Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
if ($RouteName -eq 'Deliveries') {
    $route = (& $python -B "$PSScriptRoot\check_deliveries.py" --route) -join "`n"
    if ($LASTEXITCODE -or !$route.EndsWith(' quit')) { throw 'Failed to generate courier route.' }
} else {
    $file = switch ($RouteName) {
        'Traffic' { 'field-traffic.txt' }
        'Lighting' { 'field-lighting.txt' }
        'Moor' { 'field-moor.txt' }
        'GPU' { 'field-gpu.txt' }
        'Craft' { 'field-craft.txt' }
        'Wildlife' { 'field-wildlife.txt' }
        'Bounty' { 'field-bounty.txt' }
        'Escort' { 'field-escort.txt' }
        'Survey' { 'field-survey.txt' }
        'Antler' { 'field-antler.txt' }
        'Lanterns' { 'field-lanterns.txt' }
        'Crossroads' { 'field-crossroads.txt' }
        'Spider' { 'field-spider.txt' }
        'Recovery' { 'field-recovery.txt' }
        'Deepwood' { 'field-deepwood.txt' }
        'Lairs' { 'field-lairs.txt' }
        'Daylight' { 'field-daylight.txt' }
        'Ground' { 'field-ground.txt' }
        'Weather' { 'field-weather.txt' }
        'Dread' { 'field-dread.txt' }
        default { 'field-perf.txt' }
    }
    $route = Get-Content -LiteralPath "$PSScriptRoot\$file" -Raw
}
$script = "field-$Label.txt"
$route.Replace('shot Perf', "shot ${Label}Perf") | Set-Content -LiteralPath (Join-Path $test.FullName $script) -Encoding ASCII
$art = (Select-String -Path "$root\tools\field-art.bat" -Pattern '^set "FIELD_ART=(.+)"').Matches.Groups[1].Value -split ' '
if ($art -notcontains '-VanguardVI') { throw 'Missing gameplay roster.' }
$flags = @('-game','-FastFrontier','-FrontierTest','-FreshFrontierTest','-HordeTest') + $art + @(
    '-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-unattended','-NoSplash','-NoSound')
$log = Join-Path $report 'field.log'
if ($RouteName -in 'Traffic','Moor','Craft','Wildlife','Bounty','Escort','Survey','Antler','Lanterns','Crossroads','Spider','Deepwood','Lairs','Daylight','Ground','Weather','Dread') { $flags += '-StartTraveller' }
if ($RouteName -eq 'GPU') {
    $detail += ',r.ProfileGPU.ShowUI 0,r.ProfileGPU.ThresholdPercent 1,r.ProfileGPU.UnicodeOutput 0'
}
if ($RouteName -ne 'Benchmark') {
    $flags += @('-PatrolTest',"-WildlifeSeed=$WildlifeSeed",'-WildlifeTrace',"-PatrolSeed=$PatrolSeed")
}
$arguments = @("`"$root\LightBlade.uproject`"", '/Game/LightBlade/World/Frontier') + $flags +
    @("-ExecCmds=`"$detail,t.MaxFPS 60,DBScript $script`"", "-abslog=`"$log`"")
$run = Start-Process -FilePath $game -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -PassThru
$run.WaitForExit()
$frames = Select-String -Path $log -Pattern 'DBScript: .*average .* frames a second'
$frames.Line
$expected = switch ($RouteName) {
    'Traffic' { 2 }
    'Lighting' { 4 }
    'Moor' { 2 }
    'Antler' { 1 }
    'Deepwood' { 6 }
    'Daylight' { 5 }
    'Benchmark' { 5 }
    'Populated' { 5 }
    default { 0 }
}
if ($run.ExitCode -or $frames.Count -ne $expected -or (Select-String -Path $log -Pattern 'FAIL:|Error:|Ensure condition failed')) {
    throw "Incomplete run. Inspect $log"
}
foreach ($capture in [regex]::Matches($route,'shot Perf(\w+)')) {
    $scene = $capture.Groups[1].Value
    # These uniquely prefixed captures belong to this run. Keep a single full-resolution copy.
    Move-Item -LiteralPath "$test\${Label}Perf$scene.png" -Destination "$report\$scene.png"
}
if ($RouteName -eq 'Recovery') {
    foreach ($needle in 'verified returning patrol, repeat exit and fresh watch rewards','verified night lighting') {
        if (!(Select-String -LiteralPath $log -SimpleMatch $needle -Quiet)) { throw "Missing $needle in $log" }
    }
} elseif ($RouteName -eq 'Lairs') {
    # Every outing rolls once. Each hollow must be empty on some and lived in on others.
    $rolls = Select-String -Path $log -Pattern 'LairState night=(\d) outing=(\d+) lair=(\d) chosen=(\d) monsters=(\d+)'
    $lairs = $rolls | ForEach-Object { $g=$_.Matches[0].Groups; [pscustomobject]@{Outing=[int]$g[2].Value;Lair=[int]$g[3].Value;Chosen=[int]$g[4].Value;Monsters=[int]$g[5].Value} }
    $outings = @($lairs | Group-Object Outing)
    if ($outings.Count -ne 8 -or $lairs.Count -ne 56) { throw "Expected one roll per lair in eight outings. Inspect $log" }
    if ($lairs | Where-Object { ($_.Monsters -gt 0) -ne ($_.Chosen -eq 1) }) { throw "An occupied lair is empty or an empty one is not. Inspect $log" }
    foreach ($group in $outings) { '{0}: {1}' -f $group.Name, (($group.Group | Sort-Object Lair | ForEach-Object Monsters) -join ' ') }
    $mixed = @($lairs | Group-Object Lair | Where-Object { @($_.Group.Chosen | Select-Object -Unique).Count -eq 2 }).Count
    if ($mixed -lt 5) { throw "Only $mixed lairs changed between outings. Inspect $log" }
    if (!(Select-String -LiteralPath $log -SimpleMatch 'engaged ' -Quiet)) { throw "The lair fight did not start. Inspect $log" }
    Write-Output "$mixed of 7 lairs were empty on some outings and occupied on others."
} elseif ($RouteName -eq 'Spider') {
    foreach ($needle in 'SpiderVI: Webspinner Orb, 4 clips','verified night lighting','portrait 14 216 92 68 spider') {
        if (!(Select-String -LiteralPath $log -SimpleMatch $needle -Quiet)) { throw "Missing $needle in $log" }
    }
} elseif ($RouteName -eq 'Crossroads') {
    $talks = Select-String -Path $log -Pattern 'Village conversation (\w+) /' |
        ForEach-Object { $_.Matches[0].Groups[1].Value }
    if (($talks -join ',') -ne 'Edric,Cal') { throw "Unexpected market contacts in $log" }
    foreach ($needle in 'talking distance Mina / Baker','talking distance Orren / Guild clerk','verified night lighting','WolfVI: enamel across 3 LODs starting at 1') {
        if (!(Select-String -LiteralPath $log -SimpleMatch $needle -Quiet)) { throw "Missing $needle in $log" }
    }
} elseif ($RouteName -eq 'Lanterns') {
    $cycle = Select-String -Path $log -Pattern 'PatrolPopulation night=(\d)' |
        ForEach-Object { $_.Matches[0].Groups[1].Value }
    $arrivals = Select-String -Path $log -Pattern 'Frontier arrived Hollowpine Road'
    if (($cycle -join '') -ne '010' -or $arrivals.Count -ne 3) { throw "Incomplete day and night cycle in $log" }
    Write-Output 'Visited Hollowpine in daylight, at night and again after sunrise.'
} elseif ($RouteName -eq 'Deliveries') {
    & $python -B "$PSScriptRoot\check_deliveries.py" $log
    if ($LASTEXITCODE) { throw "Failed courier check. Inspect $log" }
} elseif ($RouteName -eq 'Survey') {
    & $python -B "$PSScriptRoot\check_survey.py" $log
    if ($LASTEXITCODE) { throw "Failed survey check. Inspect $log" }
} elseif ($RouteName -eq 'Escort') {
    & $python -B "$PSScriptRoot\check_escort.py" $log
    if ($LASTEXITCODE) { throw "Failed escort check. Inspect $log" }
} elseif ($RouteName -eq 'Bounty') {
    & $python -B "$PSScriptRoot\check_bounties.py" $log
    if ($LASTEXITCODE) { throw "Failed bounty check. Inspect $log" }
} elseif ($RouteName -eq 'Wildlife') {
    & $python -B "$PSScriptRoot\check_wildlife.py" --flight $log
    if ($LASTEXITCODE) { throw "Failed animal check. Inspect $log" }
} elseif ($RouteName -eq 'Craft') {
    & $python -B "$PSScriptRoot\check_craft.py" $log
    if ($LASTEXITCODE) { throw "Failed workshop check. Inspect $log" }
} elseif ($RouteName -eq 'GPU') {
    & $python -B "$PSScriptRoot\check_gpu.py" $log
    if ($LASTEXITCODE) { throw "Incomplete GPU profile. Inspect $log" }
} elseif ($RouteName -eq 'Moor') {
    & $python -B "$PSScriptRoot\check_moor.py" $log
    if ($LASTEXITCODE) { throw "Failed Blackthorn encounter. Inspect $log" }
} elseif ($RouteName -eq 'Traffic') {
    foreach ($check in 'traffic','wildlife','patrols') {
        & $python -B "$PSScriptRoot\check_$check.py" $log
        if ($LASTEXITCODE) { throw "Failed $check check. Inspect $log" }
    }
}
