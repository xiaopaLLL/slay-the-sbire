# Run a complete LAN chapter through two independent game clients, without Cocos.
param(
    [string]$BuildDir = "build",
    [string]$Config = "Release",
    [ValidateSet(0,1)][int]$HostRole = 0,
    [ValidateSet(0,1)][int]$GuestRole = 1,
    [uint32]$Seed = 1,
    [switch]$AllowDefeat
)

$ErrorActionPreference = "Stop"
if (-not [IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path (Split-Path -Parent $PSScriptRoot) $BuildDir
}
$exe = (Resolve-Path -LiteralPath (Join-Path $BuildDir "$Config\coop_tests.exe")).Path
$logs = Join-Path $BuildDir "coop-$PID"
New-Item -Path $logs -ItemType Directory -Force | Out-Null
$serverLog = Join-Path $logs "host.log"
$clientLog = Join-Path $logs "guest.log"
$server = Start-Process -WindowStyle Hidden -FilePath $exe -ArgumentList @("--host", 0, $HostRole, $Seed) -PassThru -RedirectStandardOutput $serverLog -RedirectStandardError "$serverLog.err"
try {
    # Windows PowerShell 5.1 needs a retained process handle to read ExitCode after exit.
    $null = $server.Handle
    $port = 0
    for ($i = 0; $i -lt 150 -and !$server.HasExited; $i++) {
        Start-Sleep -Milliseconds 40
        if ((Get-Content -LiteralPath $serverLog -First 1) -match '^READY (\d+)$') {
            $port = [int]$Matches[1]
            break
        }
    }
    if (!$port) { throw "No listening port. Check $serverLog.err" }
    & $exe --guest $port $GuestRole 127.0.0.1 > $clientLog 2> "$clientLog.err"
    if ($LASTEXITCODE -ne 0) { throw "Guest exited with code $LASTEXITCODE. Check $logs" }
    if (!$server.WaitForExit(10000)) { throw "Host timed out. Check $logs" }
    $server.WaitForExit()  # Drain redirected output before comparing the chapter logs.
    if ($server.ExitCode -ne 0) { throw "Host exited with code $($server.ExitCode). Check $logs" }
    $results = foreach ($path in @($serverLog, $clientLog)) {
        $lines = Get-Content -LiteralPath $path
        $played = $lines -match '^PLAYED [1-9]\d*$'
        $result = $lines -match '^RESULT '
        if (!$played -or !$result) { throw "Incomplete game in $path" }
        Write-Host "$(Split-Path -Leaf $path) $played"
        $result
    }
    if ($results.Count -ne 2 -or $results[0] -cne $results[1]) { throw "Results differ. Check $logs" }
    if (!$AllowDefeat -and $results[0] -notmatch '^RESULT VICTORY .* path=(\d+,){17}$') {
        throw "Expected a full victory. Check $logs"
    }
    Write-Host $results[0]
} finally {
    if (!$server.HasExited) { $server.Kill() }
    $server.Dispose()
}
