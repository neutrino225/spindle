# A stand-in for api.github.com on this computer, for check.ps1. Writes down everything it is asked, and says the latest release is the version in the file Latest.
# Version 99.0.1 comes with the setup itself, and 99.0.2 with a checksum that does not fit it.
param([int]$Port, [string]$Log, [string]$Latest, [string]$Setup)
$size = (Get-Item $Setup).Length; $f = [IO.File]::OpenRead($Setup); $sum = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash($f)).Replace('-', ''); $f.Close()      # Get-FileHash is missing when PowerShell 7 starts this one
$l = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, $Port); $l.Start(); Set-Content $Log 'ready'; Add-Content $Log "checksum $sum"
while ($true) {
    $c = $l.AcceptTcpClient(); $s = $c.GetStream(); $r = [IO.StreamReader]::new($s); $first = $r.ReadLine(); $rest = while ($h = $r.ReadLine()) { $h }
    Add-Content $Log "$first | $($rest -join ' | ')"; $v = (Get-Content $Latest -Raw).Trim()
    if ($first -match '^GET /neutrino225/spindle/releases/download/v99\.0\.[12]/Spindle-Setup\.exe ') {
        $h = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Length: $size`r`nConnection: close`r`n`r`n"); try { $s.Write($h, 0, $h.Length); $f = [IO.File]::OpenRead($Setup); $f.CopyTo($s); $f.Close() } catch { Add-Content $Log 'cut off' }; $c.Close(); continue
    }
    $mine = @{name = 'Spindle-Setup.exe'; state = 'uploaded'}; if ($v -eq '99.0.1') { $mine.size = $size; $mine.digest = "sha256:$sum" }; if ($v -eq '99.0.2') { $mine.size = $size; $mine.digest = "sha256:$('0' * 64)" }
    $body = @{tag_name = "v$v"; draft = $false; prerelease = $false; html_url = 'https://example.com/not-this'; assets = @(@{name = 'Spindle.dmg'; state = 'uploaded'}, $mine)} | ConvertTo-Json -Depth 5 -Compress
    $b = [Text.Encoding]::UTF8.GetBytes($body); $h = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 200 OK`r`nContent-Type: application/json`r`nContent-Length: $($b.Length)`r`nConnection: close`r`n`r`n"); $s.Write($h, 0, $h.Length); $s.Write($b, 0, $b.Length); $c.Close()
}
