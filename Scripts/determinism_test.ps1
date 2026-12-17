<#
.SYNOPSIS
    Prueft, ob eine aufgezeichnete Spielsitzung deterministisch wiederholbar ist.

.DESCRIPTION
    Spielt eine mit "relive.exe -record=<datei>" erzeugte Aufzeichnung ab und
    stellt fest, ob die Engine dabei auseinanderlaeuft.

    Die Engine stellt einen Desync an drei Stellen fest, und keine davon
    schreibt den entscheidenden Satz so ins Log, dass ein einzelnes Muster
    genuegt:

      * BaseGameAutoPlayer::Rng()   loggt "Rng de-sync! Expected x but got y"
                                    und ruft dann ALIVE_FATAL.
      * BasePlayer::ValidField()    loggt "Field <name> de-synced" - in AO mit
                                    Namen wie "xpos", nicht "field_A8_xpos".
      * Player::ValidateObjectStates() loggt bei abweichender Objektanzahl
                                    "Got x objects but expected y" und bei
                                    abweichendem Typ "Got x type but expected
                                    y". Diese beiden Meldungen enthalten die
                                    Zeichenfolge "de-sync" NICHT.

    Alle drei fuehren anschliessend zu ALIVE_FATAL, solange nicht
    "-ignore_desyncs" gesetzt ist (BaseGameAutoPlayer.cpp:279). Die Spec
    behauptete, ValidateObjectStates logge bloss und laufe weiter - das gilt
    nur mit diesem Schalter.

    Der Exit-Code von relive.exe taugt trotzdem nicht als Kriterium: ALIVE_FATAL
    zeigt zuerst eine modale Messagebox, der Prozess bleibt also stehen und
    liefert ueberhaupt keinen Code, bis jemand klickt. Entschieden wird
    deshalb anhand der Logdatei; der Exit-Code kann einen Lauf nur
    entwerten, nie bestaetigen.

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

.PARAMETER TimeoutSeconds
    Obergrenze fuer die Laufzeit von relive.exe. Notwendig, weil ALIVE_FATAL
    (Source/AliveLibCommon/Sys_common.cpp:10) zuerst eine MODALE Messagebox
    zeigt und erst danach abort() ruft. Ein Rng-Desync laesst das Spiel also
    in einem Dialog stehen, auf den niemand klickt - ohne Timeout wartet
    diese Messung endlos. Laeuft die Zeit ab, wird der Prozess beendet und
    das Log trotzdem ausgewertet: steht dort ein Desync, ist der Befund
    gueltig; steht keiner, war es ein Haenger und die Messung ist ungueltig.

.PARAMETER LogPath
    Nur fuer die Tests: ueberspringt den Spielstart und analysiert eine
    vorhandene Logdatei.

.PARAMETER RequirePlaybackOf
    Nur fuer die Tests: verlangt die Startnachweis-Zeile fuer diesen
    Dateinamen. Im normalen Lauf wird das intern gesetzt.

.PARAMETER SkipLogLines
    Nur fuer die Tests: ignoriert die ersten n Zeilen der Logdatei. Im
    normalen Lauf wird das intern auf den Stand vor dem Spielstart gesetzt,
    damit Meldungen aus frueheren Sitzungen nicht diesem Lauf zugeschrieben
    werden.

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

    [Parameter(ParameterSetName = 'Run')]
    [int] $TimeoutSeconds = 900,

    # Minimized: das Spielfenster nimmt keinen Fokus (Laeufe neben der Arbeit am selben Rechner).
    [Parameter(ParameterSetName = 'Run')]
    [ValidateSet('Normal', 'Minimized')]
    [string] $WindowStyle = 'Normal',

    [Parameter(Mandatory = $true, ParameterSetName = 'Analyze')]
    [string] $LogPath,

    [Parameter(ParameterSetName = 'Analyze')]
    [string] $RequirePlaybackOf,

    [Parameter(ParameterSetName = 'Analyze')]
    [int] $SkipLogLines = 0
)

$EXIT_OK      = 0
$EXIT_DESYNC  = 1
$EXIT_INVALID = 2

# Alle Formulierungen, mit denen die Engine einen Desync ins Log schreibt.
# "de-sync" allein genuegt nicht: die Meldungen aus
# Player::ValidateObjectStates() (AO/GameAutoPlayer.cpp:104 und 131) enthalten
# die Zeichenfolge nicht. Ohne sie wuerde ein Desync, der sich an der
# Objektanzahl oder am Objekttyp zeigt, nicht als Desync gemeldet, sondern als
# Zeitueberschreitung - der Dialog von ALIVE_FATAL steht dann im Weg.
$DESYNC_PATTERNS = @(
    'de-sync',              # "Rng de-sync!" und "Field <name> de-synced"
    'objects but expected', # abweichende Objektanzahl
    'type but expected'     # abweichender Objekttyp
)

# BasePlayer::Init() loggt das, sobald die Aufzeichnung geoeffnet ist.
$PLAYBACK_MARKER = 'Playing from'

# Kein Abschlussmarker im Log, und zwar nachgeprueft: AO/WinMain.cpp:97 loggt
# zwar "Main exit", sobald Game_Main_450050() zurueckkommt - aber der
# Menuepunkt "Quit" ruft direkt exit(0) (MainMenu.cpp:1638), der Code dahinter
# laeuft also nie. Die Zeile fehlt deshalb auch bei einem voellig regulaeren
# Spielende; sie zu verlangen wuerde jede korrekte Messung fuer ungueltig
# erklaeren. Ein Abbruch ist stattdessen am Exit-Code, am Timeout und an den
# LOG_ERROR-Zeilen unten erkennbar.

# Meldungen, die ein abgebrochenes Replay anzeigen.
#
# WICHTIG: Der Text von ALIVE_FATAL selbst landet NIE im Log - das Makro
# (Sys_common.cpp:10) zeigt nur eine Messagebox und ruft abort(). Am echten
# Binary nachgeprueft: bei einer unbrauchbaren Aufzeichnung endet das Log
# unmittelbar nach "Playing from <datei>", ohne jede Fehlerzeile. Nach
# "File version too old" oder "Wrong record type" zu suchen, waere also
# wirkungslos gewesen.
#
# Was tatsaechlich im Log steht, sind die LOG_ERROR-Zeilen, die manchen
# Fatals vorausgehen - etwa aus BasePlayer::ValidateNextTypeIs. Der
# Funktionsname steht in jeder Logzeile, deshalb genuegt er als Muster.
$FATAL_PATTERNS = @(
    'ValidateNextTypeIs'
)

$timedOut  = $false
$gameExit  = $null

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

    # -----------------------------------------------------------------------
    # Kein zweites relive.exe. Einmal passiert: waehrend der Messung lief noch
    # eine Aufzeichnungssitzung, hat weiter in dieselbe .rec-Datei geschrieben
    # (von 1,8 auf 4,5 MB) und in dieselbe Logdatei geloggt. Das Replay las
    # eine wachsende Datei, die Logzeilen zweier Prozesse lagen gemischt vor -
    # und der Lauf wurde als "kein Desync" gemeldet.
    #
    # Die Pruefung steht absichtlich hier, direkt vor dem Start, und nicht vor
    # der Argumentpruefung: ein falsches Argument soll auch dann als solches
    # gemeldet werden, wenn gerade ein Spiel laeuft.
    # -----------------------------------------------------------------------
    $running = @(Get-Process -Name 'relive' -ErrorAction SilentlyContinue)
    if ($running.Count -gt 0) {
        Write-Invalid "Es laeuft bereits relive.exe (PID $($running.Id -join ', ')). Zwei Instanzen teilen sich Logdatei und Aufzeichnung; die Messung waere nicht zuzuordnen. Erst das laufende Spiel beenden."
        exit $EXIT_INVALID
    }

    $LogPath           = Join-Path $gameDirFull 'logs\myeasylog.log'
    $RequirePlaybackOf = $engineArg

    # Stand der Logdatei vor dem Lauf merken, statt sie zu loeschen.
    # EasyLogging++ haengt an, also ist alles ab dieser Zeile unser Lauf.
    #
    # Geloescht wurde hier vorher - mit "-Force" und ohne Pruefung. Haelt ein
    # anderer Prozess die Datei, schlaegt das fehl, und der Lauf wurde dann
    # gegen ein Log aus mehreren Sitzungen ausgewertet, ohne dass es auffiel.
    # Der Versatz funktioniert auch bei gehaltener Datei.
    $SkipLogLines = 0
    if (Test-Path -LiteralPath $LogPath -PathType Leaf) {
        $SkipLogLines = @(Get-Content -LiteralPath $LogPath).Count
        Write-Output "Logdatei hat $SkipLogLines Zeilen aus frueheren Sitzungen; ausgewertet wird nur, was danach kommt."
    }

    $gameArgs = @("-play=$engineArg")
    if ($Fastest) { $gameArgs += '-fastest' }

    Write-Output "Starte: relive.exe $($gameArgs -join ' ')"
    Write-Output "        in $gameDirFull"

    $proc = Start-Process -FilePath $exe -ArgumentList $gameArgs -WorkingDirectory $gameDirFull -WindowStyle $WindowStyle -PassThru

    # Nicht "-Wait": ALIVE_FATAL zeigt eine modale Messagebox, bevor abort()
    # laeuft (Sys_common.cpp:10). Der Prozess bleibt bei einem Desync also
    # stehen, statt sich zu beenden. Deshalb wird waehrend des Laufs im Log
    # mitgelesen: taucht dort eine Desync-Meldung auf, ist der Befund da und
    # auf den Dialog zu warten bringt nichts mehr.
    $deadline = (Get-Date).AddSeconds($TimeoutSeconds)

    while (-not $proc.HasExited) {

        if ((Get-Date) -ge $deadline) {
            $timedOut = $true
            Write-Output "relive.exe laeuft nach $TimeoutSeconds s noch - wird beendet. Moeglicherweise steht ein ALIVE_FATAL-Dialog offen."
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            Start-Sleep -Milliseconds 500
            break
        }

        Start-Sleep -Seconds 3

        # Lesefehler sind hier zu erwarten, solange das Spiel schreibt, und
        # kein Grund zum Abbruch - beim naechsten Durchlauf nochmal.
        $peek = @()
        try { $peek = @(Get-Content -LiteralPath $LogPath -ErrorAction Stop) } catch { }

        if ($peek.Count -gt $SkipLogLines) {
            $fresh = @($peek | Select-Object -Skip $SkipLogLines)
            if (@($fresh | Select-String -Pattern $DESYNC_PATTERNS -SimpleMatch).Count -gt 0) {
                Write-Output "Desync im Log erkannt - relive.exe wird beendet, statt auf den Klick in den ALIVE_FATAL-Dialog zu warten."
                Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
                Start-Sleep -Milliseconds 500
                break
            }
        }
    }

    # Den Exit-Code nur lesen, wenn sich der Prozess selbst beendet hat -
    # sonst stammt er von uns. Er kann einen Lauf ohnehin nur entwerten,
    # nie bestaetigen (siehe Beschreibung oben).
    if ($proc.HasExited -and -not $timedOut) {
        $gameExit = $proc.ExitCode
        Write-Output "relive.exe beendet, Exit-Code $gameExit"
    }

    # Die Aufzeichnung darf sich waehrend des Laufs nicht veraendert haben.
    # Waechst sie, wird sie noch geschrieben - das Replay hat dann nur ein
    # Anfangsstueck gelesen und die Messung sagt nichts ueber das Ganze.
    $sizeAfter = (Get-Item -LiteralPath $replay).Length
    if ($sizeAfter -ne $size) {
        Write-Invalid "Die Aufzeichnung ist waehrend des Laufs von $size auf $sizeAfter Bytes gewachsen - sie wird noch geschrieben. Das Replay hat nur ein Anfangsstueck gelesen."
        exit $EXIT_INVALID
    }
}

# ---------------------------------------------------------------------------
# Logdatei auswerten
# ---------------------------------------------------------------------------

if (-not (Test-Path -LiteralPath $LogPath -PathType Leaf)) {
    Write-Invalid "Keine Logdatei gefunden: $LogPath"
    exit $EXIT_INVALID
}

# Nur die Zeilen dieses Laufs betrachten. Alles davor stammt aus frueheren
# Sitzungen und darf diesem Lauf nicht zugeschrieben werden - in keine der
# beiden Richtungen: ein alter Desync waere ein falscher Befund, ein altes
# "Playing from" ein falscher Startnachweis.
$allLines = @(Get-Content -LiteralPath $LogPath)

if ($SkipLogLines -gt 0 -and $allLines.Count -lt $SkipLogLines) {
    # Die Datei ist kuerzer als vorher: sie wurde ersetzt oder gekuerzt. Dann
    # ist der Versatz bedeutungslos und es wird alles ausgewertet.
    Write-Output "Hinweis: Logdatei ist kuerzer als vor dem Lauf, der Versatz wird verworfen."
    $SkipLogLines = 0
}

$lines   = if ($SkipLogLines -gt 0) { @($allLines | Select-Object -Skip $SkipLogLines) } else { $allLines }
$logText = $lines -join "`n"

if ($lines.Count -eq 0) {
    Write-Invalid "Die Logdatei hat durch diesen Lauf keine einzige Zeile dazubekommen ($LogPath). Das Spiel hat nicht geloggt - gemessen wurde nichts."
    exit $EXIT_INVALID
}

# Desync zuerst: ein echter Befund wiegt schwerer als ein spaeterer Abbruch.
$hits = @($lines | Select-String -Pattern $DESYNC_PATTERNS -SimpleMatch)

if ($hits.Count -gt 0) {
    Write-Output ""
    Write-Output "DESYNC festgestellt - $($hits.Count) Treffer:"
    foreach ($h in $hits) {
        Write-Output "  $($h.Line.Trim())"
    }
    exit $EXIT_DESYNC
}

# Ab hier sind alle Befunde "ungueltig" (Exit 2). Die Reihenfolge bestimmt
# nur, welche Begruendung ausgegeben wird - die konkreteste zuerst.

# Abbruchmeldungen: kein Desync, aber auch keine gueltige Messung.
foreach ($pattern in $FATAL_PATTERNS) {
    if ($logText -match [regex]::Escape($pattern)) {
        Write-Invalid "Das Replay ist abgebrochen: '$pattern' steht im Log ($LogPath)."
        exit $EXIT_INVALID
    }
}

# Zeitueberschreitung: stand oben ein Desync im Log, ist der Befund gueltig
# und ein haengender Dialog war nur dessen Folge - deshalb erst hier.
if ($timedOut) {
    Write-Invalid "relive.exe lief nach $TimeoutSeconds s noch und wurde beendet, ohne dass ein Desync oder ein Abbruch im Log steht. Der Lauf ist nicht zu Ende gekommen."
    exit $EXIT_INVALID
}

# Ein Fehlercode taugt nicht als Nachweis fuer "bestanden", wohl aber als
# Nachweis fuer "abgebrochen": abort() nach ALIVE_FATAL liefert einen.
if ($null -ne $gameExit -and $gameExit -ne 0) {
    Write-Invalid "relive.exe endete mit Exit-Code $gameExit, ohne dass ein Desync im Log steht. Der Lauf ist abgebrochen."
    exit $EXIT_INVALID
}

# Positiver Startnachweis: ohne ihn ist ein sauberes Log bedeutungslos.
if ($RequirePlaybackOf) {
    $expected = "$PLAYBACK_MARKER $RequirePlaybackOf"
    if ($logText -notmatch [regex]::Escape($expected)) {
        Write-Invalid "Kein Nachweis, dass das Replay angelaufen ist - die Zeile '$expected' fehlt im Log ($LogPath). Ein sauberes Log ohne gelaufenes Replay ist kein bestandener Test."
        exit $EXIT_INVALID
    }
}

Write-Output ""
Write-Output "OK: kein Desync in $LogPath"
exit $EXIT_OK
