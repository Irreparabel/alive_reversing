# Determinismus-Befund

**Stand: 26.11.2026** — Zwischenstand, **kein abschliessendes Go/No-Go.**
Grund steht unter „Was noch fehlt".

Dieses Dokument haelt fest, was gemessen wurde, womit, und was die Messung
*nicht* abdeckt. Es wird nach jedem Upstream-Rebase neu geschrieben.

## Das Messwerkzeug

`Scripts/determinism_test.ps1`, abgesichert durch
`Scripts/Tests/run_determinism_test_tests.ps1` (17 Faelle, alle gruen).

Exit-Codes: **0** kein Desync, **1** Desync, **2** Messung ungueltig.
Der dritte Wert ist der wichtigste: eine nicht stattgefundene Messung darf
nicht als Erfolg zaehlen.

### Warum nicht der Exit-Code von relive.exe

`ALIVE_FATAL` (`Source/AliveLibCommon/Sys_common.cpp:10`) zeigt **zuerst eine
modale Messagebox** und ruft erst danach `abort()`. Bei einem Desync bleibt der
Prozess also stehen und liefert ueberhaupt keinen Exit-Code, bis jemand klickt.
Der Code kann einen Lauf daher nur *entwerten*, nie *bestaetigen*. Entschieden
wird anhand der Logdatei; das Skript liest waehrend des Laufs mit und beendet
das Spiel, sobald eine Desync-Meldung erscheint.

### Die drei Formulierungen, mit denen die Engine einen Desync meldet

| Ort | Logzeile |
| --- | --- |
| `BaseGameAutoPlayer::Rng()` | `Rng de-sync! Expected x but got y` |
| `BasePlayer::ValidField()` | `Field xpos de-synced` (in AO `xpos`, nicht `field_A8_xpos` wie in AE) |
| `Player::ValidateObjectStates()` | `Got x objects but expected y` und `Got x type but expected y` |

**Die beiden letzten enthalten die Zeichenfolge `de-sync` nicht.** Ein Skript,
das nur darauf sucht, meldet einen Desync an Objektanzahl oder Objekttyp nicht
als solchen.

Alle drei fuehren anschliessend zu `ALIVE_FATAL`, solange nicht
`-ignore_desyncs` gesetzt ist (`BaseGameAutoPlayer.cpp:279`). Die Spec nahm an,
`ValidateObjectStates` logge bloss und laufe weiter — das gilt nur mit diesem
Schalter.

## Durchgefuehrte Messungen

Aufzeichnung `stufe1.rec`, 4.455.590 Bytes, 11.938 Frames.

```powershell
cd "C:\Users\alexz\Downloads\Oddworld Coop mod\relive-coop"
powershell -File Scripts\determinism_test.ps1 -ReplayFile "..\gamedata\stufe1.rec" -GameDir "..\gamedata"
powershell -File Scripts\determinism_test.ps1 -ReplayFile "..\gamedata\stufe1.rec" -GameDir "..\gamedata" -Fastest
```

| Variante | Laufzeit | Endframe | Desync-Zeilen | Exit |
| --- | --- | --- | --- | --- |
| normal | 6:44 | 11938 | 0 | 0 |
| `-fastest` | 0:29 | 11938 | 0 | 0 |

**Beide Zeitvarianten enden bei identischem Frame**, und zwar bei demselben
Frame, bei dem auch die Aufnahmesitzung endete. Der Strom wurde also
vollstaendig und mit gleicher Frame-Zahl reproduziert. Ein Unterschied zwischen
den Varianten — der auf Logik an der Wanduhr hingewiesen haette — ist nicht
aufgetreten.

### Eine verworfene Messung

Der erste Lauf meldete „kein Desync" und war wertlos: waehrend des Replays lief
noch die Aufzeichnungssitzung. Sie schrieb weiter in dieselbe `.rec`-Datei
(1,8 → 4,5 MB, das Replay las also nur ein Anfangsstueck) und in dieselbe
Logdatei. Das Skript verweigert eine Messung jetzt, wenn bereits `relive.exe`
laeuft, und erkennt eine waehrend des Laufs wachsende Aufzeichnung.

## Was tatsaechlich geprueft wird

Pro Frame vergleicht `Recorder::SaveObjectStates`
(`Source/AliveLibAO/GameAutoPlayer.cpp:22`):

- die **Objektanzahl** (ohne `LoadingFile`-Objekte),
- je Objekt den **Objekttyp**,
- und, nur fuer Objekte mit dem Flag `eIsBaseAliveGameObject_Bit6`, **sieben
  Felder**: `field_A8_xpos`, `field_AC_ypos`, `field_E8_LastLineYPos`,
  `field_FC_current_motion`, `field_FE_next_motion`,
  `field_E4_previous_motion`, `field_100_health`.

Fuer alle uebrigen Objekte wird ausser dem Typ **nichts** verglichen. Zustaende
von Tueren, Minen, Schaltern, Partikeln, Sligs oder Elum bleiben also
ungeprueft, solange sie sich nicht in Position, Motion oder Gesundheit eines
lebenden Objekts auswirken. Dazu kommt `Rng()`, das jeden Zufallswert
abgleicht — das ist die scharfe Klinge, weil fast jede Verhaltensabweichung
irgendwann die Zufallsfolge verschiebt.

## Vorbehalte

**1. Ladegrenzen sind von der Pruefung ausgenommen.**
`ResourceManager::LoadingLoop_41EAD0` ruft `DisableRecorder()`
(`Source/AliveLibAO/ResourceManager.cpp:542`). Waehrend eines Ladevorgangs wird
nichts aufgezeichnet und nichts verifiziert. Die Schleife hat ihren eigenen
Takt (`Odd_Sleep_48DD90`, `PSX_VSync`) und zaehlt keine Spielframes, Ladezeit
ist in der Frame-Zahl also unsichtbar. Wie gross dieses Loch war, laesst sich
aus dem Log **nicht** beziffern — dafuer fehlt die nominale Framerate der
Engine, die hier nicht belegt wurde. Ein „bestanden" ueber eine Ladegrenze
hinweg bedeutet deshalb weniger, als es aussieht.

**2. Der Inhalt dieser Aufzeichnung ist unbekannt.**
Die Sitzung enthaelt nachweislich **acht Attract-Modus-Demos**: 
`Menu::Loading_Update_47B870` loggt `loading Joy #` nur bei gesetztem
`gAttract_507698` (`MainMenu.cpp:2085`), und `DemoPlayback.cpp:41` ruft
`SaveGame::LoadFromMemory_459970` — acht Ladeschirme und acht Ladevorgaenge
passen genau zusammen. Das Spiel stand also laengere Zeit im Hauptmenue.

Wieviel echtes Spielgeschehen daneben aufgezeichnet wurde, **ob Abe gestorben
ist und ob ein Pfadwechsel stattfand, ist aus dem Log nicht zu belegen.** Die
34 Aufrufe von `Free_Resources_For_Camera_447170` zeigen Kamerawechsel, sagen
aber nicht, ob sie vom Spieler oder von den Demos kamen.

Positiv zu vermerken: die Attract-Demos sind selbst deterministische Replays
und wurden fehlerfrei validiert. Das ist ein echtes Signal fuer die Engine —
aber keines fuer Spielerhandeln.

**3. Die Spieleinstellungen verfaelschen die Messung nicht.**
`NewParseSettingsIni()` legt den Inhalt von `abe2.ini` in die Aufzeichnung und
stellt ihn beim Abspielen daraus wieder her (`RestoreFileBuffer`) — ausdruecklich
damit umgebundene Tasten keinen Desync ausloesen. Dass sich die Datei zwischen
Aufnahme und Replay geaendert hat, ist also unschaedlich.

## Befund

**Was belastbar feststeht:** Eine 11.938 Frames lange Sitzung mit acht
Attract-Demos und mehreren Ladegrenzen laeuft in beiden Zeitvarianten ohne eine
einzige Desync-Meldung durch und endet bei identischem Frame. Rng-Abgleich und
Objektvalidierung schlagen nirgends an.

**Was offen ist:** Spec 6.1 verlangt fuer Stufe 2 einen vollstaendigen
RuptureFarms-Pfad mit **mindestens einem Tod** und **mindestens einem
Pfadwechsel**. Beides ist in dieser Aufzeichnung nicht nachweisbar. Die Messung
deckt damit Stufe 1 nicht gezielt ab und Stufe 2 nicht.

**Go/No-Go: noch nicht entschieden.** Das Ergebnis ist ermutigend, ersetzt aber
die Messlatte nicht. Plan 3 (Netzwerk) bleibt gesperrt.

## Was noch fehlt

Zwei gezielte Aufzeichnungen, jede bei geschlossenem Spiel gemessen:

1. **Stufe 1** — neues Spiel, erster Bildschirm, einige Sekunden laufen,
   springen, sprechen, kein Tod, kein Bildschirmwechsel, dann ueber das
   Menue beenden. Kein Leerlauf im Hauptmenue, sonst laufen Attract-Demos mit.
2. **Stufe 2** — ein vollstaendiger RuptureFarms-Pfad bis zum Pfadwechsel, mit
   mindestens einem Tod und mindestens einem Pfadwechsel.

Beide jeweils normal und mit `-fastest` messen. Erst wenn Stufe 2 in beiden
Varianten besteht, wird hier ein Go eingetragen.
