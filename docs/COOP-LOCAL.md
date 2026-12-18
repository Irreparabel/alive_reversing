# Lokaler Zwei-Spieler-Coop: Spielbarkeitsbefunde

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

Der Kamerawechsel aus `SetActiveCameraDelayedFromDir_401C90` (Fallen,
Springen, Hangeln; vor allem senkrecht) laeuft im Heldenupdate jedes Slots,
also darf ihn jeder Held ausloesen. Seit dem Fix "Kamerawechsel nur aus der
Kamera- oder Zielzelle" (`Netplay/CameraCell.hpp`, `HeroMayStepCamera`) aber
nur, wenn der Held in der aktuellen Kamerazelle oder in der Zielzelle dieses
Schritts steht. Ein Held zwei Zeilen ueber der Kamera oder in einer anderen
Spalte loest nichts mehr aus; vorher wurde er dabei an den Rand der Zielzelle
versetzt ("Gleiten" in einen fremden Raum). Eine Leine fuer die Senkrechte
gibt es weiterhin nicht: die Helden koennen in verschiedenen Zeilen stehen.
Steine (Hand-, Film-, Glocken-, Demostein) benutzt ein Held nur in der
aktuellen Kamerazelle (`HeroMayUseStone`), sonst fehlt ABESTONE.BAN.
