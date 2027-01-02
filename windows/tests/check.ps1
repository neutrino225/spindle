# Installs and runs the real app on a real Windows desktop, takes pictures and measures it. It covers and restarts the desktop
# and changes settings, so it is for a spare or build machine:  check.ps1 -Setup build\Spindle-Setup.exe -Tools build\win -Art site\art -Out shots
param([string]$Setup, [string]$Tools, [string]$Art, [string]$Out)
$ErrorActionPreference = 'Stop'; New-Item -ItemType Directory -Force $Out | Out-Null
$Setup, $Tools, $Art, $Out = $Setup, $Tools, $Art, $Out | ForEach-Object { (Resolve-Path $_).Path }
$log = "$Out\app.log"; $env:SPINDLE_LOG = $log; $script:failed = 0; $probe = "$Tools\probe.exe"; $player = $null; $library = $null; $asked = "$Out\library.log"; $env:SPINDLE_LYRICS_PORT = 8931; $env:SPINDLE_UPDATES_PORT = 8932; $github = $null; $looks = "$Out\releases.log"; $latest = "$Out\latest.txt"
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
function Asked($text) { if (Test-Path $asked) { @(Get-Content $asked | Select-String -SimpleMatch $text).Count } else { 0 } }
function Song($title, $cover, $at, $end = 200) { Tell "play $title|Nobody|$Art\$cover.jpg"; Tell "at $at $end" }
function Pick($key) { Send Spindle 0x8002 0 0x400; Start-Sleep 1; Send SpindleMenu 0x100 $key; Start-Sleep 1; Send SpindleMenu 0x100 0x1B; Start-Sleep 1 }
function Looks { if (Test-Path $looks) { @(Get-Content $looks | Select-String -SimpleMatch 'GET').Count } else { 0 } }
function Lyrics-Menu($picture) { Menu-Up 8 $picture }
function Click-Needle($room, $arm, $want = 0) { & $probe needle $room $arm; $r = $LASTEXITCODE; Expect "the arm in $room, $arm, $(if ($want) { 'cannot be clicked through a window' } else { 'takes the click' })" { $r -eq $want } 0 }
function Menu-Open { & $probe send SpindleMenu 0 0 0; $LASTEXITCODE -eq 0 }
function Menu-Up($steps, $picture, [switch]$Stay) {       # opens the menu, goes up so many rows from the end, presses that one and closes the menu if it is still open
    Send Spindle 0x8002 0 0x400; Start-Sleep 1; foreach ($i in 1..$steps) { Send SpindleMenu 0x100 0x26; Start-Sleep -Milliseconds 150 }; if ($picture) { Shot $picture }; Send SpindleMenu 0x100 0x0D; Start-Sleep 1
    if (-not $Stay -and (Menu-Open)) { Send SpindleMenu 0x100 0x1B; Start-Sleep 1 }
}
function Tell($line) { $player.StandardInput.WriteLine($line); $r = $player.StandardOutput.ReadLine(); if ($r -ne 'ok') { "FAILED  player: $r"; $script:failed++ } }

if (Get-Command Set-DisplayResolution -ErrorAction SilentlyContinue) { Set-DisplayResolution -Width 1920 -Height 1080 -Force | Out-Null }
& $probe motion; & $probe theme light; (New-Object -ComObject Shell.Application).MinimizeAll(); Start-Sleep 2
"Windows $([Environment]::OSVersion.Version), graphics: $((Get-CimInstance Win32_VideoController).Name -join ', '), compositor $([int]((Compositor | Measure-Object PrivateMemorySize64 -Sum).Sum / 1MB)) MB before Spindle"
try {
    Set-Content $latest '1.0.0'; $github = Start-Process powershell "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\releases.ps1`" -Port 8932 -Log `"$looks`" -Latest `"$latest`" -Setup `"$Setup`"" -WindowStyle Hidden -PassThru; Expect 'the stand-in for GitHub is ready' { (Test-Path $looks) -and (Get-Content $looks) -contains 'ready' }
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

    Expect 'it has looked for a newer version once' { (Logged 'looked for a newer version: 200') -and (Looks) -eq 1 } 2; Expect 'telling GitHub nothing' { [bool](Get-Content $looks | Where-Object { $_ -match '^GET /repos/neutrino225/spindle/releases/latest HTTP/1.1 \| ' -and $_ -match 'User-Agent: Spindle( \||$)' -and $_ -notmatch 'Cookie|Authorization|Referer|Language' }) } 1
    Expect 'and an older one is not offered' { -not (Logged 'newer version: 1') } 0

    '--- lyrics'
    $library = Start-Process powershell "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\library.ps1`" -Port 8931 -Log `"$asked`"" -WindowStyle Hidden -PassThru; Expect 'the stand-in library is ready' { Asked 'ready' }
    Song 'Paper Lanterns' 2 0; Start-Sleep 4; Expect 'nothing is asked or shown while lyrics are off' { (Asked 'GET') -eq 0 -and -not (Logged 'lyrics looked up') } 1; Measure-App 'lyrics off'
    Tell 'at 0 200'; $n = Lines; Lyrics-Menu '9-menu-lyrics'; Expect 'a song is looked up once lyrics are on' { Logged 'lyrics looked up: found' $n }; Expect 'its words appear' { Logged 'showing a line' $n }
    Expect 'only the title, artist and length are sent' { (Asked 'GET /api/get?track_name=Paper%20Lanterns&artist_name=Nobody&duration=200 HTTP') -eq 1 -and (Asked 'GET') -eq 1 -and (Asked 'DesktopLyrics/1.0') -eq 1 -and (Asked 'Cookie') -eq 0 } 2
    foreach ($r in @(@(0x31, 'gold'), @(0x32, 'rain'), @(0x33, 'dusk'))) { Pick $r[0]; $n = Lines; Tell 'at 3 200'; Start-Sleep 3; Shot "lyrics-$($r[1])" }
    Pick 0x32; Tell 'at 1 200'; $n = Lines; Start-Sleep -Milliseconds 1100; Shot 'lyrics-fading'; Tell 'at 21 200'; Start-Sleep 2; Shot 'lyrics-nobody-singing'; Expect 'the glass waits between lines' { Logged 'lyrics waiting' $n }
    Tell 'at 57 200'; Start-Sleep 1; $n = Lines; Expect 'the last line comes when it is due and not before' { -not (Logged 'showing a line' $n) } 0; Expect 'and moving along the song is followed' { Logged 'showing a line' $n } 4
    Tell 'at 0 200'; Measure-App 'lyrics on, four lines' 26
    $n = Lines; Tell 'pause'; Start-Sleep 15; Expect 'nothing changes while paused' { -not (Logged 'lyrics' $n) } 0; Tell 'resume'
    $n = Lines; Song 'Unknown Song' 3 0; Expect 'a song without words is looked for' { Logged 'lyrics looked up: not there' $n }; Expect 'and the words are put away' { Logged 'lyrics none' $n } 2; Lyrics-Menu '10-menu-no-lyrics'; Lyrics-Menu
    $n = Lines; Tell "play Tin Roof|Nobody|$Art\1.jpg"; Start-Sleep 3; Expect 'without a position nothing is shown' { -not (Logged 'showing a line' $n) } 0; Tell 'at 13 200'; Expect 'and it starts once the player says' { Logged 'showing a line' $n }
    1..24 | ForEach-Object { Set-Content "$([Environment]::GetFolderPath('Desktop'))\Spindle test $_.txt" '' }; Start-Sleep 3; & $probe icons; Pick 0x31; $n = Lines; Song 'Paper Lanterns' 2 3 190; Expect 'words come even if the position is told before the name' { Logged 'showing a line' $n } 6; Expect 'and keep clear of the icons' { Logged 'clear of 2' $n } 3; Start-Sleep 2; Shot 'lyrics-beside-icons'; Remove-Item "$([Environment]::GetFolderPath('Desktop'))\Spindle test *.txt"
    $n = Lines; Start-Process notepad -WindowStyle Maximized; Start-Sleep 3; $n = Lines; Tell 'at 11 200'; Start-Sleep 3; Expect 'nothing changes out of sight' { -not (Logged 'showing a line' $n) } 0; Measure-App 'lyrics on, covered' 10; Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force; Expect 'the words are right again when uncovered' { Logged 'showing a line' $n }
    $n = Lines; Lyrics-Menu; Expect 'switching off takes them away' { Logged 'lyrics none' $n }; $k = Asked 'GET'; Song 'Another Unknown' 3 0; Start-Sleep 3; Expect 'and nothing is asked any more' { (Asked 'GET') -eq $k } 1; Pick 0x31

    $n = Lines; Start-Process notepad -WindowStyle Maximized; Expect 'it rests behind a full window' { Logged 'record stopping' $n }; Shot '6-covered'; Measure-App 'covered' 10
    $n = Lines; Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force; Expect 'it turns again when uncovered' { Logged 'record turning' $n }
    $n = Lines; Tell 'pause'; Expect 'the arm lifts on pause' { Logged 'arm up in 12 pictures' $n }; Expect 'the record stops' { Logged 'record stopping' $n }; Start-Sleep 3; Shot '7-paused'
    $n = Lines; Stop-Process -Name explorer -Force; Start-Sleep 3; if (-not (Get-Process explorer -ErrorAction SilentlyContinue)) { Start-Process explorer }
    Expect 'it comes back after the desktop restarts' { Logged 'shown at' $n } 60; Start-Sleep 3; Shot '8-after-restart'

    '--- the needle'
    Measure-App 'paused'; Expect 'nobody has touched its sound' { $null -eq (Get-ItemProperty 'HKCU:\Software\Spindle').NeedleSound } 0
    Menu-Up 7 'needle-menu' -Stay; Expect 'its sound was on, so a click switches it off' { (Get-ItemProperty 'HKCU:\Software\Spindle').NeedleSound -eq '0' } 3; Expect 'and the menu stays open' { Menu-Open } 0; Shot 'needle-menu-off'; Send SpindleMenu 0x100 0x0D; Expect 'a second click switches it on again' { (Get-ItemProperty 'HKCU:\Software\Spindle').NeedleSound -eq '1' } 3
    Send SpindleMenu 0x100 0x28; Send SpindleMenu 0x100 0x0D; Expect 'another switch works in the same menu' { (Get-ItemProperty 'HKCU:\Software\Spindle').ShowVisualizer -eq '1' } 3; Start-Sleep 1; Shot 'needle-menu-bars'; Send SpindleMenu 0x100 0x0D; Expect 'and back' { (Get-ItemProperty 'HKCU:\Software\Spindle').ShowVisualizer -eq '0' } 3; Expect 'and it is still open' { Menu-Open } 0; Send SpindleMenu 0x100 0x1B; Start-Sleep 1
    foreach ($r in @(@(0x31, 'gold'), @(0x32, 'rain'), @(0x33, 'dusk'))) {
        Pick $r[0]; Start-Sleep 3; $n = Lines; Click-Needle $r[1] 'up'; Expect 'the arm goes down' { Logged 'arm down' $n }; Expect 'the needle lands' { Logged 'needle: landing' $n } 3; Expect 'then the music starts' { Logged ', playing' $n } 5; Start-Sleep 1; Shot "needle-$($r[1])"
        $n = Lines; Click-Needle $r[1] 'down'; Expect 'the arm lifts' { Logged 'arm up' $n } 3; Expect 'and the music stops' { Logged ', paused' $n } 5; Start-Sleep 2
    }
    $n = Lines; Tell 'resume'; Expect 'the needle is heard when the player starts by itself' { Logged 'needle: landing' $n } 5; Start-Sleep 2; Measure-App 'playing, needle on'; Expect 'the player was never ignored' { -not (Logged 'did not listen') } 0
    Start-Process notepad -WindowStyle Maximized; Start-Sleep 3; $n = Lines; Click-Needle 'dusk' 'down' 2; Start-Sleep 1; Expect 'and nothing happens' { -not (Logged 'needle:' $n) } 0; Get-Process notepad -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 1; Tell 'pause'; Start-Sleep 2; Pick 0x31

    '--- records people send'
    $r = Get-ItemProperty 'HKCU:\Software\Classes\spindle\shell\open\command' -ErrorAction SilentlyContinue; Expect 'links to records open Spindle' { $r.'(default)' -eq "`"$home_\Spindle.exe`" `"%1`"" } 0; $shelf = "$env:LOCALAPPDATA\Spindle\records.txt"
    Pick 0x33; Tell "play Harlem|Bill Withers|$Art\0.jpg"; Start-Sleep 3; Measure-App 'no notes'; $n = Lines; Start-Process 'spindle://record?t=Harlem%20(Remastered)&a=Bill%20Withers&n=This%20one%20always%20makes%20me%20think%20of%20you.&b=Maya'
    Expect 'a record arrives' { Logged 'a record came' $n }; Expect 'its note lands' { Logged 'a note lands' $n } 8; Expect 'the song goes on' { -not (Logged 'opened a record' $n) } 0; Start-Sleep 3; Shot 'note-1'; Measure-App 'a note on the sleeve'
    & $probe pile | Out-Null; $c = $LASTEXITCODE; Expect 'one note takes no clicks' { $c -eq 3 } 0
    $n = Lines; Start-Process 'spindle://record?t=Harlem&a=Bill%20Withers&n=Play%20it%20loud%21&b=Sam'; Expect 'a second note goes on top' { Logged 'a note is on the sleeve, 1 under it' $n } 8; Start-Sleep 3; Shot 'note-2'
    $n = Lines; & $probe pile | Out-Null; $c = $LASTEXITCODE; Expect 'a click shows the next one' { $c -eq 0 -and (Logged 'the next note' $n) } 3; Start-Sleep 2; Shot 'note-3'
    $n = Lines; Start-Process 'spindle://record?t=Another%20Song&a=Somebody&n=For%20later&b=Maya'; Expect 'a different song waits' { Logged 'records: 3 kept, 1 new' $n } 8; Start-Sleep 1; Expect 'and cuts nothing off' { -not (Logged 'opened a record' $n) } 0
    Send Spindle 0x8002 0 0x400; Start-Sleep 1; Shot 'records-1-menu'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1; Menu-Up 10 -Stay; Shot 'records-2-page'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1
    Set-ItemProperty 'HKCU:\Software\Spindle' RecordPage 'http://localhost:8932/r'; $before = @(Get-Process | ForEach-Object Id); $n = Lines; Menu-Up 11; Expect 'the page to send a record opens' { Logged 'opened the page to send a record: 1' $n } 5; Start-Sleep 3
    Get-Process msedge, chrome, firefox -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Id } | Stop-Process -Force -ErrorAction SilentlyContinue; Remove-ItemProperty 'HKCU:\Software\Spindle' RecordPage
    Expect 'the desktop is in view again' { "$(Get-Content $log | Select-String 'player covered|player in view' | Select-Object -Last 1)" -notmatch 'covered' }
    $n = Lines; Tell "play Another Song|Somebody|$Art\1.jpg"; Expect 'its note lands once the song comes on' { Logged 'a note lands' $n } 10; $n = Lines; Tell "play Something Else|Nobody|$Art\2.jpg"; Start-Sleep 3; Shot 'note-4-gone'
    Expect 'all three are kept' { @(Get-Content $shelf).Count -eq 3 -and -not (Select-String -Path $shelf -Pattern '^\*') } 2
    $n = Lines; Start-Process 'spindle://record?a=Nobody'; Start-Process 'spindle://else?t=x'; Start-Sleep 2; Expect 'a link without a record does nothing' { -not (Logged 'a record came' $n) } 0; Tell 'pause'; Start-Sleep 2; Pick 0x31

    '--- a newer version'
    Get-ChildItem 'HKCU:\Control Panel\NotifyIconSettings' -ErrorAction SilentlyContinue | Where-Object { (Get-ItemProperty $_.PSPath).ExecutablePath -match 'Spindle\.exe$' } | ForEach-Object { Set-ItemProperty $_.PSPath IsPromoted 1 -Type DWord }      # beside the clock, not behind the arrow
    $n = Lines; $k = Looks; Menu-Up 3 '11-menu-check' -Stay; Expect 'the button looks at once' { (Looks) -eq $k + 1 -and (Logged 'asked for updates: up to date' $n) } 5; Expect 'and says so in the menu, which stays open' { Menu-Open } 0; Shot '12-menu-up-to-date'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1
    Set-Content $latest 'broken'; $n = Lines; Menu-Up 3 -Stay; Expect 'without a proper answer it says that' { Logged 'asked for updates: no answer' $n } 5; Start-Sleep 1; Shot '12-menu-no-answer'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1
    $before = @(Get-Process | ForEach-Object Id); Set-Content $latest '99.0.0'; $n = Lines; Menu-Up 3; Expect 'one it cannot check is found' { Logged 'newer version: 99.0.0' $n } 5; Expect 'so it opens our own page instead' { Logged 'opened https://github.com/neutrino225/spindle/releases/tag/v99.0.0: 1' $n } 5; Start-Sleep 3
    Get-Process msedge, chrome, firefox -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Id } | Stop-Process -Force -ErrorAction SilentlyContinue
    Expect 'nothing appears over other windows' { -not (Get-Process Spindle).MainWindowHandle -or (Get-Process Spindle).MainWindowHandle -eq 0 } 0
    Start-Sleep 1; Shot '13-newer-tray-light'; & $probe theme dark; Start-Sleep 2; Send Spindle 0x8002 0 0x400; Start-Sleep 1; Shot '14-newer-menu-dark'; & $probe theme light; Start-Sleep 2; Shot '15-newer-menu-light'; Send SpindleMenu 0x100 0x1B; Start-Sleep 1; Measure-App 'newer version'
    $before = @(Get-Process | ForEach-Object Id); $n = Lines; Send Spindle 0x8002 0 0x400; Start-Sleep 1; Send SpindleMenu 0x100 0x28; Send SpindleMenu 0x100 0x0D; Expect 'the row at the top does the same' { Logged 'opened https://github.com/neutrino225/spindle/releases/tag/v99.0.0: 1' $n }; Start-Sleep 3
    Get-Process msedge, chrome, firefox -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.Id } | Stop-Process -Force -ErrorAction SilentlyContinue

    '--- the button opens the installer'
    $file = "$env:LOCALAPPDATA\Spindle\Spindle-Update.exe"; function Installer { $p = Get-Process Spindle-Update -ErrorAction SilentlyContinue; [bool]($p -and $p.MainWindowHandle -ne 0) }
    Expect 'nothing was downloaded so far' { -not (Get-Content $looks | Select-String -SimpleMatch '/download/') } 0
    $n = Lines; $was = (Get-Process Spindle).Id; Set-Content $latest '99.0.2'; Menu-Up 3 -Stay; Expect 'a damaged download is refused' { Logged 'update: The download was damaged.' $n } 60; Start-Sleep 1; Shot '16-damaged'; Send problem 0x111 7
    Expect 'and Spindle stays open' { (Get-Process Spindle).Id -eq $was -and -not (Installer) -and -not (Test-Path $file) } 2
    $n = Lines; Set-Content $latest '99.0.1'; Menu-Up 3 -Stay; Expect 'a good one opens the installer' { Installer } 60; Start-Sleep 2; Shot '17-installer'; Expect 'the menu makes way for it' { -not (Menu-Open) } 2; Expect 'and Spindle plays on until you press Update' { (Get-Process Spindle).Id -eq $was } 0
    Send SpindleSetup 0x10; Expect 'closing it changes nothing' { -not (Installer) -and (Get-Process Spindle).Id -eq $was -and (Logged 'update: the setup was closed' $n) -and -not (Test-Path $file) } 10
    $n = Lines; Menu-Up 3 -Stay; Expect 'it can be opened again' { Installer } 60; Start-Sleep 1; Send button 0xF5; Expect 'its button puts the new one in and opens it' { (Logged 'shown at' $n) -and (Get-Process Spindle -ErrorAction SilentlyContinue).Id -ne $was } 90; Start-Sleep 2; Shot '18-installed'
    Send button 0xF5; Expect 'the installer closes' { -not (Get-Process Spindle-Update -ErrorAction SilentlyContinue) }; Expect 'and clears up' { -not (Test-Path $file) } 100

    '--- installing it by itself'
    Expect 'the daily look finds it too' { Logged 'newer version: 99.0.1' $n } 20; $was = (Get-Process Spindle).Id; $k = @(Get-Content $looks | Select-String -SimpleMatch '/download/').Count; Start-Sleep 3; Expect 'nothing is downloaded unasked' { @(Get-Content $looks | Select-String -SimpleMatch '/download/').Count -eq $k } 0
    $n = Lines; Set-Content $latest '1.0.0'; Menu-Up 4 '19-menu-automatic'; Expect 'it installs itself and opens again' { (Logged 'shown at' $n) -and (Get-Process Spindle -ErrorAction SilentlyContinue).Id -ne $was } 90; Expect 'without a window' { -not (Installer) } 0; Expect 'and clears up again' { -not (Test-Path $file) } 100

    '--- updating and removing'
    $n = Lines; $was = (Get-Process Spindle).Id; Set-Content "$home_\keep.txt" 'not ours'; $u = Start-Process $Setup '/S' -PassThru; $null = $u.Handle; $null = $u.WaitForExit(60000); Expect 'an update asks the open app to quit and succeeds' { $u.HasExited -and $u.ExitCode -eq 0 -and -not (Get-Process -Id $was -ErrorAction SilentlyContinue) }
    Expect 'the updated app opens again by itself' { Logged 'shown at' $n } 40
    $c = (Get-ItemProperty $entry).UninstallString; $exe, $rest = $c -split '" ', 2; Start-Process $exe.Trim('"') $rest; Start-Sleep 3; Shot 'setup-5-remove'; Send button 0xF5
    Expect 'the app closes' { -not (Running) }; Expect 'nothing of ours is left' { -not (Test-Path "$home_\Spindle.exe") -and -not (Test-Path "$home_\Scenes") -and -not (Test-Path "$home_\Uninstall.exe") -and -not (Test-Path $entry) -and -not (Test-Path $link) -and -not (Test-Path 'HKCU:\Software\Spindle') -and -not (Test-Path 'HKCU:\Software\Classes\spindle') -and -not (Test-Path "$env:LOCALAPPDATA\Spindle") }
    Expect "someone else's file is kept" { Test-Path "$home_\keep.txt" } 1; Start-Sleep 1; Shot 'setup-6-removed'; Send button 0xF5
} finally {
    Get-WinEvent -FilterHashtable @{LogName='Application'; ProviderName='Application Error'} -MaxEvents 5 -ErrorAction SilentlyContinue | Where-Object Message -match 'Spindle' | ForEach-Object { $script:failed++; "FAILED  crash: $($_.Message)" }
    '--- log'; Get-Content $log -ErrorAction SilentlyContinue
    '--- what the library was asked'; Get-Content $asked -ErrorAction SilentlyContinue; if ($library -and -not $library.HasExited) { $library.Kill() }; if ($github -and -not $github.HasExited) { $github.Kill() }
    if ($player -and -not $player.HasExited) { $player.StandardInput.WriteLine('quit'); Start-Sleep 1; if (-not $player.HasExited) { $player.Kill() } }
}
if ($failed) { "$failed checks failed"; exit 1 }; 'Every check passed'
