# SPDX-License-Identifier: GPL-2.0-only
# Choose a Wi-Fi network and type its password here; both go straight to the
# tablet over the USB serial port and are saved only there.
param([string]$Port = 'COM9')
$u = New-Object Text.UTF8Encoding $false
[Console]::OutputEncoding = $u
$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.Encoding = $u; $p.DtrEnable = $true; $p.RtsEnable = $true; $p.WriteTimeout = 3000
function Read-Until([string]$Pattern, [int]$Seconds) {
    $t = Get-Date; $r = ''
    while (((Get-Date) - $t).TotalSeconds -lt $Seconds) {
        Start-Sleep -Milliseconds 200; $r += $p.ReadExisting()
        if ($r -match $Pattern) { break }
    }
    $r
}
try {
    $p.Open(); $null = $p.ReadExisting()
    Write-Host 'Procurando redes...'
    $p.Write("iw dev wlan0 scan 2>/dev/null | sed -n 's/^.SSID: \(..*\)/NET=\1/p' | sort -u; echo END-`$((1+1))`n")
    $r = Read-Until 'END-2' 25
    $nets = @([regex]::Matches($r, '(?m)^NET=(.+?)\r?$') | ForEach-Object { $_.Groups[1].Value } | Where-Object { $_ -notmatch '\\1' } | Select-Object -Unique)
    if (-not $nets) { Write-Host 'Nenhuma rede encontrada. Tente de novo.'; return }
    for ($i = 0; $i -lt $nets.Count; $i++) { Write-Host ("  {0}. {1}" -f ($i + 1), $nets[$i]) }
    $k = 0
    if (-not [int]::TryParse((Read-Host 'Numero da sua rede'), [ref]$k) -or $k -lt 1 -or $k -gt $nets.Count) { Write-Host 'Cancelado.'; return }
    $s = Read-Host 'Senha (nao aparece na tela)' -AsSecureString
    $b = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($s)
    $pw = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($b); [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($b)
    $p.Write("/opt/wisdom/bin/wisdom-wifi-join`n")
    if ((Read-Until 'READY' 10) -notmatch 'READY') { Write-Host 'O tablet nao respondeu.'; return }
    $p.Write([Convert]::ToBase64String($u.GetBytes($nets[$k - 1])) + "`n" + [Convert]::ToBase64String($u.GetBytes($pw)) + "`n"); $pw = $null
    Write-Host 'Conectando...'
    if ((Read-Until 'RESULT [^\r\n]+[\r\n]' 70) -match 'RESULT connected') { Write-Host 'Conectado!' }
    else { Write-Host 'Nao conectou. Confira a senha e tente de novo.' }
} finally { $p.Dispose() }
