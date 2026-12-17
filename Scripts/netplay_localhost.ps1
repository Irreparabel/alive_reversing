<#
.SYNOPSIS
    Startet zwei relive.exe ueber localhost (Host und Gast) und vergleicht ihre
    NETPLAY-SUMMARY-Zeilen.

.DESCRIPTION
    Legt <GameDir>\..\netplay-run\host\ und ...\guest\ an. Darin liegen
    Hardlinks auf *.lvl und *.ddv des Spielverzeichnisses, Kopien der *.ini
    (das Spiel schreibt seine Einstellungen zurueck, ein Hardlink wuerde das
    Spielverzeichnis veraendern) sowie Kopien von relive.exe und SDL3.dll.
    Jede Instanz hat damit ihr eigenes logs\myeasylog.log.

    Ablauf:
      1. Host: -host=<Port> -netbatch -netexit_after=<Frames> <HostArgs>
      2. Warten, bis der Host seinen Sitzungscode loggt (NETPLAY-LOBBY ... code=).
      3. GuestDelaySec ab Host-Start abwarten, dann
         Gast: -join=127.0.0.1:<Port> -code=<Code> -netbatch -netexit_after=<Frames> <GuestArgs>
      4. Auf beide warten und die Logs auswerten.

    Erfolg (Exit 0) nur, wenn beide NETPLAY-SUMMARY-Zeilen vorhanden sind, beide
    exit=0 melden, simFrames, ticks und inputHash gleich sind, beide Seiten
    dasselbe StartSession geloggt haben und beide dieselbe Pruefsumme an
    simFrame 0 melden (NETPLAY-CHECKSUM simFrame=0).

    Mit -ExpectDesyncBy N wird stattdessen ein Desync erwartet (Task 9, zusammen
    mit -GuestArgs "-netdebug_desync_at=F"): Erfolg genau dann, wenn beide Seiten
    "NETPLAY-DESYNC simFrame=<s>" mit demselben s <= N loggen, beide mit Exit 3
    enden und beide eine netplay-desync-*.log in ihrem Laufverzeichnis haben.

    Die Fenster starten minimiert (-WindowStyle), damit sie keinen Fokus nehmen.

    Mit -KillGuestAfterSec wird stattdessen die Trennung geprueft (Review Focus 2):
    Der Gast wird nach so vielen Sekunden per Stop-Process beendet. Erfolg heisst:
    Der Host loggt "Verbindung zum Mitspieler verloren." und endet innerhalb von
    12 s mit Exit 4.

.OUTPUTS
    0 bestanden, 1 nicht bestanden, 2 ungueltig (Pfade fehlen, relive laeuft schon,
    kein Sitzungscode im Host-Log).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)] [string] $GameDir,
    [Parameter(Mandatory = $true)] [string] $Exe,
    [int] $Frames = 1800,
    [string] $HostArgs = '',
    [string] $GuestArgs = '',
    [int] $GuestDelaySec = 0,
    [int] $TimeoutSec = 300,
    [int] $Port = 7777,
    [int] $KillGuestAfterSec = 0,
    [int] $ExpectDesyncBy = 0,
    [ValidateSet('Minimized', 'Normal')] [string] $WindowStyle = 'Minimized',
    [string] $Sdl3Dll = ''
)

# PowerShell 5.1 kennt $PSScriptRoot in Parameter-Standardwerten nicht.
if (-not $Sdl3Dll) {
    $Sdl3Dll = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\SDL3-3.4.14\lib\x86\SDL3.dll'
}

$EXIT_OK = 0
$EXIT_FAIL = 1
$EXIT_INVALID = 2

function Fail-Invalid([string] $msg) {
    Write-Output "UNGUELTIG: $msg"
    exit $EXIT_INVALID
}

foreach ($p in @($GameDir, $Exe, $Sdl3Dll)) {
    if (-not (Test-Path -LiteralPath $p)) { Fail-Invalid "Nicht gefunden: $p" }
}

$running = @(Get-Process -Name 'relive' -ErrorAction SilentlyContinue)
if ($running.Count -gt 0) {
    Fail-Invalid "Es laeuft bereits relive.exe (PID $($running.Id -join ', ')). Erst beenden."
}

$gameDirFull = (Resolve-Path -LiteralPath $GameDir).Path
$exeFull = (Resolve-Path -LiteralPath $Exe).Path
$runRoot = Join-Path (Split-Path -Parent $gameDirFull) 'netplay-run'

function New-RunDir([string] $name) {
    $dir = Join-Path $runRoot $name
    New-Item -ItemType Directory -Force -Path $dir | Out-Null

    foreach ($f in Get-ChildItem -LiteralPath $gameDirFull -File | Where-Object { $_.Extension -in '.lvl', '.ddv' }) {
        $target = Join-Path $dir $f.Name
        if (-not (Test-Path -LiteralPath $target)) {
            New-Item -ItemType HardLink -Path $target -Target $f.FullName | Out-Null
        }
    }
    foreach ($f in Get-ChildItem -LiteralPath $gameDirFull -File -Filter '*.ini') {
        Copy-Item -LiteralPath $f.FullName -Destination (Join-Path $dir $f.Name) -Force
    }
    Copy-Item -LiteralPath $exeFull -Destination (Join-Path $dir 'relive.exe') -Force
    Copy-Item -LiteralPath $Sdl3Dll -Destination (Join-Path $dir 'SDL3.dll') -Force

    # Frisches Log je Lauf: Es gehoert nur zu diesem Laufverzeichnis.
    $log = Join-Path $dir 'logs\myeasylog.log'
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    Get-ChildItem -LiteralPath $dir -File -Filter 'netplay-desync-*.log' | Remove-Item -Force
    return $dir
}

function Read-Log([string] $dir) {
    $log = Join-Path $dir 'logs\myeasylog.log'
    try { return @(Get-Content -LiteralPath $log -ErrorAction Stop) } catch { return @() }
}

function Start-Relive([string] $dir, [string] $argLine) {
    Write-Host "Starte in $dir : relive.exe $argLine"
    $proc = Start-Process -FilePath (Join-Path $dir 'relive.exe') -ArgumentList $argLine -WorkingDirectory $dir -WindowStyle $WindowStyle -PassThru
    $null = $proc.Handle # sonst liefert ExitCode spaeter nichts
    return $proc
}

function Stop-All($procs) {
    foreach ($p in $procs) {
        if ($p -and -not $p.HasExited) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }
    }
}

$hostDir = New-RunDir 'host'
$guestDir = New-RunDir 'guest'

$hostProc = Start-Relive $hostDir ("-host=$Port -netbatch -netexit_after=$Frames $HostArgs").Trim()
$hostStart = Get-Date

# Sitzungscode aus dem Host-Log
$code = $null
$deadline = (Get-Date).AddSeconds(60)
while (-not $code -and (Get-Date) -lt $deadline -and -not $hostProc.HasExited) {
    Start-Sleep -Milliseconds 250
    foreach ($line in Read-Log $hostDir) {
        if ($line -match 'NETPLAY-LOBBY role=host port=\d+ code=([A-Z0-9]{8})') { $code = $Matches[1] }
    }
}
if (-not $code) {
    Stop-All @($hostProc)
    Fail-Invalid "Kein Sitzungscode im Host-Log ($hostDir\logs\myeasylog.log). Host-Exit: $(if ($hostProc.HasExited) { $hostProc.ExitCode } else { 'laeuft' })"
}
Write-Output "Sitzungscode des Hosts: $code"

$wait = $GuestDelaySec - ((Get-Date) - $hostStart).TotalSeconds
if ($wait -gt 0) {
    Write-Output "Gast startet in $([int]$wait) s"
    Start-Sleep -Milliseconds ([int]($wait * 1000))
}

$guestProc = Start-Relive $guestDir ("-join=127.0.0.1:$Port -code=$code -netbatch -netexit_after=$Frames $GuestArgs").Trim()

# ---------------------------------------------------------------------------
# Trennung (Review Focus 2)
# ---------------------------------------------------------------------------
if ($KillGuestAfterSec -gt 0) {
    Start-Sleep -Seconds $KillGuestAfterSec
    if ($guestProc.HasExited) {
        Stop-All @($hostProc)
        Write-Output "FEHLER: Der Gast war schon beendet (Exit $($guestProc.ExitCode)), bevor er getrennt werden sollte."
        exit $EXIT_FAIL
    }
    Stop-Process -Id $guestProc.Id -Force
    $killedAt = Get-Date
    Write-Output "Gast per Stop-Process beendet."

    $null = $hostProc.WaitForExit(20000)
    if (-not $hostProc.HasExited) {
        Stop-All @($hostProc)
        Write-Output "FEHLER: Der Host laeuft 20 s nach der Trennung noch."
        exit $EXIT_FAIL
    }
    $elapsed = ((Get-Date) - $killedAt).TotalSeconds
    $hostLog = Read-Log $hostDir
    $lost = @($hostLog | Select-String -SimpleMatch 'Verbindung zum Mitspieler verloren.').Count -gt 0
    Write-Output ("Host-Exit {0} nach {1:N1} s, Meldung im Log: {2}" -f $hostProc.ExitCode, $elapsed, $lost)
    @($hostLog | Select-String -Pattern 'NETPLAY-(ERROR|SUMMARY)') | ForEach-Object { Write-Output "  host: $($_.Line.Trim())" }
    if ($hostProc.ExitCode -eq 4 -and $lost -and $elapsed -le 12) {
        Write-Output "OK: Trennung erkannt."
        exit $EXIT_OK
    }
    Write-Output "FEHLER: erwartet Exit 4, die Meldung und hoechstens 12 s."
    exit $EXIT_FAIL
}

# ---------------------------------------------------------------------------
# Normaler Lauf
# ---------------------------------------------------------------------------
$deadline = $hostStart.AddSeconds($TimeoutSec)
$timedOut = $false
while (-not ($hostProc.HasExited -and $guestProc.HasExited)) {
    if ((Get-Date) -ge $deadline) {
        $timedOut = $true
        Stop-All @($hostProc, $guestProc)
        break
    }
    Start-Sleep -Milliseconds 500
}

$ok = $true
if ($timedOut) {
    Write-Output "FEHLER: Zeitlimit von $TimeoutSec s ueberschritten, beide Prozesse beendet."
    $ok = $false
}

# Desync-Zeile, Desync-Dateien und Pruefsummen beider Seiten (Task 9)
$desync = @{}
$desyncFiles = @{}
$checksums = @{}
foreach ($side in @(@{ Name = 'host'; Dir = $hostDir }, @{ Name = 'guest'; Dir = $guestDir })) {
    $log = Read-Log $side.Dir
    $d = @($log | Select-String -Pattern 'NETPLAY-DESYNC simFrame=(\d+)' | Select-Object -First 1)
    $desync[$side.Name] = if ($d.Count -gt 0) { [int64]$d[0].Matches[0].Groups[1].Value } else { $null }
    $desyncFiles[$side.Name] = @(Get-ChildItem -LiteralPath $side.Dir -File -Filter 'netplay-desync-*.log')
    $cs = @{}
    foreach ($m in @($log | Select-String -Pattern 'NETPLAY-CHECKSUM simFrame=(\d+) hash=([0-9a-f]{16})')) {
        $cs[[int64]$m.Matches[0].Groups[1].Value] = $m.Matches[0].Groups[2].Value
    }
    $checksums[$side.Name] = $cs
}

foreach ($name in @('host', 'guest')) {
    if ($null -ne $desync[$name]) {
        Write-Output "${name}: NETPLAY-DESYNC simFrame=$($desync[$name]), Dateien: $(($desyncFiles[$name] | ForEach-Object { $_.FullName }) -join ', ')"
    }
}
$common = @($checksums['host'].Keys | Where-Object { $checksums['guest'].ContainsKey($_) } | Sort-Object)
$firstDiff = @($common | Where-Object { $checksums['host'][$_] -ne $checksums['guest'][$_] } | Select-Object -First 1)
Write-Output ("Pruefsummen an {0} gemeinsamen Frames, erste Abweichung: {1}" -f $common.Count, $(if ($firstDiff.Count) { "simFrame $($firstDiff[0])" } else { 'keine' }))

# ---------------------------------------------------------------------------
# Erwarteter Desync (-ExpectDesyncBy)
# ---------------------------------------------------------------------------
if ($ExpectDesyncBy -gt 0) {
    foreach ($side in @(@{ Name = 'host'; Proc = $hostProc }, @{ Name = 'guest'; Proc = $guestProc })) {
        $exitText = if ($side.Proc.HasExited) { $side.Proc.ExitCode } else { '-' }
        Write-Output "$($side.Name): Prozess-Exit $exitText"
        if (-not $side.Proc.HasExited -or $side.Proc.ExitCode -ne 3) {
            Write-Output "FEHLER: $($side.Name) endet nicht mit Exit 3."
            $ok = $false
        }
        if ($null -eq $desync[$side.Name]) {
            Write-Output "FEHLER: $($side.Name) loggt kein NETPLAY-DESYNC."
            $ok = $false
        }
        if ($desyncFiles[$side.Name].Count -eq 0) {
            Write-Output "FEHLER: $($side.Name) hat keine netplay-desync-*.log geschrieben."
            $ok = $false
        }
    }
    if ($ok) {
        if ($desync['host'] -ne $desync['guest']) {
            Write-Output "FEHLER: verschiedene Desync-Frames: host=$($desync['host']) guest=$($desync['guest'])."
            $ok = $false
        }
        elseif ($desync['host'] -gt $ExpectDesyncBy) {
            Write-Output "FEHLER: Desync erst an simFrame $($desync['host']), erwartet hoechstens $ExpectDesyncBy."
            $ok = $false
        }
    }
    if ($ok) {
        Write-Output "OK: beide Seiten melden den Desync an simFrame $($desync['host']) und enden mit Exit 3."
        exit $EXIT_OK
    }
    exit $EXIT_FAIL
}

# Review Focus 1: gleicher Zustand an simFrame 0, auch bei versetztem Start
if (-not $checksums['host'].ContainsKey([int64]0) -or -not $checksums['guest'].ContainsKey([int64]0)) {
    Write-Output "FEHLER: NETPLAY-CHECKSUM simFrame=0 fehlt (host: $($checksums['host'].ContainsKey([int64]0)), guest: $($checksums['guest'].ContainsKey([int64]0)))."
    $ok = $false
}
elseif ($checksums['host'][[int64]0] -ne $checksums['guest'][[int64]0]) {
    Write-Output "FEHLER: Pruefsumme an simFrame 0 verschieden: host=$($checksums['host'][[int64]0]) guest=$($checksums['guest'][[int64]0])."
    $ok = $false
}
else {
    Write-Output "Pruefsumme an simFrame 0 gleich: $($checksums['host'][[int64]0])"
}

$summary = @{}
$start = @{}
foreach ($side in @(@{ Name = 'host'; Dir = $hostDir; Proc = $hostProc }, @{ Name = 'guest'; Dir = $guestDir; Proc = $guestProc })) {
    $log = Read-Log $side.Dir
    $exitText = if ($side.Proc.HasExited) { $side.Proc.ExitCode } else { '-' }
    Write-Output "$($side.Name): Prozess-Exit $exitText"
    @($log | Select-String -Pattern 'NETPLAY-(INIT|LOBBY|STARTSESSION|SESSION-END|ERROR|DESYNC|SUMMARY)') | ForEach-Object { Write-Output "  $($_.Line.Trim())" }

    $s = @($log | Select-String -Pattern 'NETPLAY-SUMMARY role=(\w+) simFrames=(\d+) ticks=(\d+) inputHash=([0-9a-f]{16}) exit=(\d+)' | Select-Object -Last 1)
    if ($s.Count -eq 0) {
        Write-Output "FEHLER: keine NETPLAY-SUMMARY im Log von $($side.Name)."
        $ok = $false
        continue
    }
    $m = $s[0].Matches[0]
    $summary[$side.Name] = @{ simFrames = $m.Groups[2].Value; ticks = $m.Groups[3].Value; inputHash = $m.Groups[4].Value; exit = $m.Groups[5].Value }
    if ($m.Groups[5].Value -ne '0') {
        Write-Output "FEHLER: $($side.Name) meldet exit=$($m.Groups[5].Value)."
        $ok = $false
    }

    $st = @($log | Select-String -Pattern 'NETPLAY-STARTSESSION role=\w+ (.*)$')
    $start[$side.Name] = @($st | ForEach-Object { $_.Matches[0].Groups[1].Value })
}

if ($summary.ContainsKey('host') -and $summary.ContainsKey('guest')) {
    foreach ($k in @('simFrames', 'ticks', 'inputHash')) {
        if ($summary['host'][$k] -ne $summary['guest'][$k]) {
            Write-Output "FEHLER: $k unterscheidet sich: host=$($summary['host'][$k]) guest=$($summary['guest'][$k])."
            $ok = $false
        }
    }
}

$hostStarts = $start['host'] -join "`n"
$guestStarts = $start['guest'] -join "`n"
if (-not $hostStarts -or $hostStarts -ne $guestStarts) {
    Write-Output "FEHLER: StartSession fehlt oder unterscheidet sich zwischen Host und Gast."
    $ok = $false
}

if ($ok) {
    Write-Output "OK: beide Seiten gleich ($($summary['host'].simFrames) Frames, $($summary['host'].ticks) Takte, inputHash $($summary['host'].inputHash))."
    exit $EXIT_OK
}
exit $EXIT_FAIL
