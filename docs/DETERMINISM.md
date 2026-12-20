# Determinismus-Befund

**Stand: 28.11.2026** — Stufe 1 und Stufe 2 **bestanden**.
**Go/No-Go: GO.** Plan 3 (Netzwerk) ist freigegeben. Die Vorbehalte, die das Go
nicht ausraeumt, stehen unter „Was das Go nicht abdeckt" — sie sind zu lesen,
bevor jemand daraus Sicherheit ableitet.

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

## Die Wegediagnose (COOPDIAG)

Bildschirm- und Pfadwechsel waren im Log **nicht sichtbar**. Beide blinden
Flecken liegen in `Source/AliveLibAO/Map.cpp`:

1. **Der gewoehnliche Bildschirmwechsel loggt nichts.**
   `Map::ScreenChange_Common` ruft bei `eSliceCam_1`
   `Handle_PathTransition_444DD0`, und das sucht eine
   `TlvTypes::PathTransition_1`-TLV an Abes Position (`Map.cpp:443`). Liegt keine
   dort — der Normalfall beim Schritt in den Nachbarbildschirm — laeuft der
   `else`-Zweig, der bloss den Kameraindex weiterzaehlt. Keine Logzeile.
2. **Der programmatische Pfadwechsel loggt auch nichts.** Tueren, Lifte, Skripte
   und FMV-Uebergaenge gehen nicht ueber die TLV, sondern ueber
   `Map::SetActiveCam_444660` → `eInstantChange_2` → `GoTo_Camera_445050`.
   `VOnPathTransition_401470` wird dabei **nie** gerufen.

Die frueher hier behauptete Beweiskraft von „keine `path trans`-Zeile im Log" war
damit in beide Richtungen falsch: sie belegt weder, dass Abe auf einem
Bildschirm blieb, noch dass kein Pfadwechsel stattfand.

**Behoben durch drei `LOG_INFO`-Zeilen mit dem Praefix `COOPDIAG`**, je eine an
jeder der drei Stellen, an denen die Kamera wechseln kann:

| Zeile | Bedeutung |
| --- | --- |
| `COOPDIAG CameraStep` | Bildschirmwechsel innerhalb desselben Pfades, mit Richtung |
| `COOPDIAG PathChange` | echter Pfadwechsel ueber eine `PathTransition`-TLV |
| `COOPDIAG SetActiveCam` | programmatischer Wechsel, mit Level/Pfad/Kamera vorher und nachher |

Jede Zeile nennt Level, Pfad und Kamera, der Weg einer Sitzung ist damit
vollstaendig rekonstruierbar. Die Aenderung ist rein diagnostisch — sie fasst
keinen Zustand an und verschiebt keinen Zufallswert.

**Nachgewiesen unschaedlich:** Mit der instrumentierten Fassung wurden beide
bereits vorhandenen Aufzeichnungen erneut abgespielt, in beiden Zeitvarianten,
alle Laeufe Exit 0 ohne Desync. Die Aufzeichnungen sind dabei bitgleich
geblieben. Alte Aufnahmen bleiben also gueltig und koennen nachtraeglich
ausgewertet werden — genau das hat die Inhaltsfrage unten entschieden, ohne eine
weitere Aufnahme zu verlangen.

```powershell
cd "C:\Users\alexz\Downloads\Oddworld Coop mod\relive-coop"
powershell -File Scripts\determinism_test.ps1 -ReplayFile "..\gamedata\stufe1.rec" -GameDir "..\gamedata"
powershell -File Scripts\determinism_test.ps1 -ReplayFile "..\gamedata\stufe1.rec" -GameDir "..\gamedata" -Fastest
```

| Variante | Laeufe | Laufzeit | Desync-Zeilen | Exit |
| --- | --- | --- | --- | --- |
| normal | 3 | 34 s | 0 | 0 |
| `-fastest` | 3 | 7 s | 0 | 0 |

Alle sechs Laeufe mit Startnachweis `Playing from stufe1.rec`
(`BaseGameAutoPlayer.cpp:110`), alle ohne eine einzige Desync-Meldung.
`-fastest` ist nachweislich wirksam (7 s statt 34 s, jeweils inklusive rund 5 s
Prozessstart) und **aendert das Ergebnis nicht** — der Hinweis auf Logik an der
Wanduhr, den Review Focus 3 gesucht hat, ist nicht aufgetreten.

**Die Aufzeichnung ist nach allen sechs Replays bitgleich** (SHA-256
`e96e34da4f4bc390de32f6fc08d2489a6caa37f7193f867430ee25e16ae769c0`, identisch
mit der Sicherung von vor der ersten Messung). Das Replay schreibt also nicht in
die Aufzeichnung.

## Durchgefuehrte Messungen

### Stufe 1 — bestanden

Aufzeichnung `stufe1.rec`, 341.938 Bytes, Aufnahmesitzung 27.11.2026
23:55:36–23:56:36 (60 s Wanduhr). Gesichert als
`recordings/stufe1-2026-11-27-2356.rec`.

**Inhalt belegt:** Der Spieler bestaetigt, ein neues Spiel gestartet und Abe
bewegt zu haben. Das Log der Aufnahmesitzung enthaelt **keine** der Marker, die
Stufe 1 ausschliessen wuerden:

| Marker | Bedeutung | Treffer |
| --- | --- | --- |
| `loading Joy #` | Attract-Modus-Demo (`MainMenu.cpp:2085`) | 0 |
| `VOnPathTransition` | Pfadwechsel | 0 |
| `SaveGame::LoadFromMemory` | Spielstand-Laden, u.a. nach Tod | 0 |
| `Free_Resources_For_Camera` | Kamerawechsel | 0 |
| `ERROR` | — | 0 |

**Der Weg der Sitzung, mit der Wegediagnose nachtraeglich ausgelesen:**

```
SetActiveCam  level -1 path -1 cam -1  ->  level 0 path 1 cam 10     (Start)
SetActiveCam  level 0 path 1 cam 10    ->  level 0 path 1 cam 1      (Intro-FMV)
SetActiveCam  level 0 path 1 cam 1     ->  level 0 path 1 cam 21     (Menue)
SetActiveCam  level 0 path 1 cam 21    ->  level 1 path 15 cam 1     (Neues Spiel)
SetActiveCam  level 1 path 15 cam 1    ->  level 0 path 1 cam 1      (Beenden)
```

Level 1 ist `eRuptureFarms_1` (`Source/AliveLibAO/PathData.hpp:13`). Dazwischen
steht **kein einziges `CameraStep` und kein `PathChange`**: Abe hat die
Startkamera des Pfades 15 nie verlassen.

Damit ist Stufe 1 nicht bloss behauptet, sondern Punkt fuer Punkt belegt: ein
Bildschirm, kein Tod, kein Bildschirmwechsel, kein Attract-Modus — genau der
Fall, den Spec 6.1 als Minimum beschreibt.

Nur einer dieser Marker taugt als Negativnachweis, naemlich
`SaveGame::LoadFromMemory_459970`: er wird vom `[ENTER]`/`[EXIT]`-Tracing erfasst
(`Source/AliveLibCommon/logger.hpp:87`), das bedingungslos schreibt. **Kein Tod
bleibt unprotokolliert.** Nur zwei Funktionen des Spiels sind so instrumentiert —
diese und `Input_InitJoyStick_460080`.

Fuer Bildschirm- und Pfadwechsel gab es **ueberhaupt keinen** brauchbaren Marker.
Das ist in dieser Messreihe zweimal schiefgegangen und war der Grund fuer vier
unbrauchbare Aufnahmeversuche; die Diagnose steht im naechsten Abschnitt.

### Die Frame-Zahl ist hier nicht messbar

Fuer diese Aufzeichnung laesst sich **kein Endframe angeben**, aus zwei Gruenden:

1. Kein Logeintrag des Replays nennt `gnFrame`. Die Frame-Nummern in frueheren
   Messungen stammten aus beilaeufigen `PlatformBase::VAdd/VRemove`-Zeilen; eine
   ruhige Ein-Bildschirm-Sitzung erzeugt keine davon.
2. Aus der Dateigroesse ist sie nicht zu rechnen: `Recorder::SaveObjectStates`
   (`Source/AliveLibAO/GameAutoPlayer.cpp:22`) schreibt pro Frame eine
   **variable** Menge — Objektanzahl plus je Objekt Typ und Flag, und nur fuer
   lebende Objekte zusaetzlich sieben Felder.

Dass der Strom vollstaendig abgespielt wurde, stuetzt sich deshalb auf Indizien:
beide Varianten laufen ohne Desync bis zum regulaeren Prozessende durch, und die
Laufzeit des Normallaufs passt zur Aufnahmedauer.

### Stufe 2 — bestanden

Entscheidende Aufzeichnung: `stufe2.rec`, 3.027.844 Bytes, Aufnahmesitzung
28.11.2026 01:11:03–01:14:14 (191 s Wanduhr). Gesichert als
`recordings/stufe2-2026-11-28-0114.rec`, SHA-256
`c026bdfb149cc767fe92c585c6b7d714550bbdaf24ef8b858997a43e76371d74`, nach beiden
Replays bitgleich.

| Variante | Laufzeit | Bildschirmwechsel | Pfadwechsel | Tode | Desync | Exit |
| --- | --- | --- | --- | --- | --- | --- |
| normal | 194 s | 18 | 2 | 3 | 0 | 0 |
| `-fastest` | 19 s | 18 | 2 | 3 | 0 | 0 |

**Der Weg, und auf die Reihenfolge kommt es an:**

```
SetActiveCam  level 0 path 1  cam 21  ->  level 1 path 15 cam 1    (Spielstart)
CameraStep    Pfad 15: 1 -> 2 -> 9 -> 10 -> 3 -> 4 -> 5 -> 6 -> 7
SetActiveCam  level 1 path 15 cam 7   ->  level 1 path 15 cam 4
CameraStep    Pfad 15: 4 -> 5 -> 6 -> 7, dann abwaerts auf 8
SetActiveCam  level 1 path 15 cam 8   ->  level 1 path 16 cam 1    PFADWECHSEL 1
CameraStep    Pfad 16: 1 -> 4 -> 2 -> 3
TOD           LoadFromMemory, Ruecksetzung auf Pfad 16 Kamera 5     TOD NACH WECHSEL 1
TOD           LoadFromMemory, Ruecksetzung auf Pfad 16 Kamera 5     TOD NACH WECHSEL 1
CameraStep    Pfad 16: 5 -> 6
PathChange    level 1 path 16 cam 7   ->  level 1 path 18 cam 10    PFADWECHSEL 2
TOD           LoadFromMemory, Ruecksetzung auf Pfad 18 Kamera 10    TOD NACH WECHSEL 2
SetActiveCam  level 1 path 18 cam 10  ->  level 0 path 1 cam 1      (Beenden)
```

Damit ist die Anforderung aus Spec 6.1 nicht nur formal erfuellt, sondern in
ihrer schaerfsten Form:

- **Beide Pfadwechsel-Mechanismen** des Spiels sind abgedeckt — der
  programmatische ueber `SetActiveCam_444660` (Pfad 15 → 16) und der
  TLV-gesteuerte ueber `Handle_PathTransition_444DD0` (Pfad 16 → 18). Die Spec
  verlangt nur einen Pfadwechsel.
- **Nach jedem der beiden Wechsel stirbt Abe**, zweimal in Pfad 16 und einmal in
  Pfad 18. Damit ist belegt, dass der Spielstand, der *beim Pfadwechsel*
  entsteht, im Replay derselbe ist — der Fall, auf den es im Netzwerkbetrieb
  ankommt und der in allen frueheren Aufnahmen fehlte.
- **Beide Zeitvarianten reproduzieren dieselbe Ereignisfolge**, Kamera fuer
  Kamera, Tod fuer Tod, in identischer Reihenfolge. Nicht „es ist nichts
  aufgefallen", sondern: derselbe Weg, nachweislich nachgelaufen.
- `-fastest` ist dabei zehnmal schneller (19 s gegen 194 s) und aendert nichts.
  Logik an der Wanduhr, die Review Focus 3 gesucht hat, gibt es nicht.

### Die uebrigen Aufzeichnungen

Alle unter `recordings/` gesichert. Zwei stuetzen den Befund zusaetzlich, der
Rest ist Messreihen-Historie.

| Sitzung | Datei | Groesse | Tode | Bildwechsel | Pfadwechsel | Messung |
| --- | --- | --- | --- | --- | --- | --- |
| 00:19:03–00:19:52 | `stufe1b-…-0019.rec` | 603.020 | 1 | ? | ? | nicht gemessen |
| 00:20:10–00:21:19 | `stufe2-…-0021.rec` | 763.208 | 1 | ? | ? | beide Varianten Exit 0 |
| 00:33:54–00:34:53 | `stufe2-…-0034.rec` | 740.756 | 2 | ? | ? | beide Varianten Exit 0 |
| 00:44:24–00:46:56 | `stufe2-…-0046.rec` | 3.116.008 | 2 | 17 | 0 | beide Varianten Exit 0 |
| 00:59:18–01:02:44 | `stufe2-…-0102.rec` | 3.892.402 | 0 | 26 | 2 | beide Varianten Exit 0 |
| **01:11:03–01:14:14** | **`stufe2-…-0114.rec`** | **3.027.844** | **3** | **18** | **2** | **beide Varianten Exit 0** |

Die Fragezeichen stehen fuer Aufnahmen, die vor der Wegediagnose gemessen
wurden. Insgesamt **elf Replay-Laeufe ueber sechs Aufzeichnungen, alle Exit 0,
keine einzige Desync-Meldung.** Die 00:19-Sitzung ging versehentlich nach
`stufe1.rec` und hat die gemessene Stufe-1-Datei ueberschrieben; sie wurde aus
`recordings/stufe1-2026-11-27-2356.rec` zurueckgelegt.

**Offene Beobachtung:** Das Ruecksetzungsmuster
`SetActiveCam level 1 path 15 cam 7 → cam 4` tritt in zwei Aufnahmen **ohne**
begleitendes `LoadFromMemory` auf, in einer anderen dasselbe Muster **mit**.
Was dort die Kamera zuruecksetzt, ist nicht geklaert; ein Tod ist es nach dem
Argument oben nicht. Fuer den Befund ohne Belang, als Beobachtung festgehalten.

### Die Ladegrenzen-Frage laesst sich so nicht beantworten (Vorbehalt 1)

Der Versuch, das Loch ueber Wanduhr-Verhaeltnisse zu beziffern, ist
gescheitert, und das gehoert hier festgehalten, damit es niemand wiederholt:

| Aufzeichnung | Sitzung | Replay normal | Verhaeltnis |
| --- | --- | --- | --- |
| Stufe 1 (keine Ladegrenze) | 60 s | 34 s | 0,57 |
| Stufe 2 (ein Spielstand-Ladevorgang) | 69 s | 71 s | 1,03 |

Die Hypothese „die Differenz ist nicht aufgezeichnete Ladezeit" sagt fuer
Stufe 2 das **kleinere** Verhaeltnis vorher, gemessen wird das groessere. Die
Differenz wird also von etwas anderem dominiert — am plausibelsten der
Intro-FMV-Zeit, die davon abhaengt, wie schnell der Spieler wegdrueckt, und die
in der Stufe-1-Sitzung deutlich laenger war. Dazu kommt der Mehraufwand des
Messskripts, der in beiden Laufzeiten mitzaehlt und nicht quantifiziert ist.

**Folge:** Die Groesse des Ladegrenzen-Lochs bleibt unbeziffert. Step 5 braucht
ein anderes Verfahren als den Vergleich von Wanduhrzeiten — und solange es
keines gibt, bleibt Vorbehalt 1 qualitativ.

### Eine verworfene Messung (26.11.2026)

Der erste Lauf ueberhaupt meldete „kein Desync" und war wertlos: waehrend des
Replays lief noch die Aufzeichnungssitzung. Sie schrieb weiter in dieselbe
`.rec`-Datei (1,8 → 4,5 MB, das Replay las also nur ein Anfangsstueck) und in
dieselbe Logdatei. Das Skript verweigert eine Messung jetzt, wenn bereits
`relive.exe` laeuft, und erkennt eine waehrend des Laufs wachsende Aufzeichnung.
Die Bitgleichheit der Stufe-1-Datei ueber sechs Replays bestaetigt die Diagnose
nachtraeglich: das Replay selbst war nie die Ursache.

### Zwei verworfene Aufzeichnungen (26. und 27.11.2026)

Zwei Sitzungen waren von **Attract-Modus-Demos** durchsetzt (je acht,
`loading Joy # 0` bis `# 7`) und als Stufen-Nachweis unbrauchbar. Bleibt das
Hauptmenue im Leerlauf, laedt `MainMenu.cpp:1479-1483` im Zweig „Play a demo"
die Dateien `PLAYBK%02d.JOY` und spielt sie ab; Frame-Zahl und Dateigroesse
wachsen, ohne dass Spielerhandeln dahinterstuende. Die Zeile `loading Joy #`
wird ausschliesslich unter `gAttract_507698` geschrieben (`MainMenu.cpp:2085`)
und ist damit der sichere Nachweis einer verseuchten Aufzeichnung.

Positiv zu vermerken: die Attract-Demos sind selbst deterministische Replays und
wurden in beiden Zeitvarianten fehlerfrei validiert — ueber 11.938 Frames mit
mehreren Ladegrenzen und acht Spielstand-Ladevorgaengen. Das ist ein echtes
Signal fuer die Engine, nur keines fuer Spielerhandeln.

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

## Methodische Vorbehalte

Diese drei betreffen das Messverfahren selbst. Was der Befund inhaltlich **nicht**
abdeckt, steht unter „Was das Go nicht abdeckt“.

**1. Ladegrenzen sind von der Pruefung ausgenommen.**
`ResourceManager::LoadingLoop_41EAD0` ruft `DisableRecorder()`
(`Source/AliveLibAO/ResourceManager.cpp:542`). Waehrend eines Ladevorgangs wird
nichts aufgezeichnet und nichts verifiziert. Die Schleife hat ihren eigenen
Takt (`Odd_Sleep_48DD90`, `PSX_VSync`) und zaehlt keine Spielframes, Ladezeit
ist in der Frame-Zahl also unsichtbar. Wie *lange* diese Luecken sind, bleibt
unbeziffert; wie *viele* es sind, sagt die Wegediagnose, und was daraus folgt,
steht im Befund unter Punkt 4.

**2. Stufe 1 deckt wenig ab — ihr Zweck ist das Werkzeug, nicht das Spiel.**
Ein Bildschirm, kein Tod, kein Pfadwechsel: diese Messung zeigt, dass Aufnahme,
Wiedergabe, Validierung und Messskript zusammenspielen. Die Messlatte ist
Stufe 2.

**3. Die Spieleinstellungen verfaelschen die Messung nicht.**
`NewParseSettingsIni()` legt den Inhalt von `abe2.ini` in die Aufzeichnung und
stellt ihn beim Abspielen daraus wieder her (`RestoreFileBuffer`) — ausdruecklich
damit umgebundene Tasten keinen Desync ausloesen. Dass sich die Datei zwischen
Aufnahme und Replay geaendert hat, ist also unschaedlich.

## Befund

**Stufe 1: bestanden.** Eine gezielte Ein-Bildschirm-Sitzung ohne Tod, ohne
Pfadwechsel und ohne Attract-Modus laeuft in beiden Zeitvarianten, je dreimal,
ohne eine einzige Desync-Meldung durch. Rng-Abgleich und Objektvalidierung
schlagen nirgends an. Die Messkette steht damit nachweislich.

**Stufe 2: bestanden.** Eine Aufzeichnung ueber drei Pfade von RuptureFarms mit
18 Bildschirmwechseln, **2 Pfadwechseln ueber beide Mechanismen des Spiels** und
**3 Toden, jeder nach einem Pfadwechsel**, laeuft in beiden Zeitvarianten mit
identischer Ereignisfolge und ohne eine Desync-Meldung durch. Rng-Abgleich und
Objektvalidierung schlagen nirgends an.

Ueber die ganze Messreihe: **elf Replay-Laeufe, sechs Aufzeichnungen, null
Desyncs.**

**Go/No-Go: GO.** Der schwierigste Baustein von Lockstep-Netcode — nachweisbarer
Determinismus — ist fuer die gemessenen Faelle nachgewiesen. **Plan 3 (Netzwerk)
ist freigegeben.** Das Reparaturbudget aus Spec 6.1 wird nicht gebraucht.

## Netplay localhost (ON-Build, zwei bewegte Abes)

Gemessen am 18.12.2026 mit `Scripts/netplay_localhost.ps1`: zwei `relive.exe`
(Host und Gast) ueber 127.0.0.1 auf **einem** Rechner, Debug-Build mit
`NETPLAY_COOP=ON` (Commit `4c5df2915`), beide Seiten mit Zufallseingabe
(`-netbot=SEED`), Pruefsumme alle 30 Frames, `-netbatch`.

| Lauf | Seeds (Host,Gast) | Frames | Skript-Exit | Desyncs | gemeinsame Pruefsummen |
|---|---|---|---|---|---|
| 1 | 1,2 | 18000 | 0 | 0 | 600 |
| 2 | 3,4 | 18000 | 0 | 0 | 600 |
| 3 | 5,6 | 18000 | 0 | 0 | 600 |
| 4 | 7,8 | 18000 | 0 | 0 | 600 |
| 5 | 9,10 | 18000 | 0 | 0 | 600 |
| 6 | 11,12, mit `-netfmv` (Intro-FMV) | 7200 | 0 | 0 | 240 |
| 7 | 13,14, Pause durch den Gast (`-netbot_pause_at=600`) | 18000 (18121 Takte) | 0 | 0 | 600 |

**Ergebnis: sieben Laeufe, null Desyncs.** In jedem Lauf melden beide Seiten
gleiche `simFrames`, `ticks` und `inputHash`, die Pruefsummen stimmen an jedem
gemeinsamen Frame ueberein. Lauf 6 ersetzt „ohne `-netbatch`“: das Skript
startet beide Seiten immer mit `-netbatch` (sonst waehlt niemand „Neues Spiel“),
`-netfmv` laesst die FMVs trotzdem laufen (Spielstart nach etwa 59 s statt 11 s).
Lauf 7: beide Seiten loggen `NETPLAY-PAUSE open slot=1 tick=600` und `close
slot=1 tick=721`.

**Einschraenkung — die Aussage „ON-Determinismus belegt“ gilt nur so weit, wie
die Bots Spiel erzeugen.** Die Bots erreichen den Startbildschirm-Bereich von
RuptureFarms (Pfad 15, Kameras 11/12/15/16/18), ohne gezielten Pfadwechsel,
mit zufaelligen Toden. In den Laeufen 2 bis 6 enden die Spielereignisse
(`COOPDIAG`: Bildschirmwechsel, Kamerasprung, Respawn) lange vor dem Lauf-Ende;
danach gibt es nur noch Pruefsummen, teils bei Abes ausserhalb der Welt
(beobachtet im Lauf des Nutzers: Kamera pendelt zwischen cam 15 und 16, Slot 0
bei y=30684). Frames nach dem letzten Ereignis (aus der Wanduhr auf den
naechsten Pruefframe abgebildet, Genauigkeit etwa 30 bis 60 Frames):

| Lauf | letztes Ereignis bei simFrame | Frames danach |
|---|---|---|
| 1 | ~17970 (davor Ruhe 7050 bis 17100) | ~30 |
| 2 | ~16860 (davor Ruhe 7020 bis 16860) | ~1140 |
| 3 | ~16650 | ~1350 |
| 4 | ~5070 | ~12930 |
| 5 | ~7650 | ~10350 |
| 6 | ~3450 | ~3750 |
| 7 | ~17910 | ~90 |

Gleiche Pruefsummen auf zwei Seiten, die nur eine tote Welt hashen, belegen den
Determinismus *bewegter* Abes nicht. Belegt ist der Determinismus fuer die
Abschnitte mit Ereignissen: je Lauf mehrere tausend Frames, insgesamt ueber alle
Laeufe 59 Respawns und 976 `ScreenChanged`-Zeilen (Host-Logs). Nicht belegt: andere
Spielbereiche, Pfadwechsel, zwei verschiedene Rechner, eine Welt, in der beide
Abes dauerhaft am Leben bleiben und weiterspielen. Die Ursache des Stillstands
(Respawn nach dem Tod beider, Kamera) ist nicht untersucht; sie ist ein
Reparaturthema (Spec 6.1, Task 12).

**OFF-Regression am selben Tag** (OFF-Clean-Build, alle acht Aufnahmen aus
`recordings\`, `-Fastest`, dazu `stufe2-2026-11-28-0114.rec` in Normalzeit):
alle neun Laeufe Exit 0, „OK: kein Desync“.

## Frei im selben Abschnitt (20.12.2026, Plan-Task 12)

Seit Task 12 ist im Netzwerkspiel **frei im selben Abschnitt** der Standard
(jeder Abe in seinem eigenen Bildschirm desselben Pfads, Bedienung in
`docs/COOP-LOCAL.md`). `-coop_leash` beim Host schaltet auf das alte
gemeinsame Bild. Protokollversion 4. Einzelspieler, lokaler Koop und der
OFF-Build sind davon nicht beruehrt.

**Gate:** `netplay_unit_test` 276/276 (ON und OFF), `relive_api_unit_test` 2/2
(ON und OFF), Clean-Build OFF und ON je Exit 0 ohne `error`/`fatal error`.
`relive_api_integration_test` laeuft hier nie (fest eingebaute GOG-Pfade).

**OFF-Regression** (erstmals seit Beginn des Plans wieder gebaut; Kopie des
Spielverzeichnisses `offcheck-task12\`, alle acht Aufnahmen `-Fastest`, dazu
`stufe2-2026-11-28-0114.rec` in Normalzeit): **9/9 Exit 0**, „OK: kein Desync“.

**Netplay localhost** (ON-Clean-Build, Debug, `Scripts/netplay_localhost.ps1`,
ohne Schalter = frei):

| Seeds (Host,Gast) | Frames | Skript-Exit | inputHash | `COOPCELL load`/`unload` | Abes in verschiedenen Zellen, erstmals |
|---|---|---|---|---|---|
| 3,4 | 10800 | 0 | f491502770b1a4b9 | 10/10 | Frame 644 (Slot 0 in 1/0, Slot 1 in 2/0) |
| 1,2 | 10800 | 0 | cb6d8593a2d7d7e2 | 26/26 | Frame 508 (Slot 0 in 2/0, Slot 1 in 1/0) |
| 7,8 | 10800 | 0 | c9a97266a3e4d1cb | 15/15 | Frame 1086 (Slot 0 in 1/0, Slot 1 in 2/0) |
| 11,12 | 10800 | 0 | 0969d48b21bbecd8 | 10/10 | Frame 685 (Slot 0 in 2/0, Slot 1 in 1/0) |
| 3,4, beide `-coop_leash` | 3600 | 0 | ba233f1d8c347754 | 0/0 | nie (StartSession `coopFree=0`) |
| 3,4, nur Gast `-coop_leash` | 3600 | 0 | ba233f1d8c347754 | 5/5 | Frame 650; Gast-Log: „-coop_leash weicht vom Host ab, es gilt der Host: coopFree=1“ |

In jedem Lauf melden beide Seiten dieselben `simFrames`, `ticks` und
`inputHash`, keine `NETPLAY-DESYNC`-Zeile. Die Zahlen der Spalte „Zellen“ stehen
in Host- und Gast-Log gleich. Die `COOPDIAG SlotCell`-Zeilen belegen, dass die
Abes in allen vier freien Laeufen mehrmals in verschiedenen Bildschirmen standen
(8 bis 17 Wechsel in einen Zustand mit verschiedenen Zellen), und die
Zusatzzelle wurde jeweils geladen und wieder freigegeben.

**Was das nicht belegt:** Die Bots bleiben in RuptureFarms Pfad 15, Zellen
1/0 und 2/0. Es gibt in keinem Lauf eine `COOPPROMPT`- oder
`COOPDIAG PathChange`-Zeile: die Abfrage beim Abschnittswechsel, Brunnen,
Portal und Elum sind nie gelaufen. Ebenso nicht: Rätsel ueber zwei Bildschirme,
zwei echte Rechner. Die Liste fuer den Spieltest zu zweit steht in
`docs/COOP-LOCAL.md`, Abschnitt „Was noch von Hand zu pruefen ist“.

## Was das Go nicht abdeckt

Das Go sagt: *in den gemessenen Faellen, auf dieser Maschine, mit diesem Build
laeuft die Engine nicht auseinander.* Es sagt nicht mehr. Fuenf Dinge bleiben
offen, und der dritte ist der wichtigste.

**1. Nur ein kleiner Teil des Spiels.** Gemessen sind RuptureFarms Pfade 15, 16
und 18, zusammen rund sechs Minuten Spielzeit. Elum, Possession, Shrykull,
Vogelportale, Scrabs, Paramiten und alles ab Pfad 18 sind nicht beruehrt.
Besonders Possession ist ein Verdachtsfall, weil sie den kontrollierten
Charakter wechselt.

**2. Nur ein Teil des Zustands wird verglichen.** Siehe „Was tatsaechlich
geprueft wird": Objektanzahl, Objekttyp und sieben Felder pro lebendem Objekt,
dazu jeder Zufallswert. Tueren, Minen, Schalter und Partikel werden nicht direkt
abgeglichen. Der `Rng()`-Vergleich faengt das zum grossen Teil auf, weil fast
jede Verhaltensabweichung irgendwann die Zufallsfolge verschiebt — aber nicht
mit Sicherheit und nicht sofort.

**3. Determinismus zwischen *verschiedenen* Maschinen ist nicht getestet — und
genau den braucht Lockstep.** Diese Messung vergleicht einen Lauf mit einem
spaeteren Lauf desselben Binaries auf demselben Rechner. Netzwerk-Coop verlangt,
dass zwei verschiedene Rechner aus derselben Eingabe dieselbe Welt berechnen.
Dafuer gibt es hier **keinen** Nachweis.

Entlastend: die Engine rechnet Positionen und Bewegung in Festkomma (`FP`,
`FP_FromInteger`/`FP_GetExponent`), nicht in Gleitkomma. Das ist der haeufigste
Grund fuer maschinenabhaengige Abweichungen, und er faellt damit weitgehend weg.
Belastend: nachgewiesen ist es nicht, und die Spec plant den
Datenpruefsummen-Handshake (5.6) sowie den Pruefsummen-Austausch (5.7) genau
deshalb ein. **Dieser Punkt gehoert in Plan 3 als erster Pruefschritt**, nicht
als spaetere Entdeckung: zwei Rechner, dieselbe Aufzeichnung, Pruefsummen
vergleichen.

**4. Die Ladegrenzen bleiben ein blinder Fleck — aber ein kleinerer als gedacht.**
`ResourceManager::LoadingLoop_41EAD0` ruft `DisableRecorder()`
(`Source/AliveLibAO/ResourceManager.cpp:542`): waehrend eines Ladevorgangs wird
nichts aufgezeichnet und nichts verglichen. Die Wegediagnose beziffert jetzt
wenigstens die **Anzahl** dieser Luecken — in der entscheidenden Aufzeichnung 29
Kamerawechsel, also 29 unverifizierte Abschnitte.

Entscheidend ist aber: **jede dieser Luecken wird unmittelbar danach wieder
verifiziert.** Haette ein Ladevorgang abweichenden Zustand erzeugt, muesste der
erste geprueft Frame danach anschlagen — und das ist 29 Mal nicht passiert. Das
Loch betrifft damit nur Zustand, der ohnehin nicht verglichen wird (Punkt 2), und
nicht die Frage, ob Laden selbst deterministisch ist. Die *Dauer* der Luecken
bleibt unbeziffert; der gescheiterte Versuch ueber Wanduhrzeiten ist oben
dokumentiert.

**5. Der ON-Build ist nur mit Bots auf einem Rechner gemessen.** Alle
Aufnahmen oben stammen aus dem Ein-Helden-Build (Pad 1 war immer leer). Fuer den
Coop-Code mit zwei Abes gibt es nur die Netplay-localhost-Messung (siehe oben):
zwei Prozesse auf einem Rechner, Zufallseingabe, ein Bereich von RuptureFarms,
und in den meisten Laeufen endet das Spielgeschehen lange vor dem Lauf-Ende.
Eine echte Coop-Aufnahme mit zwei bewegten Abes und der Vergleich auf einem
zweiten Rechner stehen aus.

## Nachtrag: die Wegediagnose

Die drei `COOPDIAG`-Zeilen in `Source/AliveLibAO/Map.cpp` sind fuer diese Messung
hinzugefuegt worden und waren dafuer notwendig: ohne sie ist nicht feststellbar,
was in einer Aufzeichnung ueberhaupt drinsteckt, und vier Aufnahmeversuche sind
daran gescheitert. Sie sind nachweislich unschaedlich — alle Replays danach
Exit 0, Aufzeichnungen bitgleich.

Sie sollten **bleiben**, solange Plan 3 laeuft: der Determinismus-Nachweis fuer
weitere Faelle braucht dieselbe Sichtbarkeit, und bei einem Netzwerk-Desync ist
der Kameraweg die erste Frage. Vor einem Upstream-Beitrag waeren sie entweder
hinter einen Schalter zu legen oder zu entfernen.
