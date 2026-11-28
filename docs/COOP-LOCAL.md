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

## Bekannte, ungepruefte Abweichung vom SaveData-Pfad

`SaveGame::LoadFromMemory_459970` setzt neben den Heldenfeldern auch Dinge, die
der Schnappschuss nicht fuehrt (u. a. `e2A8_Bit6_bShrivel` loeschen,
`field_11C_regen_health_timer`, Render-Flag, Gas-Timer, Mudokon-Zaehler). Im
Coop-Pfad bleiben diese unveraendert. Beim Spielen darauf achten, ob ein
Held nach einem Tod durch Schrumpfen (Shrivel) wieder normal respawnt.
