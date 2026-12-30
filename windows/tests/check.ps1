# Runs the real app on a real Windows desktop, takes pictures and measures it. It covers and restarts the desktop,
# so it is for a spare or build machine:  check.ps1 -App build\Spindle -Tools build\win -Art site\art -Out shots
param([string]$App, [string]$Tools, [string]$Art, [string]$Out)
$ErrorActionPreference = 'Stop'; New-Item -ItemType Directory -Force $Out | Out-Null
$App, $Tools, $Art, $Out = $App, $Tools, $Art, $Out | ForEach-Object { (Resolve-Path $_).Path }
$log = "$Out\app.log"; $env:SPINDLE_LOG = $log; $script:failed = 0
Add-Type -Namespace W -Name U -MemberDefinition @'
[DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowW(string c, string t);
[DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
'@
function Expect($what, [scriptblock]$is, $seconds = 15) {
    $end = (Get-Date).AddSeconds($seconds); while (-not (& $is) -and (Get-Date) -lt $end) { Start-Sleep -Milliseconds 300 }
    if (& $is) { "ok      $what" } else { "FAILED  $what"; $script:failed++ }
}
function Lines { if (Test-Path $log) { @(Get-Content $log).Count } else { 0 } }
function Logged($text, $after = 0) { (Test-Path $log) -and [bool](Get-Content $log | Select-Object -Skip $after | Select-String -SimpleMatch $text) }
function Shot($name) { & "$Tools\probe.exe" screen "$Out\$name.png"; if ($LASTEXITCODE) { "FAILED  picture $name"; $script:failed++ } }
function Measure-App($what, $seconds = 20) {
    $p = Get-Process Spindle; $d = Get-Process dwm -ErrorAction SilentlyContinue; $a = $p.TotalProcessorTime.TotalSeconds; $b = ($d | Measure-Object CPU -Sum).Sum; Start-Sleep $seconds; $p.Refresh()
    $x = ($p.TotalProcessorTime.TotalSeconds - $a) / $seconds * 100; $y = ((Get-Process dwm -ErrorAction SilentlyContinue | Measure-Object CPU -Sum).Sum - $b) / $seconds * 100
    $own = (Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "Name='Spindle'").WorkingSetPrivate / 1MB
    "{0,-24} Spindle {1:n2}% of a core, {2:n1} MB own memory, {3:n1} MB in all, {4:n1} MB committed; Windows' compositor {5:n1}% of a core" -f $what, $x, $own, ($p.WorkingSet64 / 1MB), ($p.PrivateMemorySize64 / 1MB), $y
}
function Tell($line) { $player.StandardInput.WriteLine($line); "player: $($player.StandardOutput.ReadLine())" }

if (Get-Command Set-DisplayResolution -ErrorAction SilentlyContinue) { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null }
(New-Object -ComObject Shell.Application).MinimizeAll(); Start-Sleep 2
"Windows $([Environment]::OSVersion.Version), graphics: $((Get-CimInstance Win32_VideoController).Name -join ', ')"
& "$Tools\probe.exe" tree | Tee-Object "$Out\desktop-before.txt"; Shot '0-before'
$i = [Diagnostics.ProcessStartInfo]::new("$Tools\Spotify.exe"); $i.UseShellExecute = $false; $i.RedirectStandardInput = $true; $i.RedirectStandardOutput = $true; $player = [Diagnostics.Process]::Start($i)
$spindle = Start-Process "$App\Spindle.exe" -PassThru
try {
    Expect 'the room is on the desktop' { Logged 'shown at' } 40; Expect 'Windows reports the players' { Logged 'media sessions: ready' }
    & "$Tools\probe.exe" tree | Tee-Object "$Out\desktop.txt"; Start-Sleep 2; Shot '1-quiet'; Measure-App 'nothing playing'
    Tell "play Harlem|Bill Withers|$Art\0.jpg"; Expect 'the song arrives' { Logged 'music: Harlem, playing' }; Expect 'the cover arrives' { Logged 'cover for Harlem' }; Expect 'the arm goes down' { Logged 'arm down' }; Expect 'the record turns' { Logged 'record turning' }
    Start-Sleep 3; Shot '2-playing'; Start-Sleep 1; Shot '3-playing-later'; Measure-App 'playing'
    [void][W.U]::PostMessageW([W.U]::FindWindowW('Spindle', $null), 0x8002, [IntPtr]0, [IntPtr]0x400); Start-Sleep 2; Shot '4-menu'
    [void][W.U]::PostMessageW([W.U]::FindWindowW('SpindleMenu', $null), 0x0100, [IntPtr]0x1B, [IntPtr]0); Start-Sleep 1
    $n = Lines; Tell "play Kind of Blue|Miles Davis|$Art\1.jpg"; Expect 'the next cover arrives' { Logged 'cover for Kind of Blue' $n }; Start-Sleep 2; Shot '5-next-song'
    $n = Lines; $note = Start-Process notepad -WindowStyle Maximized -PassThru; Expect 'it rests behind a full window' { Logged 'record stopping' $n }; Shot '6-covered'; Measure-App 'covered' 10
    $n = Lines; Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force; Expect 'it turns again when uncovered' { Logged 'record turning' $n }
    $n = Lines; Tell 'pause'; Expect 'the arm lifts on pause' { Logged 'arm up' $n }; Start-Sleep 3; Shot '7-paused'
    $n = Lines; Stop-Process -Name explorer -Force; Start-Sleep 3; if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer }
    Expect 'it comes back after the desktop restarts' { Logged 'shown at' $n } 60; Start-Sleep 3; Shot '8-after-restart'; & "$Tools\probe.exe" tree
    Expect 'it is still open' { -not $spindle.HasExited } 1
} finally {
    if ($spindle.HasExited) { "FAILED  it closed by itself: $($spindle.ExitCode)"; $script:failed++ }
    Get-WinEvent -FilterHashtable @{LogName='Application'; ProviderName='Application Error'} -MaxEvents 5 -ErrorAction SilentlyContinue | Where-Object Message -match 'Spindle' | ForEach-Object Message
    Get-Content $log -ErrorAction SilentlyContinue
    if (-not $spindle.HasExited) { [void][W.U]::PostMessageW([W.U]::FindWindowW('Spindle', $null), 0x0010, [IntPtr]0, [IntPtr]0) }
    Expect 'it quits when asked' { $spindle.HasExited }; $player.StandardInput.WriteLine('quit'); Start-Sleep 1; Shot '9-after-quit'; if (-not $player.HasExited) { $player.Kill() }; if (-not $spindle.HasExited) { $spindle.Kill() }
}
if ($failed) { "$failed checks failed"; exit 1 }; 'Every check passed'
