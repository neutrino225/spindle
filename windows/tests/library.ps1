# A stand-in for lrclib.net on this computer, for check.ps1. Writes down everything it is asked. The words are made up.
param([int]$Port, [string]$Log)
$words = "[00:02.00]Every window on the evening train is carrying somebody home`n[00:12.00]Leave the lantern on for me`n[00:20.00]`n[00:25.00]Round the harbour and back again`n[01:00.00]Sleep, little station, sleep"
$l = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, $Port); $l.Start(); Set-Content $Log 'ready'
while ($true) {
    $c = $l.AcceptTcpClient(); $s = $c.GetStream(); $r = [IO.StreamReader]::new($s); $first = $r.ReadLine(); $rest = while ($h = $r.ReadLine()) { $h }
    Add-Content $Log "$first | $($rest -join ' | ')"; $code, $body = '404 Not Found', '{}'
    if ($first -match '/api/get\?.*track_name=(Paper%20Lanterns|Tin%20Roof)') { $code = '200 OK'; $body = @{trackName = 'Paper Lanterns'; artistName = 'Nobody'; duration = 200; syncedLyrics = $words} | ConvertTo-Json -Compress }
    elseif ($first -match '/api/search') { $code = '200 OK'; $body = '[]' }
    $b = [Text.Encoding]::UTF8.GetBytes($body); $h = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 $code`r`nContent-Type: application/json`r`nContent-Length: $($b.Length)`r`nConnection: close`r`n`r`n"); $s.Write($h, 0, $h.Length); $s.Write($b, 0, $b.Length); $c.Close()
}
