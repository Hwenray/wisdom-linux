# SPDX-License-Identifier: GPL-2.0-only
<#
.SYNOPSIS
    Read-only hardware collection for Samsung SM-P205 (wisdom, Exynos 7904).

.DESCRIPTION
    Orchestrates ADB: validates the connected device, pushes the on-device collection
    scripts, runs them as root, pulls the results and records hashes in a log.
    Never writes to partitions, registers, regulators or SELinux. Read-only by design.

.PARAMETER OutDir
    Destination directory for pulled artifacts. Default: audit\collect-<timestamp>

.PARAMETER Root
    Project root. Default: the parent of the folder that contains this script.

.PARAMETER SkipFirmware
    Skip firmware staging (some blobs are large).

.PARAMETER DeviceOnly
    Only run the checks and print the device summary; do not collect.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File .\scripts\collect-device.ps1

.EXAMPLE
    $env:ADB_SERIAL = "<REDACTED-SERIAL>"; .\scripts\collect-device.ps1 -OutDir audit\collect-run2
#>

[CmdletBinding()]
param(
    [string]$OutDir = "",
    [string]$Root = "",
    [switch]$SkipFirmware,
    [switch]$DeviceOnly,
    [int]$TimeoutSec = 120
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

# ---------------------------------------------------------------- paths / logging
if ([string]::IsNullOrEmpty($Root)) {
    $Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
}
if ([string]::IsNullOrEmpty($OutDir)) {
    $OutDir = Join-Path $Root ("audit\collect-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
}
$LogFile = Join-Path $OutDir "collection.log"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

function Write-Log {
    param([string]$Message, [string]$Level = "INFO")
    $line = "{0} [{1}] {2}" -f (Get-Date -Format "yyyy-MM-dd HH:mm:ss"), $Level, $Message
    Write-Host $line
    Add-Content -Path $LogFile -Value $line -Encoding UTF8
}

function Fail {
    param([string]$Message)
    Write-Log $Message "ERROR"
    throw $Message
}

# ---------------------------------------------------------------- adb runner
$script:AdbExe = $null

function Resolve-Adb {
    $cmd = Get-Command adb -ErrorAction SilentlyContinue
    if ($null -eq $cmd) {
        Fail "adb not found in PATH. Install platform-tools and add it to PATH."
    }
    $script:AdbExe = $cmd.Source
    Write-Log ("adb: " + $script:AdbExe)
}

function Invoke-Adb {
    <#
        Runs adb with a hard timeout. Returns a PSCustomObject with
        ExitCode, StdOut, StdErr, TimedOut.
    #>
    param(
        [Parameter(Mandatory = $true)][string[]]$Arguments,
        [int]$Timeout = 0
    )
    if ($Timeout -le 0) { $Timeout = $TimeoutSec }

    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $script:AdbExe
    foreach ($a in $Arguments) { $psi.Arguments += '"' + $a + '" ' }
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true

    $p = New-Object System.Diagnostics.Process
    $p.StartInfo = $psi
    [void]$p.Start()
    $stdout = $p.StandardOutput.ReadToEndAsync()
    $stderr = $p.StandardError.ReadToEndAsync()
    $finished = $p.WaitForExit($Timeout * 1000)
    if (-not $finished) {
        try { $p.Kill() } catch { }
        Write-Log ("TIMEOUT after {0}s: adb {1}" -f $Timeout, ($Arguments -join " ")) "WARN"
        return [pscustomobject]@{ ExitCode = -1; StdOut = ""; StdErr = "timeout"; TimedOut = $true }
    }
    $out = ""
    $err = ""
    if ($stdout.Wait(2000)) { $out = $stdout.Result }
    if ($stderr.Wait(2000)) { $err = $stderr.Result }
    return [pscustomobject]@{
        ExitCode = $p.ExitCode
        StdOut   = $out.TrimEnd()
        StdErr   = $err.TrimEnd()
        TimedOut = $false
    }
}

function Invoke-AdbShell {
    <# Runs: adb -s <serial> shell <args...> #>
    param([string[]]$ShellArgs, [int]$Timeout = 0)
    $argsList = @()
    if ($script:Serial) { $argsList += @("-s", $script:Serial) }
    $argsList += "shell"
    $argsList += $ShellArgs
    return Invoke-Adb -Arguments $argsList -Timeout $Timeout
}

function Invoke-AdbSu {
    <# Runs a device-side shell script as root: su -c 'sh <path>' #>
    param([string]$RemotePath, [int]$Timeout = 0)
    return Invoke-AdbShell -ShellArgs @("su", "-c", "sh $RemotePath") -Timeout $Timeout
}

function Pull-RemoteFile {
    param([string]$Remote, [string]$Local, [int]$Timeout = 0)
    $argsList = @()
    if ($script:Serial) { $argsList += @("-s", $script:Serial) }
    $argsList += @("pull", $Remote, $Local)
    $r = Invoke-Adb -Arguments $argsList -Timeout $Timeout
    if ($r.ExitCode -ne 0) {
        Write-Log ("pull failed: {0} -> {1}: {2}" -f $Remote, $Local, $r.StdErr) "WARN"
        return $false
    }
    if (-not (Test-Path -LiteralPath $Local)) {
        Write-Log ("pull reported success but file missing: " + $Local) "WARN"
        return $false
    }
    $len = (Get-Item -LiteralPath $Local).Length
    if ($len -eq 0) {
        Write-Log ("pulled file is empty: " + $Local) "WARN"
        return $false
    }
    Write-Log ("pulled {0} bytes -> {1}" -f $len, $Local)
    return $true
}

function Get-Sha256 {
    param([string]$Path)
    try { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLower() }
    catch { Write-Log ("hash failed: " + $Path) "WARN"; return "ERROR" }
}

# ---------------------------------------------------------------- main
Write-Log "=== wisdom collection start ==="
Write-Log ("root: " + $Root)
Write-Log ("out:  " + $OutDir)
Resolve-Adb

$devices = Invoke-Adb -Arguments @("devices", "-l")
if ($devices.ExitCode -ne 0) { Fail ("adb devices failed: " + $devices.StdErr) }
$deviceLines = @($devices.StdOut -split "`r?`n" | Where-Object { $_ -match "\sdevice(\s|$)" })
if ($deviceLines.Count -eq 0) {
    Fail "no device in 'device' state. Check USB debugging authorization."
}
if ($deviceLines.Count -gt 1 -and [string]::IsNullOrEmpty($env:ADB_SERIAL)) {
    Fail "multiple devices connected. Set `$env:ADB_SERIAL to the target serial."
}
$script:Serial = $env:ADB_SERIAL
if ([string]::IsNullOrEmpty($script:Serial)) {
    $first = $deviceLines[0]
    $script:Serial = ($first -split "\s+")[0]
}
Write-Log ("device serial in use: " + $script:Serial)

$props = Invoke-AdbShell -ShellArgs @("getprop", "ro.product.device")
$model = Invoke-AdbShell -ShellArgs @("getprop", "ro.product.model")
if ($props.StdOut -notmatch "wisdom") {
    Write-Log ("WARNING: ro.product.device = '" + $props.StdOut + "' (expected 'wisdom')") "WARN"
}
$kernel = Invoke-AdbShell -ShellArgs @("uname", "-a")
Write-Log ("kernel: " + $kernel.StdOut)
Write-Log ("model:  " + $model.StdOut)

$rootCheck = Invoke-AdbShell -ShellArgs @("su", "-c", "id")
if ($rootCheck.StdOut -notmatch "uid=0") {
    Write-Log "WARNING: root (su) not available; some reads will fail." "WARN"
} else {
    Write-Log "root: available"
}

if ($DeviceOnly) {
    Write-Log "DeviceOnly set; stopping after checks."
    Write-Log "=== done ==="
    return
}

# ---------------------------------------------------------------- on-device scripts
$remoteDir = "/data/local/tmp/wisdom-audit"
$mk = Invoke-AdbShell -ShellArgs @("mkdir", "-p", $remoteDir)
if ($mk.ExitCode -ne 0) { Fail ("cannot create " + $remoteDir + ": " + $mk.StdErr) }

$scripts = @()
foreach ($name in @("device-collect.sh", "device-firmware.sh", "device-i2c-map.sh", "device-stage-fw.sh")) {
    $local = Join-Path $Root ("scripts\" + $name)
    if (Test-Path -LiteralPath $local) { $scripts += $local }
}
if ($scripts.Count -eq 0) { Fail "no device-*.sh scripts found under scripts\" }

foreach ($s in $scripts) {
    $argsList = @()
    if ($script:Serial) { $argsList += @("-s", $script:Serial) }
    $argsList += @("push", $s, ($remoteDir + "/"))
    $r = Invoke-Adb -Arguments $argsList
    if ($r.ExitCode -ne 0) { Fail ("push failed: " + $s + ": " + $r.StdErr) }
    Write-Log ("pushed " + (Split-Path -Leaf $s))
}

# ---------------------------------------------------------------- collect
Write-Log "running device-collect.sh (this can take a minute)"
$collect = Invoke-AdbSu -RemotePath ($remoteDir + "/device-collect.sh") -Timeout 300
if ($collect.ExitCode -ne 0) {
    Write-Log ("device-collect.sh exit " + $collect.ExitCode + ": " + $collect.StdErr) "WARN"
}

$targets = @(
    @{ Remote = ($remoteDir + "/collect.txt");        Local = (Join-Path $OutDir "collect.txt");        Marker = "END OF BUNDLE" },
    @{ Remote = ($remoteDir + "/firmware.txt");       Local = (Join-Path $OutDir "firmware-inventory.txt"); Marker = "/vendor" }
)

# /proc/last_kmsg is root-only for adb pull: stage a copy through su first.
$stage = Invoke-AdbShell -ShellArgs @("su", "-c", ("cat /proc/last_kmsg > " + $remoteDir + "/last_kmsg.txt 2>/dev/null; echo staged")) -Timeout 60
if ($stage.ExitCode -eq 0 -and $stage.StdOut -match "staged") {
    $targets += @{ Remote = ($remoteDir + "/last_kmsg.txt"); Local = (Join-Path $OutDir "last_kmsg.txt"); Marker = "Booting Linux" }
} else {
    Write-Log "last_kmsg staging failed (root required)" "WARN"
}

foreach ($t in $targets) {
    if (-not (Pull-RemoteFile -Remote $t.Remote -Local $t.Local)) { continue }
    $content = Get-Content -LiteralPath $t.Local -Raw -ErrorAction SilentlyContinue
    if ($null -eq $content) { continue }
    if ($content -notmatch [regex]::Escape($t.Marker)) {
        Write-Log ("validation warning: marker '" + $t.Marker + "' missing in " + $t.Local) "WARN"
    } else {
        Write-Log ("validated: " + (Split-Path -Leaf $t.Local))
    }
    $minBytes = 500
    if ((Get-Item -LiteralPath $t.Local).Length -lt $minBytes) {
        Write-Log ("file looks too small: " + $t.Local) "WARN"
    }
}

# i2c map (small, print to log and keep a copy)
$i2c = Invoke-AdbSu -RemotePath ($remoteDir + "/device-i2c-map.sh") -Timeout 60
if ($i2c.ExitCode -eq 0) {
    $i2cPath = Join-Path $OutDir "i2c-map.txt"
    Set-Content -LiteralPath $i2cPath -Value $i2c.StdOut -Encoding UTF8
    Write-Log ("i2c map saved: " + $i2cPath)
}

# ---------------------------------------------------------------- firmware (optional)
if (-not $SkipFirmware) {
    Write-Log "staging firmware blobs"
    $fw = Invoke-AdbSu -RemotePath ($remoteDir + "/device-stage-fw.sh") -Timeout 120
    if ($fw.ExitCode -eq 0) {
        $fwDir = Join-Path $OutDir "firmware"
        New-Item -ItemType Directory -Force -Path $fwDir | Out-Null
        $argsList = @()
        if ($script:Serial) { $argsList += @("-s", $script:Serial) }
        $argsList += @("pull", ($remoteDir + "/fw/."), $fwDir)
        $r = Invoke-Adb -Arguments $argsList -Timeout 300
        if ($r.ExitCode -eq 0) { Write-Log "firmware pulled" } else { Write-Log ("firmware pull failed: " + $r.StdErr) "WARN" }
    } else {
        Write-Log "firmware staging failed (root required)" "WARN"
    }
}

# ---------------------------------------------------------------- hashes
$hashFile = Join-Path $OutDir "sha256.txt"
$hashLines = @("# sha256  path  size_bytes")
Get-ChildItem -LiteralPath $OutDir -File -Recurse | Where-Object { $_.Name -ne "sha256.txt" } | ForEach-Object {
    $hashLines += ("{0}  {1}  {2}" -f (Get-Sha256 $_.FullName), $_.FullName.Substring($OutDir.Length + 1), $_.Length)
}
Set-Content -LiteralPath $hashFile -Value $hashLines -Encoding UTF8
Write-Log ("hashes written: " + $hashFile)

# ---------------------------------------------------------------- summary
$summary = Invoke-AdbShell -ShellArgs @("su", "-c", "cat /proc/partitions; echo ---; getprop ro.build.display.id; echo ---; uname -a")
if ($summary.ExitCode -eq 0) {
    Set-Content -LiteralPath (Join-Path $OutDir "summary.txt") -Value $summary.StdOut -Encoding UTF8
}

Write-Log "=== done ==="
Write-Log ("artifacts: " + $OutDir)
