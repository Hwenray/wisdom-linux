# SPDX-License-Identifier: GPL-2.0-only
# Record what the PC sees of an experimental boot: USB changes, the gadget's
# serial console, and the return of adb. Never writes to the tablet's storage.
# usage: first-boot-watch.ps1 -Out <dir> [-Seconds 560] [-Reboot]
param([Parameter(Mandatory)][string]$Out, [int]$Seconds = 560, [switch]$Reboot)
New-Item -ItemType Directory -Force $Out | Out-Null
$t0 = Get-Date
function Log($m) { $l = '+{0,4:n0}s {1}' -f ((Get-Date) - $t0).TotalSeconds, $m; $l; $l | Out-File -Append -Encoding utf8 "$Out\timeline.txt" }
function Usb { @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.PNPDeviceID -match 'VID_(04E8|0525|1D6B)' -or $_.PNPDeviceID -match '^USB\\VID_0000' } |
	ForEach-Object { '{0} [{1}] err={2}' -f $_.Name, ($_.PNPDeviceID -split '\\')[1], $_.ConfigManagerErrorCode } | Sort-Object) }
$port = $null; $sent = 0; $last = ''; $left = $false
if ($Reboot) { Log 'adb reboot'; adb reboot }
while (((Get-Date) - $t0).TotalSeconds -lt $Seconds) {
	$u = (Usb) -join ' ; '
	if ($u -ne $last) { Log "usb: $u"; $last = $u }
	if (-not $port) {
		$d = Get-CimInstance Win32_PnPEntity | Where-Object { $_.PNPDeviceID -match 'VID_0525&PID_A4A7' -and $_.Name -match '\((COM\d+)\)' } | Select-Object -First 1
		if ($d -and $d.Name -match '\((COM\d+)\)') {
			try {
				$port = New-Object System.IO.Ports.SerialPort $Matches[1], 115200
				$port.DtrEnable = $true; $port.RtsEnable = $true; $port.ReadTimeout = 200; $port.WriteTimeout = 1000
				$port.Open(); Log "serial open: $($Matches[1])"
			} catch { Log "serial: $($_.Exception.Message)"; $port = $null }
		}
	}
	for ($i = 0; $i -lt 10; $i++) {
		if ($port) {
			try {
				$s = $port.ReadExisting()
				if ($s) { [IO.File]::AppendAllText("$Out\serial.log", $s) }
				# "shell" also cancels the automatic return to recovery.
				$cmds = @('', 'shell', 'dmesg', 'wisdom-diag', 'cat /sys/kernel/debug/devices_deferred', 'ls -la /run/pstore', 'cat /proc/interrupts')
				if ($i -eq 0 -and $sent -lt $cmds.Count) { $port.Write($cmds[$sent] + "`n"); Log "sent: $($cmds[$sent])"; $sent++ }
			} catch { Log "serial lost: $($_.Exception.Message)"; try { $port.Dispose() } catch {}; $port = $null; break }
		}
		Start-Sleep -Milliseconds 200
	}
	$a = (adb get-state 2>$null)
	if (-not $a) { $left = $true } elseif ($left) { Log "adb is back: $a"; break }
}
if ($port) { $port.Dispose() }
Log 'done'
