# SPDX-License-Identifier: GPL-2.0-only
param([string]$File,[int]$Max=120,[string]$Log)
$sh=([IO.File]::ReadAllText($File)) -replace "`r",''
$p=New-Object System.IO.Ports.SerialPort 'COM9',115200; $p.DtrEnable=$true; $p.RtsEnable=$true; $p.WriteTimeout=3000; $p.Open()
$null=$p.ReadExisting(); $ls=$sh.TrimEnd() -split "`n"
# head, not a here-document: an interactive bash would edit and echo every line
$p.Write("stty -echo; head -n $($ls.Count) > /run/job.sh; stty echo`n"); Start-Sleep -Milliseconds 500
foreach($l in $ls){ $p.Write("$l`n"); $null=$p.ReadExisting(); Start-Sleep -Milliseconds $(if($l.Length -gt 500){15}else{5}) }
Start-Sleep 1; $null=$p.ReadExisting(); $p.Write("sh /run/job.sh; echo DONE-`$((1+1))`n")
$t=Get-Date; $r=''; while(((Get-Date)-$t).TotalSeconds -lt $Max){ Start-Sleep -Milliseconds 400; $r+=$p.ReadExisting(); if($r -match 'DONE-\d'){break} }
$p.Dispose(); if($Log){[IO.File]::WriteAllText($Log,$r)}; $r
