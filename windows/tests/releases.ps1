# A stand-in for api.github.com on this computer, for check.ps1. Writes down everything it is asked, and says the latest release is the version in the file Latest.
param([int]$Port, [string]$Log, [string]$Latest)
$l = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, $Port); $l.Start(); Set-Content $Log 'ready'
while ($true) {
    $c = $l.AcceptTcpClient(); $s = $c.GetStream(); $r = [IO.StreamReader]::new($s); $first = $r.ReadLine(); $rest = while ($h = $r.ReadLine()) { $h }
    Add-Content $Log "$first | $($rest -join ' | ')"; $v = (Get-Content $Latest -Raw).Trim()
    $body = @{tag_name = "v$v"; draft = $false; prerelease = $false; html_url = 'https://example.com/not-this'; assets = @(@{name = 'Spindle.dmg'; state = 'uploaded'}, @{name = 'Spindle-Setup.exe'; state = 'uploaded'})} | ConvertTo-Json -Depth 5 -Compress
    $b = [Text.Encoding]::UTF8.GetBytes($body); $h = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Type: application/json`r`nContent-Length: $($b.Length)`r`nConnection: close`r`n`r`n"); $s.Write($h, 0, $h.Length); $s.Write($b, 0, $b.Length); $c.Close()
}
