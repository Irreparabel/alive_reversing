<#
.SYNOPSIS
    Prueft, ob eine aufgezeichnete Spielsitzung deterministisch wiederholbar ist.

.DESCRIPTION
    Spielt eine mit "relive.exe -record=<datei>" erzeugte Aufzeichnung ab und
    stellt fest, ob die Engine dabei auseinanderlaeuft.

    Die Engine meldet Desyncs auf zwei verschiedenen Wegen:
      * BaseGameAutoPlayer::Rng()      ruft ALIVE_FATAL -> abort(). Der Prozess
                                       endet mit einem Fehlercode.
      * BasePlayer::ValidField()       LOGGT nur ("Field <name> de-synced") und
                                       laeuft weiter. Der Exit-Code bleibt 0.

    Deshalb wird NICHT der Exit-Code von relive.exe als Kriterium benutzt,
    sondern die Logdatei. Ein Skript, das bloss den Exit-Code prueft, meldet
    einen ValidateObjectStates-Desync als "bestanden".

    Umgekehrt genuegt "keine Desync-Zeile im Log" aber auch nicht: lief das
    Replay nie an, ist das Log ebenfalls sauber. Darum wird ein positiver
    Startnachweis verlangt - BasePlayer::Init() loggt "Playing from <datei>"
    (Source/AliveLibCommon/BaseGameAutoPlayer.cpp:110). Fehlt diese Zeile,
    gilt die Messung als ungueltig, nicht als bestanden.

    Logpfad: <GameDir>\logs\myeasylog.log (EasyLogging++-Standard, am
    laufenden Spiel verifiziert).

.PARAMETER ReplayFile
    Die abzuspielende Aufzeichnung.

.PARAMETER GameDir
    Das Spielverzeichnis mit relive.exe und den Spieldaten.

.PARAMETER Fastest
    Gibt "-fastest" an relive.exe weiter (hebt die FPS-Begrenzung auf).
    Beide Varianten sollten gemessen werden: haengt irgendwo Logik an der
    Wanduhr, weichen die Ergebnisse voneinander ab.

.PARAMETER MinRecordBytes
    Mindestgroesse der Aufzeichnung. Wird der Recorder-Prozess hart beendet,
    endet die Datei mitten im Strom; das Replay laeuft dann kurz und sauber
    durch und sieht wie ein Erfolg aus, obwohl fast nichts geprueft wurde.
    Eine zu kleine Datei gilt daher als ungueltige Messung, nicht als Erfolg.

.PARAMETER LogPath
    Nur fuer die Tests: ueberspringt den Spielstart und analysiert eine
    vorhandene Logdatei.

.PARAMETER RequirePlaybackOf
    Nur fuer die Tests: verlangt die Startnachweis-Zeile fuer diesen
    Dateinamen. Im normalen Lauf wird das intern gesetzt.

.OUTPUTS
    Exit-Code 0 = kein Desync festgestellt
    Exit-Code 1 = Desync festgestellt
    Exit-Code 2 = Messung ungueltig (Datei fehlt oder zu klein, Pfad fuer die
                  Engine nicht uebergebbar, relive.exe nicht gefunden, keine
                  Logdatei entstanden, Replay nie angelaufen)

    "Ungueltig" ist absichtlich von "bestanden" unterscheidbar: sonst zaehlt
    eine fehlgeschlagene Messung als Erfolg.
#>
[CmdletBinding(DefaultParameterSetName = 'Run')]
param(
    [Parameter(Mandatory = $true, ParameterSetName = 'Run')]
    [string] $ReplayFile,

    [Parameter(Mandatory = $true, ParameterSetName = 'Run')]
    [string] $GameDir,

    [Parameter(ParameterSetName = 'Run')]
    [switch] $Fastest,

    [Parameter(ParameterSetName = 'Run')]
    [int] $MinRecordBytes = 4096,

    [Parameter(Mandatory = $true, ParameterSetName = 'Analyze')]
    [string] $LogPath,

    [Parameter(ParameterSetName = 'Analyze')]
    [string] $RequirePlaybackOf
)

$EXIT_OK      = 0
$EXIT_DESYNC  = 1
$EXIT_INVALID = 2

# Beide Formulierungen der Engine sind abgedeckt: "Rng de-sync!" und
# "Field <name> de-synced" enthalten beide "de-sync".
$DESYNC_PATTERN = 'de-sync'

# BasePlayer::Init() loggt das, sobald die Aufzeichnung geoeffnet ist.
$PLAYBACK_MARKER = 'Playing from'

# Meldungen, die bedeuten: das Replay ist nicht angelaufen oder unterwegs
# abgebrochen. Kein Desync - aber auch kein bestandener Test.
$FATAL_PATTERNS = @(
    'open play back file for reading',
    'File version too old, new or corrupted data',
    'Wrong record type',
    'Read U32 failed'
)

function Write-Invalid {
    param([string] $Reason)
    Write-Output "UNGUELTIG: $Reason"
    Write-Output "Die Messung hat nicht stattgefunden - das ist kein bestandener Test."
}

# ---------------------------------------------------------------------------
# Spiel starten, falls keine fertige Logdatei vorgegeben wurde
# ---------------------------------------------------------------------------

if ($PSCmdlet.ParameterSetName -eq 'Run') {

    if (-not (Test-Path -LiteralPath $ReplayFile -PathType Leaf)) {
        Write-Invalid "Aufzeichnung nicht gefunden: $ReplayFile"
        exit $EXIT_INVALID
    }

    $replay = (Resolve-Path -LiteralPath $ReplayFile).Path
    $size   = (Get-Item -LiteralPath $replay).Length

    if ($size -lt $MinRecordBytes) {
        Write-Invalid "Aufzeichnung ist nur $size Bytes gross (Minimum $MinRecordBytes). Vermutlich wurde der Recorder hart beendet und die Datei ist abgeschnitten."
        exit $EXIT_INVALID
    }

    if (-not (Test-Path -LiteralPath $GameDir -PathType Container)) {
        Write-Invalid "Spielverzeichnis nicht gefunden: $GameDir"
        exit $EXIT_INVALID
    }

    $gameDirFull = (Resolve-Path -LiteralPath $GameDir).Path

    # -----------------------------------------------------------------------
    # Pfad fuer die Engine bestimmen.
    #
    # ExtractNamePairArgument() in Source/AliveLibCommon/BaseGameAutoPlayer.cpp
    # liest das Argument nach "-play=" nur bis zum ersten LEERZEICHEN
    # (Zeile 18: while (*pArgIter && *pArgIter != ' ')). Anfuehrungszeichen
    # helfen nicht, sie landen im Pfad. Unser Projektpfad enthaelt
    # Leerzeichen ("Oddworld Coop mod"), ein absoluter Pfad kommt also
    # abgeschnitten an - die Engine bricht ab und das Log bleibt ohne
    # Desync-Zeile. Genau dieser Fall sah vorher wie "bestanden" aus.
    #
    # Deshalb: liegt die Aufzeichnung im Spielverzeichnis, wird nur der
    # relative Name uebergeben (das Arbeitsverzeichnis ist das
    # Spielverzeichnis). Bleibt ein Leerzeichen uebrig, ist die Messung
    # nicht durchfuehrbar und das wird gesagt, statt sie zu faelschen.
    # -----------------------------------------------------------------------
    $engineArg = $replay
    if ($engineArg -match ' ') {
        $prefix = $gameDirFull.TrimEnd('\') + '\'
        if ($replay.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
            $engineArg = $replay.Substring($prefix.Length)
        }
    }

    if ($engineArg -match ' ') {
        Write-Invalid "Der Pfad enthaelt ein Leerzeichen und ist der Engine nicht uebergebbar: '$engineArg'. ExtractNamePairArgument() (BaseGameAutoPlayer.cpp:18) liest das Argument nach -play= nur bis zum ersten Leerzeichen. Die Aufzeichnung muss im Spielverzeichnis liegen und darf kein Leerzeichen im Namen haben."
        exit $EXIT_INVALID
    }

    $exe = Join-Path $gameDirFull 'relive.exe'

    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
        Write-Invalid "relive.exe nicht gefunden in: $gameDirFull"
        exit $EXIT_INVALID
    }

    $LogPath           = Join-Path $gameDirFull 'logs\myeasylog.log'
    $RequirePlaybackOf = $engineArg

    # Alte Logdatei entfernen. Sonst koennte ein Desync aus einem frueheren
    # Lauf gefunden und diesem zugeschrieben werden.
    if (Test-Path -LiteralPath $LogPath) {
        Remove-Item -LiteralPath $LogPath -Force
    }

    $gameArgs = @("-play=$engineArg")
    if ($Fastest) { $gameArgs += '-fastest' }

    Write-Output "Starte: relive.exe $($gameArgs -join ' ')"
    Write-Output "        in $gameDirFull"

    $proc = Start-Process -FilePath $exe -ArgumentList $gameArgs -WorkingDirectory $gameDirFull -PassThru -Wait

    # Der Exit-Code wird protokolliert, aber NICHT als Kriterium benutzt -
    # siehe Beschreibung oben.
    Write-Output "relive.exe beendet, Exit-Code $($proc.ExitCode)"
}

# ---------------------------------------------------------------------------
# Logdatei auswerten
# ---------------------------------------------------------------------------

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    Write-Invalid "Keine Logdatei gefunden: $LogPath"
    exit $EXIT_INVALID
}

$logText = Get-Content -LiteralPath $LogPath -Raw
if ($null -eq $logText) { $logText = '' }

# Desync zuerst: ein echter Befund wiegt schwerer als ein spaeterer Abbruch.
$hits = Select-String -LiteralPath $LogPath -Pattern $DESYNC_PATTERN -SimpleMatch

if ($hits) {
    Write-Output ""
    Write-Output "DESYNC festgestellt - $($hits.Count) Treffer:"
    foreach ($h in $hits) {
        Write-Output "  Zeile $($h.LineNumber): $($h.Line.Trim())"
    }
    exit $EXIT_DESYNC
}

# Positiver Startnachweis: ohne ihn ist ein sauberes Log bedeutungslos.
if ($RequirePlaybackOf) {
    $expected = "$PLAYBACK_MARKER $RequirePlaybackOf"
    if ($logText -notmatch [regex]::Escape($expected)) {
        Write-Invalid "Kein Nachweis, dass das Replay angelaufen ist - die Zeile '$expected' fehlt im Log ($LogPath). Ein sauberes Log ohne gelaufenes Replay ist kein bestandener Test."
        exit $EXIT_INVALID
    }
}

# Abbruchmeldungen: kein Desync, aber auch keine gueltige Messung.
foreach ($pattern in $FATAL_PATTERNS) {
    if ($logText -match [regex]::Escape($pattern)) {
        Write-Invalid "Das Replay ist abgebrochen: '$pattern' steht im Log ($LogPath)."
        exit $EXIT_INVALID
    }
}

Write-Output ""
Write-Output "OK: kein Desync in $LogPath"
exit $EXIT_OK
