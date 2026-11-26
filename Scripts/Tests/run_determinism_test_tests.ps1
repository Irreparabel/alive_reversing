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
