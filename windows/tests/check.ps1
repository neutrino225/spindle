# Installs and runs the real app on a real Windows desktop, takes pictures and measures it. It covers and restarts the desktop
# and changes settings, so it is for a spare or build machine:  check.ps1 -Setup build\Spindle-Setup.exe -Tools build\win -Art site\art -Out shots
param([string]$Setup, [string]$Tools, [string]$Art, [string]$Out)
$ErrorActionPreference = 'Stop'; New-Item -ItemType Directory -Force $Out | Out-Null
$Setup, $Tools, $Art, $Out = $Setup, $Tools, $Art, $Out | ForEach-Object { (Resolve-Path $_).Path }
$log = "$Out\app.log"; $env:SPINDLE_LOG = $log; $script:failed = 0; $probe = "$Tools\probe.exe"; $player = $null
$home_ = "$env:LOCALAPPDATA\Programs\Spindle"; $entry = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Spindle'; $link = "$env:APPDATA\Microsoft\Windows\Start Menu\Programs\Spindle.lnk"
function Expect($what, [scriptblock]$is, $seconds = 15) {
    $end = (Get-Date).AddSeconds($seconds); while (-not (& $is) -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 200 }
    if (& $is) { "ok      $what" } else { "FAILED  $what"; $script:failed++ }
}
function Lines { if (Test-Path $log) { @(Get-Content $log).Count } else { 0 } }
function Logged($text, $after = 0) { (Test-Path $log) -and [bool](Get-Content $log | Select-Object -Skip $after | Select-String -SimpleMatch $text) }
function Shot($name) { & $probe screen "$Out\$name.png"; if ($LASTEXITCODE) { "FAILED  picture $name"; $script:failed++ } }
function Send($class, $message, $w = 0, $l = 0) { & $probe send $class $message $w $l; if ($LASTEXITCODE) { "FAILED  no window $class"; $script:failed++ } }
function Running { [bool](Get-Process Spindle -ErrorAction SilentlyContinue) }
function Compositor { Get-Process dwm -ErrorAction SilentlyContinue }
function Measure-App($what, $seconds = 15) {
    $p = Get-Process Spindle; $a = $p.TotalProcessorTime.TotalSeconds; $b = (Compositor | Measure-Object CPU -Sum).Sum; Start-Sleep $seconds; $p.Refresh()
    $x = ($p.TotalProcessorTime.TotalSeconds - $a) / $seconds * 100; $y = ((Compositor | Measure-Object CPU -Sum).Sum - $b) / $seconds * 100
    "{0,-18} Spindle {1:n2}% of a core, {2:n1} MB in memory, {3:n1} MB asked for; Windows' compositor {4:n1}% of a core, {5:n0} MB" -f $what, $x, ($p.WorkingSet64 / 1MB), ($p.PrivateMemorySize64 / 1MB), $y, ((Compositor | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB)
}
function Tell($line) { $player.StandardInput.WriteLine($line); $r = $player.StandardOutput.ReadLine(); if ($r -ne 'ok') { "FAILED  player: $r"; $script:failed++ } }

if (Get-Command Set-DisplayResolution -ErrorAction SilentlyContinue) { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null }
& $probe motion; & $probe theme light; (New-Object -ComObject Shell.Application).MinimizeAll(); Start-Sleep 2
"Windows $([Environment]::OSVersion.Version), graphics: $((Get-CimInstance Win32_VideoController).Name -join ', '), compositor $([int]((Compositor | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB)) MB before Spindle"
try {
    '--- installing'
    Start-Process $Setup; Expect 'the installer opens' { [bool](Get-Process Spindle-Setup -ErrorAction SilentlyContinue).MainWindowHandle } 20; Start-Sleep 2; Shot 'setup-1-light'
    & $probe theme dark; Start-Sleep 2; Shot 'setup-2-dark'
    Send button 0xF5; Start-Sleep -Milliseconds 350; Shot 'setup-3-working'
    Expect 'the app is installed and opens by itself' { Running } 60; Expect 'the room is on the desktop' { Logged 'shown at' } 40; Start-Sleep 2; Shot 'setup-4-done'
    Expect 'it is listed in Settings and the Start menu' { (Test-Path $entry) -and (Test-Path $link) } 2
    Send button 0xF5; Expect 'the installer closes' { -not (Get-Process Spindle-Setup -ErrorAction SilentlyContinue) }

    '--- playing'
    $i = [Diagnostics.ProcessStartInfo]::new("$Tools\Spotify.exe"); $i.UseShellExecute = $false; $i.RedirectStandardInput = $true; $i.RedirectStandardOutput = $true; $player = [Diagnostics.Process]::Start($i)
    Expect 'Windows reports the players' { Logged 'media sessions: ready' }; & $probe tree | Select-String 'Progman|DefView|SpindleDesktop|WorkerW 0,0 1920'; Shot '1-quiet'; Measure-App 'nothing playing'
    Tell "play Harlem|Bill Withers|$Art\0.jpg"; Expect 'the song arrives' { Logged 'music: Harlem, playing' }; Expect 'the cover arrives' { Logged 'cover for Harlem' }; Expect 'the arm goes down step by step' { Logged 'arm down in 12 pictures' }; Expect 'the record turns' { Logged 'record turning' }
    Start-Sleep 3; Shot '2-playing'; Start-Sleep -Milliseconds 300; Shot '3-playing-later'; Measure-App 'playing'
    Send Spindle 0x8002 0 0x400; Start-Sleep 2; Shot '4-menu-dark'; & $probe theme light; Start-Sleep 2; Shot '4-menu-light'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1
    $n = Lines; Tell "play Another Song|Somebody|$Art\1.jpg"; Expect 'the next cover arrives' { Logged 'cover for Another Song' $n }; Start-Sleep 2; Shot '5-next-song'
    $n = Lines; Start-Process notepad -WindowStyle Maximized; Expect 'it rests behind a full window' { Logged 'record stopping' $n }; Shot '6-covered'; Measure-App 'covered' 10
    $n = Lines; Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force; Expect 'it turns again when uncovered' { Logged 'record turning' $n }
    $n = Lines; Tell 'pause'; Expect 'the arm lifts on pause' { Logged 'arm up in 12 pictures' $n }; Expect 'the record stops' { Logged 'record stopping' $n }; Start-Sleep 3; Shot '7-paused'
    $n = Lines; Stop-Process -Name explorer -Force; Start-Sleep 3; if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer }
    Expect 'it comes back after the desktop restarts' { Logged 'shown at' $n } 60; Start-Sleep 3; Shot '8-after-restart'

    '--- updating and removing'
    $n = Lines; $was = (Get-Process Spindle).Id; Set-Content "$home_\keep.txt" 'not ours'; $u = Start-Process $Setup '/S' -PassThru; $null = $u.Handle; $null = $u.WaitForExit(60000); Expect 'an update asks the open app to quit and succeeds' { $u.HasExited -and $u.ExitCode -eq 0 -and -not (Get-Process -Id $was -ErrorAction SilentlyContinue) }
    Expect 'the updated app opens again by itself' { Logged 'shown at' $n } 40
    $c = (Get-ItemProperty $entry).UninstallString; $exe, $rest = $c -split '" ', 2; Start-Process $exe.Trim('"') $rest; Start-Sleep 3; Shot 'setup-5-remove'; Send button 0xF5
    Expect 'the app closes' { -not (Running) }; Expect 'nothing of ours is left' { -not (Test-Path "$home_\Spindle.exe") -and -not (Test-Path "$home_\Scenes") -and -not (Test-Path "$home_\Uninstall.exe") -and -not (Test-Path $entry) -and -not (Test-Path $link) -and -not (Test-Path 'HKCU:\Software\Spindle') -and -not (Test-Path "$env:LOCALAPPDATA\Spindle") }
    Expect "someone else's file is kept" { Test-Path "$home_\keep.txt" } 1; Start-Sleep 1; Shot 'setup-6-removed'; Send button 0xF5
} finally {
    Get-WinEvent -FilterHashtable @{LogName='Application'; ProviderName='Application Error'} -MaxEvents 5 -ErrorAction SilentlyContinue | Where-Object Message -match 'Spindle' | ForEach-Object { $script:failed++; "FAILED  crash: $($_.Message)" }
    '--- log'; Get-Content $log -ErrorAction SilentlyContinue
    if ($player -and -not $player.HasExited) { $player.StandardInput.WriteLine('quit'); Start-Sleep 1; if (-not $player.HasExited) { $player.Kill() } }
}
if ($failed) { "$failed checks failed"; exit 1 }; 'Every check passed'
