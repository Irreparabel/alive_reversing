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
