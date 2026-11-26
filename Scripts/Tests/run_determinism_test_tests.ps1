# Tests fuer Scripts\determinism_test.ps1
#
# Warum ein Messskript eigene Tests braucht: Die Engine meldet Desyncs auf zwei
# verschiedenen Wegen. Rng() ruft abort(), der Prozess endet also mit einem
# Fehlercode. ValidateObjectStates() dagegen LOGGT nur und laeuft weiter - ein
# Messskript, das allein den Exit-Code von relive.exe prueft, wuerde einen
# echten Desync als "bestanden" melden. Genau das pruefen die Faelle hier.
#
# Reines PowerShell, keine Pester-Abhaengigkeit.
# Aufruf: powershell -NoProfile -File Scripts\Tests\run_determinism_test_tests.ps1

$here   = Split-Path -Parent $MyInvocation.MyCommand.Path
$script = Join-Path $here '..\determinism_test.ps1'
$fx     = Join-Path $here 'fixtures'

$passed = 0
$failed = 0

function Test-Case {
    param(
        [string]   $Name,
        [string[]] $ScriptArgs,
        [int]      $ExpectedExit,
        [string]   $MustContain
    )

    $out  = & powershell -NoProfile -File $script @ScriptArgs 2>&1
    $code = $LASTEXITCODE
    $text = ($out | Out-String)

    $problems = @()
    if ($code -ne $ExpectedExit) {
        $problems += "Exit-Code $code, erwartet $ExpectedExit"
    }
    if ($MustContain -and ($text -notmatch [regex]::Escape($MustContain))) {
        $problems += "Ausgabe enthaelt '$MustContain' nicht"
    }

    if ($problems.Count -eq 0) {
        "  OK    $Name"
        $script:passed++
    } else {
        "  FEHLT $Name"
        foreach ($p in $problems) { "          -> $p" }
        "          -> Ausgabe war: $($text.Trim())"
        $script:failed++
    }
}

"Tests fuer determinism_test.ps1"
""

# --- Analysefaelle: -LogPath ueberspringt den Spielstart und prueft eine Logdatei ---

Test-Case -Name 'saubere Logdatei ergibt 0' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'sauber.log')) `
          -ExpectedExit 0

Test-Case -Name 'Rng-Desync ergibt 1' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'rng_desync.log')) `
          -ExpectedExit 1

# Review Focus 1: ValidateObjectStates() loggt nur und bricht NICHT ab. Haette
# das Skript bloss den Exit-Code von relive.exe geprueft, waere dieser Fall als
# bestanden durchgegangen.
Test-Case -Name 'Field-Desync ergibt 1 (loggt nur, bricht nicht ab)' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'field_desync.log')) `
          -ExpectedExit 1

# Review Focus 1: Der Befund muss benennbar sein, sonst ist die Messung nicht
# auswertbar. Das betroffene Feld muss in der Ausgabe stehen.
Test-Case -Name 'Field-Desync benennt die betroffene Zeile' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'field_desync.log')) `
          -ExpectedExit 1 `
          -MustContain 'field_A8_xpos'

# "Messung ungueltig" muss von "bestanden" unterscheidbar sein, sonst zaehlt
# eine fehlgeschlagene Messung als Erfolg.
Test-Case -Name 'fehlende Logdatei ergibt 2 (ungueltig, nicht bestanden)' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'fehlt.log')) `
          -ExpectedExit 2

# --- Startnachweis: ein sauberes Log ohne gelaufenes Replay ist kein Erfolg ---
# BasePlayer::Init() loggt "Playing from <datei>" (BaseGameAutoPlayer.cpp:110).
# Lief das Replay nie an, ist das Log ebenfalls frei von Desync-Zeilen - ohne
# diesen positiven Nachweis waere das von einem echten Erfolg nicht
# unterscheidbar.
Test-Case -Name 'Log mit Startnachweis und ohne Desync ergibt 0' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'playback_ok.log'), '-RequirePlaybackOf', 'stufe1.rec') `
          -ExpectedExit 0

Test-Case -Name 'sauberes Log ohne Startnachweis ergibt 2' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'kein_playback.log'), '-RequirePlaybackOf', 'stufe1.rec') `
          -ExpectedExit 2

# Ein Replay, das mitten im Strom abbricht, hinterlaesst keine Desync-Zeile.
# Das ist kein Desync - aber auch keine gueltige Messung.
# Der Text von ALIVE_FATAL landet NIE im Log (Sys_common.cpp:10 zeigt nur eine
# Messagebox und ruft abort()) - am echten Binary nachgeprueft. Erkennbar ist
# ein Abbruch nur an der LOG_ERROR-Zeile, die ihm vorausgeht.
Test-Case -Name 'abgebrochenes Replay ergibt 2, nicht 0' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'abbruch_typ.log'), '-RequirePlaybackOf', 'stufe1.rec') `
          -ExpectedExit 2 `
          -MustContain 'ValidateNextTypeIs'

# Gegenprobe zum frueheren Fehlgriff: ein regulaeres Spielende hinterlaesst
# KEINEN Abschlussmarker im Log. Der Menuepunkt "Quit" ruft direkt exit(0)
# (MainMenu.cpp:1638), die Zeile "Main exit" (WinMain.cpp:97) dahinter laeuft
# nie. Ein Log ohne diese Zeile muss deshalb bestehen - sie zu verlangen
# haette jede korrekte Messung fuer ungueltig erklaert.
Test-Case -Name 'Log ohne "Main exit" besteht (Quit ruft exit(0))' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'kein_main_exit.log'), '-RequirePlaybackOf', 'stufe1.rec') `
          -ExpectedExit 0

# --- Zeilen aus frueheren Sitzungen ---
# Die Logdatei wird angehaengt, nicht ersetzt, und ein anderer Prozess kann sie
# halten - sie zu loeschen ist also keine verlaessliche Vorbereitung. Statt
# dessen wird der Stand vor dem Lauf gemerkt. Beide Richtungen zaehlen: ein
# alter Desync darf nicht als Befund gelten, und ein altes "Playing from" nicht
# als Startnachweis.
Test-Case -Name 'Desync aus frueherer Sitzung wird uebersprungen' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'alte_sitzung_dann_sauber.log'), '-RequirePlaybackOf', 'stufe1.rec', '-SkipLogLines', '2') `
          -ExpectedExit 0

Test-Case -Name 'ohne Versatz wird derselbe Desync gefunden' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'alte_sitzung_dann_sauber.log'), '-RequirePlaybackOf', 'stufe1.rec') `
          -ExpectedExit 1

# Ein Versatz bis ans Dateiende heisst: dieser Lauf hat nichts geloggt.
Test-Case -Name 'keine neuen Logzeilen ergibt 2' `
          -ScriptArgs @('-LogPath', (Join-Path $fx 'alte_sitzung_dann_sauber.log'), '-RequirePlaybackOf', 'stufe1.rec', '-SkipLogLines', '5') `
          -ExpectedExit 2

# --- Leerzeichen im Pfad ---
# ExtractNamePairArgument() (BaseGameAutoPlayer.cpp:18) liest das Argument nach
# "-play=" nur bis zum ersten Leerzeichen. Ein Pfad mit Leerzeichen kommt
# abgeschnitten an, die Engine bricht ab und das Log bleibt ohne Desync-Zeile -
# der Lauf sah damit wie "bestanden" aus. Hier liegt die Datei im GameDir, der
# relative Name enthaelt aber selbst ein Leerzeichen: nicht durchfuehrbar.
Test-Case -Name 'Leerzeichen im Replay-Namen ergibt 2' `
          -ScriptArgs @('-ReplayFile', (Join-Path $fx 'mit leer.rec'), '-GameDir', $fx) `
          -ExpectedExit 2 `
          -MustContain 'Leerzeichen'

# --- Review Focus 2: abgeschnittene Aufzeichnungsdatei ---
# Wird der Recorder-Prozess hart beendet, endet die .rec-Datei mitten im Strom.
# Das Replay laeuft dann kurz und sauber durch und sieht wie ein Erfolg aus,
# obwohl fast nichts geprueft wurde.
Test-Case -Name 'zu kleine Aufzeichnungsdatei ergibt 2' `
          -ScriptArgs @('-ReplayFile', (Join-Path $fx 'winzig.rec'), '-GameDir', $fx) `
          -ExpectedExit 2

""
"BESTANDEN: $passed/$($passed + $failed)"
if ($failed -gt 0) { exit 1 }
exit 0
