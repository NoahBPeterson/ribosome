# run.ps1: one test drive on the Windows machine (tools/drive.sh copies this to <game>\ribosome\drive\ and runs it).
# Starts Spore in the signed-in session through a one-shot scheduled task (a program started over SSH would land
# in an invisible session), waits for drive.txt to finish ("drive: done" / "drive: FAILED" in ribosome.log), the
# game to exit, or the timeout, and stops the game only if this run started it. Never touches a Spore the player
# started: it refuses to run while one is open.
param([string]$Bin, [int]$Timeout = 300)
$ErrorActionPreference = 'Stop'
$home_ = Join-Path $Bin 'ribosome'
$drive = Join-Path $home_ 'drive'
$log = Join-Path $home_ 'ribosome.log'
$task = 'ribosome-drive'

$running = Get-Process -Name SporeApp -ErrorAction SilentlyContinue
if ($running) { Write-Output "REFUSED: Spore is already running (pid $($running.Id -join ', ')); close it first"; exit 2 }
Copy-Item (Join-Path $drive 'drive.txt') (Join-Path $home_ 'drive.txt') -Force
Get-ChildItem $drive -Filter *.png -ErrorAction SilentlyContinue | Remove-Item -Force

$bat = Join-Path $drive 'launch.bat'
Set-Content -Path $bat -Encoding ASCII -Value "@cd /d `"$Bin`"`r`n@start `"`" SporeApp.exe"
$started = Get-Date
schtasks /create /f /tn $task /sc once /st 00:00 /it /tr "`"$bat`"" | Out-Null
schtasks /run /tn $task | Out-Null
Start-Sleep -Seconds 2
schtasks /delete /f /tn $task | Out-Null
schtasks /query /tn $task 2>$null | Out-Null
if ($LASTEXITCODE -eq 0) { Write-Output "WARNING: scheduled task $task still exists" } else { Write-Output "task $task created, run and deleted" }

$game = $null
for ($i = 0; $i -lt 60 -and -not $game; $i++) {
    Start-Sleep -Milliseconds 500
    $game = Get-Process -Name SporeApp -ErrorAction SilentlyContinue | Where-Object { $_.StartTime -ge $started.AddSeconds(-1) } | Select-Object -First 1
}
if (-not $game) { Write-Output "FAILED: Spore did not start"; Remove-Item (Join-Path $home_ 'drive.txt') -Force; exit 1 }
Write-Output "Spore started, pid $($game.Id)"

$end = 'timeout'
$deadline = (Get-Date).AddSeconds($Timeout)
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Seconds 1
    $text = ''
    try { $text = [System.IO.File]::ReadAllText($log) } catch {}
    if ($text -match 'drive: FAILED') { $end = 'failed'; break }
    if ($text -match 'drive: done') { $end = 'done'; break }
    if ($game.HasExited) { $end = 'exited'; break }
}
Start-Sleep -Seconds 2
if (-not $game.HasExited) {
    if ($end -ne 'done') { Write-Output "stopping Spore (pid $($game.Id)): $end" }
    Stop-Process -Id $game.Id -Force -ErrorAction SilentlyContinue
}
Remove-Item (Join-Path $home_ 'drive.txt') -Force -ErrorAction SilentlyContinue
Write-Output "END $end"
