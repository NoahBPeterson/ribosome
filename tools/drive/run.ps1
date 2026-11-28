# run.ps1: one test drive on the Windows machine (tools/drive.sh copies this to <game>\ribosome\drive\ and runs it).
# Starts Spore in the signed-in session through a one-shot scheduled task (a program started over SSH would land
# in an invisible session), waits for drive.txt to finish ("drive: done" / "drive: FAILED" in ribosome.log), the
# game to exit, or the timeout, and closes a Spore that is already open first (on the test machine that is always an earlier test).
param([string]$Bin, [int]$Timeout = 300)
$ErrorActionPreference = 'Continue'
$home_ = Join-Path $Bin 'ribosome'
$drive = Join-Path $home_ 'drive'
$log = Join-Path $home_ 'ribosome.log'
$task = 'ribosome-drive'

$running = Get-Process -Name SporeApp -ErrorAction SilentlyContinue
if ($running) {  # on the test machine an open Spore is always an earlier test
    Write-Output "closing the Spore already running (pid $($running.Id -join ', '))"
    $running | Stop-Process -Force; Start-Sleep -Seconds 2
}
$new = Join-Path $drive 'ribosome.dll'
if (Test-Path $new) {  # tools/drive.sh run -d: this build replaces ribosome.dll (the old one kept as .prev)
    Move-Item (Join-Path $home_ 'ribosome.dll') (Join-Path $home_ 'ribosome.dll.prev') -Force
    Move-Item $new (Join-Path $home_ 'ribosome.dll') -Force
    Copy-Item (Join-Path $drive 'functions.tsv') (Join-Path $home_ 'data\functions.tsv') -Force
    Copy-Item (Join-Path $drive 'ribosome.d.luau') (Join-Path $home_ 'types\ribosome.d.luau') -Force
    Remove-Item (Join-Path $drive 'functions.tsv'), (Join-Path $drive 'ribosome.d.luau')
    Write-Output "deployed the new ribosome.dll"
}
Copy-Item (Join-Path $drive 'drive.txt') (Join-Path $home_ 'drive.txt') -Force
# "ini <section> <key> <value>" lines set ribosome.ini before the game starts (the game skips them)
Add-Type -Namespace Win32 -Name Ini -MemberDefinition '[DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern bool WritePrivateProfileString(string s, string k, string v, string f);'
foreach ($line in Get-Content (Join-Path $drive 'drive.txt')) {
    if ($line -match '^\s*ini\s+(\S+)\s+(\S+)\s+(.*?)\s*$') {
        [Win32.Ini]::WritePrivateProfileString($Matches[1], $Matches[2], $Matches[3], (Join-Path $home_ 'ribosome.ini')) | Out-Null
        Write-Output "ribosome.ini: [$($Matches[1])] $($Matches[2])=$($Matches[3])"
    }
}
$out = Join-Path $drive 'out'
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory $out | Out-Null
Get-ChildItem $drive -Filter *.png -ErrorAction SilentlyContinue | Remove-Item -Force

$bat = Join-Path $drive 'launch.bat'
Set-Content -Path $bat -Encoding ASCII -Value "@cd /d `"$Bin`"`r`n@start `"`" SporeApp.exe"
$started = Get-Date
cmd /c "schtasks /create /f /tn $task /sc once /st 00:00 /it /tr `"$bat`" >nul 2>&1"
cmd /c "schtasks /run /tn $task >nul 2>&1"
Start-Sleep -Seconds 2
cmd /c "schtasks /delete /f /tn $task >nul 2>&1"
cmd /c "schtasks /query /tn $task >nul 2>&1"
if ($LASTEXITCODE -eq 0) { Write-Output "WARNING: scheduled task $task still exists" } else { Write-Output "task $task created, run and deleted" }

$game = $null
for ($i = 0; $i -lt 60 -and -not $game; $i++) {
    Start-Sleep -Milliseconds 500
    $game = Get-Process -Name SporeApp -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $started.AddSeconds(-1) } | Select-Object -First 1
}
if (-not $game) { Write-Output "END FAILED: Spore did not start"; Remove-Item (Join-Path $home_ 'drive.txt') -Force; Copy-Item $log $out; exit 1 }
Write-Output "Spore started, pid $($game.Id)"

$end = 'timeout'
$deadline = (Get-Date).AddSeconds($Timeout)
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 1
    $text = ''
    try { $text = [System.IO.File]::ReadAllText($log) } catch {}
    $exited = $game.HasExited
    if ($exited) { Start-Sleep -Milliseconds 500; try { $text = [System.IO.File]::ReadAllText($log) } catch {} }
    if ($text -match 'drive: FAILED') { $end = 'failed'; break }
    if ($text -match 'drive: done') { $end = 'done'; break }
    if ($exited) { $end = 'exited'; break }
}
Start-Sleep -Seconds 2
if (-not $game.HasExited) {
    if ($end -ne 'done') { Write-Output "stopping Spore (pid $($game.Id)): $end" }
    Stop-Process -Id $game.Id -Force -ErrorAction SilentlyContinue
}
Remove-Item (Join-Path $home_ 'drive.txt') -Force -ErrorAction SilentlyContinue
Start-Sleep -Seconds 1
foreach ($f in @($log, "$log.1", (Join-Path $home_ 'settings.luau')) + @(Get-ChildItem $drive -Filter *.png | ForEach-Object { $_.FullName })) {
    try { Copy-Item -LiteralPath $f -Destination $out } catch { Write-Output "can't copy ${f}: $_" }
}
Write-Output "END $end"
