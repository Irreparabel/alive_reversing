# Lokaler Zwei-Spieler-Coop: Spielbarkeitsbefunde

## Netzwerkspiel: frei im selben Abschnitt (Standard)

Stand 20.12.2026, Plan `docs/superpowers/plans/2026-12-19-frei-im-abschnitt.md`.
Gilt **nur im Netzwerkspiel** (`-host=` / `-join=`) und nur im Coop-Build
(`NETPLAY_COOP=ON`). Einzelspieler und lokaler Koop am selben PC bleiben wie
unten beschrieben: ein gemeinsames Bild, Kamera beim ersten lebenden Slot,
Leine und Nachziehen.

**Was anders ist:** Jeder Abe kann in einem eigenen Bildschirm desselben
Abschnitts (Pfads) laufen. Jeder PC zeigt den Bildschirm seines eigenen Abe
(Bild, Vordergrund, Umgebungston). Einzelgeraeusche (Scrab, Paramite, Elum,
Saege, Rollkugel usw.) richten sich dagegen weiter nach der gemeinsamen
Spielkamera (`Map::GetDirection_444A40`): wer nicht im Bildschirm der Kamera
steht, hoert sie evtl. lauter, leiser oder gar nicht. Beide Bildschirme sind aktiv: Gegner, Schalter, Tueren und Fallen
laufen in beiden. Leine, Nachziehen und Kamera-Rueckfall sind aus. Stirbt ein
Abe, kommt er an seinem eigenen Speicherpunkt zurueck, der andere spielt weiter.
Wechselt das Paar gemeinsam den Abschnitt, bekommen beide den Ankunftspunkt als
Speicherpunkt.

**Schalter:**

| Schalter | Wirkung |
| --- | --- |
| (keiner) | frei im selben Abschnitt, Standard |
| `-coop_leash` | altes Verhalten: ein gemeinsames Bild, Leine, Nachziehen |
| `-coop_free` | wie ohne Schalter, bleibt erlaubt (alte Startdateien laufen weiter) |

Es gilt, was der **Host** gesetzt hat; er schickt es dem Gast beim
Sitzungsstart. Setzt der Gast etwas anderes, steht im Gast-Log eine Warnung
(`Modus (frei/-coop_leash) weicht vom Host ab, es gilt der Host`), gespielt wird nach dem
Host. `-coop_free` und `-coop_leash` zusammen sind ein Fehler. Die Schalter
brauchen `-host=` oder `-join=`. Beispiel:

```
relive.exe -host=7777                          (Host, frei)
relive.exe -host=7777 -coop_leash              (Host, gemeinsames Bild)
relive.exe -join=192.168.0.10:7777 -code=XXXXXXXX
```

Protokollversion 4: Host und Gast muessen denselben Stand haben (aeltere
Staende werden beim Verbinden abgewiesen).

**Neuen Stand weitergeben (vor jedem Spieltest):** Gebaut wird nach
`build\Source\relive\Debug\relive.exe`. Das Spiel startet aber aus dem
Spielordner (bei uns `..\gamedata`), und dort liegt sonst der alte Stand. Also
von Hand kopieren, vorher die alte Datei sichern:

- `build\Source\relive\Debug\relive.exe` und `SDL3-3.4.14\lib\x86\SDL3.dll`
  (der Build ist 32 Bit, die x64-DLL passt nicht; dieselbe DLL nimmt auch
  `Scripts\netplay_localhost.ps1`) in den eigenen Spielordner,
- dieselben beiden Dateien an den Mitspieler, der sie in **seinen** Spielordner
  legt.

Die C-Laufzeit ist statisch gelinkt (`/MT`), weitere DLLs braucht es nicht.
Beide muessen genau denselben Stand haben (Protokollversion, Determinismus).

**Abschnittswechsel nur gemeinsam.** Will einer in einen anderen Pfad oder ein
anderes Level (Bildschirmrand, Tuer, Brunnen, Vogelportal), wird der andere
gefragt: "Dein Freund will weiter. Mitkommen?"

| Antwort | Tastatur | Gamepad |
| --- | --- | --- |
| Ja | **J** | **L3** (linken Stick druecken) |
| Nein | **N** | **R3** (rechten Stick druecken) |

- Ja: beide wechseln sofort, der Gefragte landet neben dem anderen.
- Nein: der andere bleibt, sein Bildschirm zeigt "Dein Freund ist noch nicht so weit".
- Das Spiel laeuft waehrend der Frage weiter. Geht der Fragende weg, verschwindet die Frage.
- Ist der Gefragte tot, wird nicht gefragt. Stehen beide am Uebergang, geht es ohne Frage.
- Wer gerade einen Gegner besitzt oder Elum reitet, muss das erst beenden, bevor Ja wirkt.
- Ein Ja, das schon gedrueckt war, als die Frage erschien, zaehlt nicht: neu druecken.
- Am Rand bleibt der Fragende stehen; in Tuer und Brunnen wartet er unsichtbar und
  kommt bei Nein wieder heraus. Er kann auch selbst abbrechen: sein eigenes **N**
  (bzw. R3) holt ihn aus Tuer oder Brunnen, solange der andere ihn nicht gerade
  selbst fragt.
- Vor dem Vogelportal wird gefragt, bevor Abe hineinspringt: ohne Ja macht er
  einen normalen Sprung und wartet draussen. Solange er nahe am offenen Portal
  bleibt, bleibt die Frage offen; nach einem Nein wird nach 300 Frames erneut
  gefragt.
- Senkrechte Uebergaenge (hochziehen, fallen) und Spruenge ueber einen Rand
  fragen nicht: der andere wird dabei **mitgenommen** und landet neben dem
  Ausloeser (reitet er Elum, kommt der Elum mit). Besitzt der andere gerade einen
  Gegner (oder reitet er Elum in einen Wechsel, den der Elum nicht uebersteht:
  anderes Level, Lines, Desert Pfad 9), findet ein solcher Wechsel nicht statt.
- Pfadwechsel eines besessenen Gegners und Respawn fragen ebenfalls nicht.
- Handstein-Vorschau in einem anderen Pfad: der Lesende sieht die Vorschau; der
  andere wartet so lange unsichtbar an seinem Ort und macht danach dort weiter.
- Stirbt ein Abe oder liest er einen Handstein, wird nur sein eigener Bildschirm
  schwarz abgeblendet, nicht der des anderen.

### Was noch von Hand zu pruefen ist (Spieltest zu zweit)

Die Bots erreichen nie einen Abschnittswechsel und bleiben im Startbereich von
RuptureFarms. Belegt ist bisher nur: kein Desync, Abes zeitweise in
verschiedenen Bildschirmen, Zusatzbildschirme werden geladen und freigegeben.
Nicht im Spiel gelaufen und deshalb zu pruefen:

1. **Die Abfrage selbst**: an Bildschirmrand, Tuer, Brunnen und Vogelportal; Ja,
   Nein, Weggehen, Tod des Gefragten waehrend der Frage, Verbindungsende waehrend
   der Frage. Erscheint der Text, landet der Partner neben dem anderen?
2. **Brunnen, Vogelportal, Elum** beim Abschnittswechsel; ein Portal ueber einer
   Luecke nach Nein (faellt Abe?).
3. Ein **besessener Slig** ueberquert einen Pfadrand, waehrend der andere in einer
   Tuer wartet; eine **Handstein-Vorschau**, waehrend der Partner in einer Tuer wartet.
4. **Zwei Bildschirme**: Hebel im einen, Tuer im anderen; Gegner im Bildschirm des
   anderen (sehen und hoeren sie den richtigen Abe?); nichts wird doppelt gebaut,
   wenn einer in den Bildschirm des anderen kommt.
5. **Tod und Respawn**: einer stirbt, der andere spielt weiter; Respawn am eigenen
   Speicherpunkt; beide tot.
6. **Bild und Ton**: Bildwechsel ohne Ruckeln beim anderen, Ton aus dem eigenen
   Bildschirm, Vordergrund (FG1), Ringeffekt (AbilityRing) im freien Modus,
   ZapLine/HintFly/ScreenWave an der richtigen Stelle.
7. **Zwei echte Rechner** (bisher nur localhost).
8. Gegenprobe `-coop_leash`: verhaelt sich wie vor diesem Plan.
9. **Erzwungener Mitwechsel**: einer zieht sich ueber eine Pfadgrenze hoch oder
   faellt hinunter; landet der andere neben ihm (auch auf Elum)? Besitzt der
   andere gerade einen Slig: findet der Wechsel nicht statt, und haengt niemand?
10. **Rand mit Groessenwechsel**, ausgeloest von Spieler 2 (beide haben danach
    die Groesse des Ausloesers?).
11. **Eigener Handstein**: sieht der Lesende die Vorschau (gleicher und anderer
    Pfad)? Wartet der andere waehrend einer Vorschau in einen anderen Pfad an
    seinem Ort und laeuft danach dort weiter (auch wenn er auf einem Lift stand)?
12. **Tod aus Sicht des Partners**: bleibt sein Bild hell, waehrend der andere
    abblendet und respawnt? Pausenmenue mit getrennten Bildschirmen: zeigt es den
    eigenen Bildschirm?
13. **Zwei Tueren zugleich** (beide gehen im selben Moment durch je eine Tuer,
    oder einer geht durch eine Tuer, waehrend der andere einen Bildschirmrand
    ueberquert): kein Absturz, beide kommen an.
14. **Einzelgeraeusche** im Bildschirm, in dem die Spielkamera nicht steht (siehe
    oben): stoert das?

## Offene Frage (Spec 5.5.2, Plan Task 7 Step 8)

Jeder Held respawnt jetzt unabhaengig aus einem eigenen Schnappschuss
(`HeroSnapshot`, `CoopSaveHeroSnapshot` / `CoopRestoreHeroSnapshot`). Der
Weltzustand wird dabei **nicht** zurueckgesetzt: eine ausgeloeste Mine bleibt
ausgeloest, ein getoeteter Mudokon bleibt tot. Das ist die vom Nutzer
ausdruecklich akzeptierte Konsequenz.

Frage: **Wird dadurch ein Bildschirm unloesbar, und wenn ja, welcher?**

Die Rueckfallebene aus Spec 5.5.2 (Weltzustand zuruecksetzen, sobald beide
Abes tot sind oder den Bildschirm verlassen haben) ist bewusst **nicht**
gebaut. Ob sie noetig ist, entscheidet dieser Befund; ihre Umsetzung ist ein
eigener Plan.

## Pruefanweisung

1. Mit `NETPLAY_COOP=ON` bauen, zwei Abes steuern (Tastatur und Gamepad).
2. Route Pfad 15 -> 16 spielen und je einen Pruefpunkt (ContinuePoint) pro Abe erreichen.
3. Abe 1 sterben lassen. Erwartet: Abe 1 kommt an seinem Pruefpunkt zurueck,
   Abe 2 spielt ungestoert weiter und wird nicht zurueckgesetzt.
4. Dasselbe mit vertauschten Rollen.
5. Absichtlich Weltzustand verbrauchen (Mine ausloesen, Schalter umlegen,
   Mudokon toeten) und dann sterben. Notieren, ob der Bildschirm danach noch
   loesbar ist.
6. Beide Abes sterben lassen und notieren, was passiert.

## Ergebnis

**OFFEN.** Noch nicht im Spiel geprueft. Kein Ergebnis eingetragen.

| Bildschirm (Level/Pfad/Kamera) | Unloesbar? | Beobachtung |
| --- | --- | --- |
| offen | offen | offen |

## Bekannte Abweichungen vom SaveData-Pfad

`SaveGame::LoadFromMemory_459970` tut drei Dinge. Der Coop-Respawn bildet
(A) nach, fuehrt von (B) nur eine Teilmenge und laesst (C) bewusst aus.

- (A) nachgebildet: `field_100_health = 1`, `field_11C_regen_health_timer`,
  `field_106_shot = 0`, Shrivel-Bit loeschen, Render-Flag loeschen.
  `sControlledCharacter_50767C` bleibt unberuehrt (Kamerabesitz, Task 10).
  Die Kamera geht wie bei `LoadFromMemory` mit zum Pruefpunkt (`SetActiveCam_444660`
  mit saved level/path/camera, `CameraFollowsRespawn`); vorher blieb sie stehen und
  der Held stand am Pruefpunkt ausserhalb des Bildes.
- (B) im Schnappschuss: Position, Geschwindigkeit, Sprite-Scale, Bewegungszustaende,
  Wurfobjekt-Anzahl, `zone_top_left`, `zone_bottom_right`, saved camera/path/level.
- (B) **nicht** im Schnappschuss, daher beim Coop-Respawn unveraendert und eine
  bekannte Verhaltensabweichung: `field_146_zone_number`, `field_148_clear_from_id`,
  `field_14A_clear_to_id`, `field_14C_saved_sprite_scale`, `field_150_saved_ring_timer`,
  `field_154_bSavedHaveShrykull`, `field_168_ring_pulse_timer`, `field_16C_bHaveShrykull`,
  `field_118_timer`, Blickrichtung (flipX), `paramonia_done`, `scrabania_done`.
  Ebenfalls nicht uebernommen: `sGasTimer_507700` und das Nachladen der
  Shrykull-Ressourcen (`SHRYPORT.BND`, `SPLINE.BAN`, `Get_Shrykull_Resources_42F480`)
  aus `LoadFromMemory` (`SaveGame.cpp:102-125`).
  Konkrete Folge: ein Held, der am Pruefpunkt Shrykull hatte, verliert es beim
  Coop-Respawn bzw. behaelt den Zustand seiner Todesstunde.
  Das ist eine Abweichung, kein Absturz; sie gehoert in die Spielpruefung.
- (C) Weltzustand, absichtlich nicht angefasst: Mudokon-Zaehler, RuptureFarms-Zaehler,
  `bUseAltSaveHeader_5076B4`, `gMap.field_E0_save_data`, `Kill_Objects`.

Beim Spielen pruefen: Respawn nach Shrivel-Tod, Shrykull-Verlust.

Zu pruefen (Restgeschwindigkeit): Der Restore setzt `velx`, `vely` und
`previous_motion` auf die Werte vom Pruefpunkt, Upstream laesst sie beim
Respawn unveraendert. Wird ein Pruefpunkt im Gehen besucht, koennte der Held
mit Restgeschwindigkeit zurueckkommen. Ob die Idle-Motion sie nullt, ist
ungeprueft: rutscht Abe nach dem Respawn? Bewusst nicht behoben (Minor).

## Kameraregel (Spec 7, Plan Task 10)

### Geltende Regel

**Die Kamera gehoert dem ersten lebenden Slot.** `CoopCameraOwnerSlot()`
(`CoopState.cpp`) liefert `SelectCameraOwnerSlot(CoopActiveSlotMask())`
(`Netplay/CameraOwner.hpp`): das niedrigste gesetzte Bit der Aktivmaske, `0`,
wenn niemand lebt. Solange Spieler 1 lebt, ist das Slot 0; Spieler 2 laeuft
an der Leine (Task 6) hinterher und wird an der Zellgrenze gehalten.

Das Kamerafolger-Kriterium steht an genau einer Stelle,
`CoopIsCameraFollower` in `BaseAliveGameObject.cpp`, und wird von der Leine
und von beiden Pfadwechsel-Pruefungen in `MapFollowMe_401D30` benutzt. Es
haengt dadurch nicht mehr an der Possession-Sperre: registrierte Helden
folgen der Kamera, wenn ihr Slot der Besitzer ist. Alle anderen Objekte, vor
allem der besessene Gegner, behalten das Upstream-Kriterium
`sControlledCharacter_50767C == this`, sonst bliebe er an der Zellgrenze
haengen.

### Warum der Rueckfall auf den anderen Slot

Stirbt Spieler 1, waere ein fester Slot 0 ohne Rueckfall fatal: die Kamera
fiele aus, und Spieler 2 stuende wegen der Leine an der Zellgrenze fest.
Beide warteten bis zum Respawn. Darum zieht, solange Slot 0 tot ist, der
naechste lebende Slot die Kamera. Dass ein Slot "lebt", entscheidet allein
`CoopActiveSlotMask()`. Lebt niemand, bleibt es bei Slot 0 (der Respawn
bringt ihn zurueck).

### Offen: die Spielbewertung

**Die Bewertung im Spiel steht noch aus.** Es ist nicht entschieden, ob die
feste Regel "Kamera bei Spieler 1" spielbar ist oder ob das Hinterherlaufen
von Spieler 2 so stoert, dass eine Alternative aus Spec 7 noetig wird
("Kamera folgt dem Vorauslaufenden" oder "Kamera wechselt auf Zuruf"). Die
Regel ist der Platzhalter aus Spec 7 plus Rueckfall, kein Ergebnis. Die
Pruefung ist Spielpruefung Nr. 24 in `spielpruefungen.md` (Route Pfad 15 ->
16 -> 18 zu zweit). Die Designfrage bleibt bewusst offen, weil sie nur im
Spiel beantwortbar ist. Der Umbau auf eine Alternative waere eine Aenderung
von `SelectCameraOwnerSlot` und seiner Eingaben, nicht der Aufrufstellen.

### Nicht erfasst

Kamerawechsel laufen im Update jedes Slots (Held, gerittener Elum,
besessener Gegner): `SetActiveCameraDelayedFromDir_401C90` (Fallen,
Springen, Hangeln, Aufzug) und der Zellgrenzen-Wechsel in
`MapFollowMe_401D30`. Beide loest ein von einem Slot gesteuertes Objekt nur
aus der **aktuellen Kamerazelle** aus (`Netplay/CameraCell.hpp`,
`HeroMayStepCamera`); upstream steht der Ausloeser dort immer, weil das Bild
innerhalb der Zelle endet. Weiter weg meldete `Is_In_Current_Camera_417CC0`
dieselbe Richtung ohne Abstandsgrenze, und der Wechsel versetzte den Ausloeser
per `VSetXSpawn`/`VSetYSpawn` an den Bildrand der Zielzelle (bis einige hundert
Pixel, "Gleiten" in einen fremden Raum). Ein abgelehnter Held in der
Kamera-Spalte, aber anderer Zeile, nimmt an der Zellgrenze den
Upstream-Zweig fuer Nicht-Kameraobjekte (Sprung ueber das unsichtbare Band
in die Nachbarzelle seiner Zeile), wie jedes Objekt ausserhalb der Kamera.

**Kamera-Rueckfall:** Eine senkrechte Leine gibt es nicht; die Helden koennen
in verschiedenen Zeilen stehen, und es kann sein, dass keiner mehr in der
Kamerazelle steht (Aufzug, Fall, Kamerawechsel kurz vor dem Tod des Ausloesers).
Dann bewegte sich die Kamera nie mehr (Soft-Lock: leerer Raum). Darum springt
die Kamera nach `kCameraFallbackFrames` (60) Frames ohne steuernden Slot in der
Kamerazelle auf die Zelle des Kameraeigners (erster aktiver Slot mit Kamera in
seiner Zelle), ohne jemanden zu versetzen; danach zieht PullAlong den anderen
Helden nach. Der Rueckfall ruht, solange ein Kamerawechsel laeuft, ein Held
einen Stein benutzt, im Respawn ist oder einen Gegner besitzt; der Zaehler
zaehlt nur zusammenhaengende Frames (`CameraFallbackCounterAfterGap`). Grenze:
verlaesst ein besessener Gegner die Kamerazelle, ohne dass die Kamera folgt,
hilft erst das Ende der Besessenheit (Spieler kann sie jederzeit beenden). Spielpruefung
Nr. 24: Wirkt die Wartezeit von ~2 s mit leerem Bild stoerend? Springt die
Kamera beim Zusammenspiel unerwartet?

Steine (Hand-, Film-, Glocken-, Demostein) benutzt ein Held nur in der
aktuellen Kamerazelle (`HeroMayUseStone`), sonst fehlt ABESTONE.BAN.
