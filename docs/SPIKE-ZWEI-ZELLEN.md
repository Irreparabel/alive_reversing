# Wegwerf-Test "zwei Zellen" (Task 1, Frei im Abschnitt)

Stand 2026-12-19. Code: Branch `spike/zwei-zellen` (Commit `5d7846c24`, von `coop` `d02cb342f`),
**wird nicht gemerged**. Plan: `docs/superpowers/plans/2026-12-19-frei-im-abschnitt.md`, Task 1.

Kennzeichnung: **[gemessen]** = aus Läufen dieses Tests, **[Code]** = aus dem Quelltext gelesen,
**[geschätzt]** = Annahme/Hochrechnung.

## Kurzfassung

> **Plan-Tor greift:** Task 1 Step 4 sagt "braucht er einen größeren Umbau als unten: anhalten, neu planen".
> Das trifft zu. **Vor Task 3 muss neu geplant werden** (Abschnitt "Folgen für den Plan"); die Entscheidung
> liegt beim Nutzer.

- **Machbar, aber Task 3 braucht mehr Umbau als im Plan steht.** Mehrere Zellen gleichzeitig mit
  Objekten zu laden funktioniert: 12 Bot-Läufe mit Heap ≥ 5,12 MB, alle ohne Absturz, ohne
  `Resource not loaded`, Host und Gast gleich (kein Desync) [gemessen]. Ein 13. Lauf mit absichtlich zu
  kleinem Heap hing (siehe unten).
- **Heap:** Mit fünf Zellen samt Objekten (zehn Kameras) lag die Spitze bei 4,45 MB (Stichprobe; der
  Hochwasserstand des Allokators im selben Lauf: 4,48 MB) von 5,12 MB [gemessen]. Lief beim Laden einer
  Datei der Heap über, hing das Spiel im Ladeloop statt abzustürzen [gemessen]; andere Aufrufer bekommen
  `nullptr` und können abstürzen [Code]. Für vier auseinanderliegende Zellen samt Nachbarn:
  `kResHeapSize` **12 MB**, Blockliste **1024** [geschätzt].
- **Das eigentliche Hindernis ist `VScreenChanged`:** Jeder Bildwechsel ruft es für **alle** Objekte auf.
  39 Klassen löschen sich darin ohne jede Bedingung, darunter Tür, Hebel, Bodenschalter, Bewegungsmelder,
  Sicherheitskugel, LCD und Glockenschloss [Code]. Beobachtet wurden davon in Pfad 15 Door, Lever und
  LCDScreen (dazu DoorLight, ShadowZone, HoistRocksEffect, SligSpawner): Sie starben in der zweiten Zelle bei
  jedem Bildwechsel und wurden danach frisch gebaut [gemessen]. FootSwitch, MotionDetector und SecurityOrb
  kamen in keinem Lauf vor (nur [Code]). Für "B steht in seiner Zelle, A wechselt das Bild" heißt das:
  Bs Rätsel wird zurückgesetzt. Task 3 braucht deshalb eine **Zellzuordnung je Objekt** und ein
  `VScreenChanged` nur für Objekte entladener Zellen; dazu die Lücken unten (Objekte ohne Zelle,
  Objekte, die `VScreenChanged` gar nicht abräumt).
- **Beim Bauen zählt die aktuelle Kamera.** Mehrere Factories und Konstruktoren suchen relativ zur
  aktuellen Kamera (Slig-Grenzen, Lift-Punkte, Honig, Vogelportal) [Code]. Ein Fehlbau ist damit **nicht**
  gemessen: Der Slig bei x 4376 (Zelle 4), der beim Bauen von Zelle 3 entstand, wird auch im Original
  gefunden, wenn Zelle 3 die aktuelle ist (Suchfenster −2…+2 um die Kamera).

## Was gebaut wurde (Branch `spike/zwei-zellen`)

- `Source/AliveLibAO/CoopSpike.cpp/.hpp` (neu), Haken in `Map.cpp` und `ResourceManager.cpp`.
- Umschaltbar zur Laufzeit über Umgebungsvariablen (Standard: aus, Verhalten wie `coop`):
  - `COOPSPIKE_ZELLEN=N` (0–6): zusätzlich zur aktuellen Zelle werden bis zu N Zellen **mit Objekten**
    gebaut, Reihenfolge (+1,0) (−1,0) (+2,0) (−2,0) (0,+1) (0,−1). Nicht vorhandene Zellen werden übersprungen.
    Für jede gebaute Zelle werden auch ihre vier Nachbarn als Kamera mit Ressourcen geladen (eigene
    Kameraliste neben `field_34_camera_array`). Vor dem Bauen wird blockierend geladen (`LoadingLoop_41EAD0`).
    `N=1` ist genau Plan-Step 1 (Zelle rechts).
  - `COOPSPIKE_HEAP=Bytes`: wirksame Heapgröße. Das Feld ist fest 32 MiB groß.
  - `COOPSPIKE_LISTE=N`: wirksame Länge der Blockliste (`kLinkedListArraySize`, sonst 375). Das Feld hat 8192 Einträge.
- Protokoll (`logs/myeasylog.log`):
  - `COOPSPIKE heap=` nach jedem `GoTo_Camera` und alle 600 Frames. Die Spitze `peakSpiel` wird alle 10 Frames
    und einmal mitten im Laden gemessen (alte und neue Kameras gleichzeitig), nur im Spiel, nicht im Menü.
  - `zelle x/y konstruiert`: Objekte mit Klassennamen. `screenchanged … ueberlebt|stirbt`.
  - `weg … (geloescht ohne ScreenChanged)`: das Objekt hat sich in seinem Update selbst entfernt.
  - `tick …` alle 120 Frames: Position, Motion, Animationsbild, ob sich etwas verändert hat.
  - `imbild-abfrage`: Aufrufer von `Is_Point_In_Current_Camera_4449C0` und
    `Rect_Location_Relative_To_Active_Camera_4448C0`, deren Punkt in einer Spike-Zelle oder in einer anderen
    Zelle als der aktuellen liegt. Den Aufrufer bestimmt ein Stacktrace über dbghelp.
  - `allocfail` / `ladefail`: Speicher reichte nicht.

## Messungen [gemessen]

Alle Läufe: `Scripts\netplay_localhost.ps1 -Frames 3600`, Bots `-netbot=H` / `-netbot=G`, Debug-Build,
`NETPLAY_COOP=ON`. Die 12 Läufe mit Heap ≥ 5,12 MB endeten mit Exit 0: Host und Gast gleich, 120 gemeinsame
Prüfsummen ohne Abweichung. Der 13. (Heap 4.000.000) hing.

"Spitze im Spiel" ist eine Stichprobe (alle 10 Frames; mit Spike zusätzlich mitten im Laden, wenn alte und neue
Kameras gleichzeitig geladen sind). Läufe ohne Spike haben diese Ladestichprobe nicht; der Vergleich aus/an ist
also nicht ganz gleichwertig. Der Hochwasserstand des Allokators (`mgrPeak`) lag im 6-Zellen-Lauf 7/8 bei
4.483.692.

| Lauf | Zellen extra | Seeds | Spitze im Spiel (Bytes) | Blöcke (von 375) | max. gebaute Zellen / Spike-Kameras |
|---|---|---|---|---|---|
| aus | 0 | 1/2 | 2.045.672 | 118 | 1 / 0 |
| an | 1 | 1/2 | 2.730.348 | 132 | 2 / 1 |
| aus | 0 | 3/4 | 2.110.316 | 151 | 1 / 0 |
| an | 1 | 3/4 | 2.741.704 | 165 | 2 / 1 |
| aus | 0 | 7/8 | 2.107.160 | 145 | 1 / 0 |
| an | 1 | 7/8 | 2.762.988 | 163 | 2 / 1 |
| aus | 0 | 11/12 | 2.147.476 | 164 | 1 / 0 |
| an | 1 | 11/12 | 2.766.952 | 169 | 2 / 1 |
| an | 3 | 3/4 | 3.463.456 | 180 | 4 / 3 |
| an | 6 | 3/4 | 3.814.212 | 195 | 4 / 3 |
| an | 6 | 7/8 | **4.451.420** | **205** | **5 / 5** (10 Kameras) |
| an, Heap 32 MiB | 6 | 3/4 | 3.814.212 | 195 | 4 / 3 (gleich wie mit 5,12 MB) |
| an, Heap 4.000.000 | 6 | 7/8 | — | 166 | **hängt** (Zeitlimit, Exit 1) |

- Eine `.CAM` belegt 307.296 Bytes im Heap; Kameras machen den größten Teil aus (bei 4,45 MB: rund 3 MB).
  Animationen in Pfad 15: 0,9–1,4 MB.
- Ohne Spike stammt die Gesamtspitze aus dem Hauptmenü: 3.079.720 Bytes (`sPeakedManagedMemUsage`).
  Im Spiel liegt sie bei rund 2,1 MB.
- Mit Heap 4.000.000 waren 490.812 Bytes frei, der größte freie Block aber nur 277.056 Bytes. Eine Kamera
  (311.296 Bytes) passte nicht mehr. `LoadingFile` versucht es dann endlos (`ladefail` 39.371 Mal), und das
  Spiel hängt ohne Absturz und ohne Meldung. Gezeigt ist das nur für das Laden von Dateien; andere Aufrufer
  von `Alloc_New_Resource_Impl` bekommen `nullptr` [Code]. Schluss daraus [Code, nicht gemessen]:
  `Reclaim_Memory_455660` überspringt gesperrte Blöcke, schiebt den Heap also nicht ganz zusammen; deshalb
  braucht es Puffer über die Summe hinaus.
- Ein größerer Heap ändert nichts am Ablauf (32 MiB: dieselbe Spitze, dieselben Ereignisse).
- Abstürze: keine in 12 Läufen mit Heap ≥ 5,12 MB. Kein `ALIVE_FATAL` ("Resource not loaded", "leaked").
- Der Spike verändert die Simulation (zum Beispiel 16 statt 18 Bildwechsel bei Seeds 7/8). Das ist erwartet,
  weil mehr Objekte leben. Beide Seiten bleiben gleich.

### Was Objekte in der nicht gezeigten Zelle tun [gemessen, Pfad 15]

| Klasse | bei `VScreenChanged` (gleicher Pfad) | im Update |
|---|---|---|
| Door, DoorLight, LCDScreen, InvisibleSwitch, SligSpawner, Lever, TimerTrigger, ShadowZone, HoistRocksEffect, Mudokon | **stirbt immer** (z. B. DoorLight 230×, Door 54×, Lever 6×, Mudokon 6× in einem Lauf). Mudokon nur, weil diese kein Persist-Flag haben [Code] | läuft (`upd 1`); DoorLight, Lever und Mudokon verändern sich |
| Slig | überlebt | **löscht sich selbst**, sobald er und keiner seiner Patrouillenpunkte im aktuellen Bild ist (`Slig::ShouldStilBeAlive_46C0D0`) |
| MeatSaw, Mine, MusicTrigger | überlebt meist | läuft; MusicTrigger löscht sich teils selbst |
| ElectricWall | teils (abhängig von `GetDirection`) | läuft |

Gezeichnet werden Objekte außerhalb des Bildes nicht: `VRender_417DA0` fragt `Is_In_Current_Camera` [Code].
Ob irgendwo falsch gezeichnet wird, ist **nicht gesehen** (nur Bot-Läufe, minimiert).

### "Im Bild?"-Abfragen, die Objekte der zweiten Zelle trafen [gemessen, Lauf 6 Zellen, Seeds 7/8]

Regeln (betreffen die Simulation):
- `Slig::ShouldStilBeAlive_46C0D0` (Slig.cpp:1316/1331) → Selbstlöschung.
- `Slig::Brain_Walking_46DE90` (5309/5322/5342), `Brain_Idle_46D6E0` (5092/5114), `Brain_Chasing_46CD60`
  (4980/5007), `Brain_Shooting_46EFD0`: **ein Slig im anderen Bild sieht keinen Abe.**
- `Mudokon::LastGameSpeak_4400B0` (Mudokon.cpp:1178): **ein Mudokon im anderen Bild hört kein GameSpeak.**
- `Mudokon::Motion_22_CrouchScrub_43D910`, `Mine::vUpdate_43A7F0`, `ElectricWall::VScreenChanged_410220`,
  `Abe::FindObjectToPossess_421410`, `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90`,
  `CoopMudokonHero`, `CoopPullHeroesAlong`.

Nur Darstellung oder Ton: `BaseAnimatedWithPhysicsGameObject::VRender_417DA0`, `Mine::VRender`,
`MeatSaw::VRender`, `MeatSaw::VUpdate` (Richtung des Sägentons), `ElectricWall::VUpdate`
(Tonrichtung), `Slig_SoundEffect_46F310`, `Slig::Motion_2/4/5` (Verfolgungsmusik), `HoistParticle::VUpdate`,
`BulletShell::VUpdate`, `CameraSwapper::dtor`.

Die Liste enthält nur, was in Pfad 15 vorkam. Die vollständige Einordnung bleibt Task 5.

## Aus dem Code [Code]

1. **`VScreenChanged` an alle.** `Map::ScreenChange_4444D0` ruft es bei jedem Bildwechsel für jedes Objekt auf.
   Ohne jede Bedingung löschen sich 39 Klassen: AbilityRing, BackgroundAnimation, BackgroundGlukkon, Bat,
   BellHammer, Blood, BoomMachine, ChimeLock (nach `VUnPosses`), Door, DoorLight, FG1, FlintLockFire,
   FootSwitch, GasCountDown (setzt bei Pfadwechsel zusätzlich `sGasTimer` zurück), GasEmitter, HintFly,
   HoistRocksEffect, Honey, LCDScreen, LCDStatusBoard, Leaf, Lever, LightEffect, Meat (eine der beiden),
   MotionDetector, OneShotSwitchIdSetter, RockSack, SecurityClaw, SecurityDoor, SecurityOrb, ShadowZone,
   SligSpawner, SlingMudokon, SnoozeParticle, Spark, Sparks, ThrowableTotalIndicator, Well, ZzzSpawner.
   Ebenfalls ohne Bedingung, aber mit Nebenwirkung: RollingBallStopper (setzt einen Schalter), SlogSpawner
   (setzt die TLV zurück).
   **Die übrigen sterben keineswegs nur bei Pfad- oder Levelwechsel.** Viele hängen von Zustand, Position oder
   vom gesteuerten Charakter ab, zum Beispiel:
   - MeatSaw: stirbt, wenn `sControlledCharacter_50767C` fehlt oder mehr als 1024 in x entfernt ist;
   - Slig: überlebt einen Pfadwechsel, wenn er der gesteuerte Charakter ist;
   - DeathGas: stirbt ohne `sActiveHero_507678`;
   - Abe: Pfad/Level folgen dem Bildwechsel je nach `CoopHeroFollowsScreenChange`;
   - Mudokon (Persist-Flag), MovingBomb (`persist_offscreen`), FallingItem (nur im Fallen), PullRingRope
     (ohne Zieher), ElectricWall (`GetDirection` ungültig), Mine, InvisibleSwitch, TimedMine, TimerTrigger,
     BirdPortal (Zustand), Elum (levelabhängig bei Pfadwechsel).
   Gar nicht abgeräumt werden zum Beispiel CameraSwapper, ScreenManager, GameSpeak, Movie, MusicController (setzt nur ein
   Flag), ThrowableArray, PauseMenu (nur in den Credits), Electrocute (stoppt nur).
   Das Original baut also jede Zelle bei jedem Bild weitgehend neu; ihr Zustand lebt in `SwitchStates` und
   TLV-Flags. Viele Klassen überleben aber einen Bildwechsel im selben Pfad und laufen außerhalb des Bildes
   weiter, bis sie sich im Update selbst löschen (Slig) oder bis zum Pfadwechsel (z. B. Mine, LiftPoint,
   TrapDoor, Scrab, Paramite, Slog).
   Abhängigkeiten vom gesteuerten Charakter findet die Suche nach Kamera-Abfragen nicht; Task 5 muss sie
   eigens suchen (`sControlledCharacter_50767C`, `sActiveHero_507678`).
2. **Bauen relativ zur aktuellen Kamera.** `Factory_SligLeftBound` (Factory.cpp:1587) und die Lift-Factory
   (Factory.cpp:340) durchsuchen Zellen relativ zu `Map::field_20/22_camX/Y_idx`, ebenso `Slig`-Konstruktor
   (Patrouillenpunkte, Slig.cpp:649–653, merkt sich `field_4_current_camera`), `LiftPoint.cpp:758`,
   `HoneySack.cpp:81` und `BirdPortal.cpp:1064` (`TLV_First_Of_Type_In_Camera_4464A0`). Beim Bauen einer
   anderen als der aktuellen Zelle verschiebt sich ihr Suchfenster bzw. sie suchen in der falschen Zelle.
   Für eine direkte Nachbarzelle fiel das im Test nicht auf (siehe Kurzfassung); bei weiter entfernten
   aktiven Zellen fallen Grenzen aus dem Fenster [Code, nicht gemessen].
   Ein zweiter Baupfad: `LiftMover.cpp:104` ruft zur Laufzeit `Loader_446590(x, y, ConstructObject_0,
   LiftPoint_8)` für **alle** Zellen des Pfades auf, wenn sein Liftpunkt fehlt.
3. **Objekte ohne Position.** LCDScreen, InvisibleSwitch, SligSpawner, TimerTrigger, MusicTrigger u. a. haben
   keine Weltposition (im Log `x -1`). Eine Zelle aus der Position abzuleiten reicht also nicht; sie muss aus
   der TLV bzw. beim Bauen festgehalten werden.
4. **Heap-Überlauf hängt.** `LoadingFile::VUpdate_41E900` versucht bei fehlgeschlagener Zuteilung endlos
   weiter. `Alloc_New_Resource_Impl` gibt `nullptr` zurück. Ist die Blockliste (375) voll, dereferenziert
   `Push_List_Item` einen Nullzeiger (nicht erreicht: höchstens 205).
5. `kResHeapSize`/`kLinkedListArraySize` stehen in `ALIVE_ARY` mit fester Exe-Adresse. Für `relive.exe` ist
   eine Vergrößerung unproblematisch; im injizierten DLL-Modus (`AliveDllAO`, wird nur gebaut, nicht benutzt)
   würde das Feld über die Originaladresse hinausragen.

## Schätzung Heap [geschätzt]

- Vier aktive Zellen (`kMaxActiveCells = 4`), schlimmster Fall ohne gemeinsame Nachbarn: 4 × 5 = 20 Kameras ×
  307 KB ≈ 6,1 MB, dazu Animationen 1,5–2 MB (gemessen bis 1,4 MB in Pfad 15; andere Level haben mehr
  Gegnerarten) und Kleinkram ≈ 0,3 MB, zusammen **≈ 8,5 MB**. Beim Zellwechsel kommt kurz eine neue Zelle
  samt Nachbarn hinzu, bevor die alte entladen ist (bis 5 Kameras, ≈ +1,5 MB), also ≈ 10 MB. Dazu Puffer für
  Zerstückelung (mindestens eine Kamera am Stück, gemessen hängt es sonst), also **`kResHeapSize` = 12 MB**
  (12.582.912).
- Blockliste: 205 Einträge bei 10 Kameras; bei 20 Kameras plus mehr Gegnerarten grob 350–400, also über 375.
  **`kLinkedListArraySize` = 1024.**
- Dazu im Spiel einen Wächter: bei `ladefail`/`allocfail` laut loggen statt still zu hängen.
- Nicht gemessen: andere Level (Paramonia, Scrabania, Stockyards mit Elum) und Pfad 16.

## Folgen für den Plan

**Das Tor aus Task 1 Step 4 greift: vor Task 3 anhalten und neu planen.** Tasks 3–6 bleiben in der
Reihenfolge, **Task 3 muss aber erweitert bzw. geteilt werden**. Vorschlag:

- **Task 3 (Zellen laden/entladen):**
  - *Zelle je Objekt:* Für Objekte mit Position zählt die **aktuelle Position** (Slig, ungerittener Elum,
    besessene Körper, fallende und geworfene Dinge wandern zwischen Zellen). Nur für Objekte ohne Position (LCDScreen,
    InvisibleSwitch, SligSpawner, TimerTrigger, MusicTrigger …) die beim Bauen festgehaltene TLV-Zelle aus
    `Loader_446590`. Das gilt für beide Baupfade, auch `LiftMover.cpp:104`. Eine Seitentabelle neben
    `gBaseGameObject_list` reicht; die `VScreenChanged`-Implementierungen bleiben unverändert.
  - *Objekte ohne Zelle* (Abe, Elum als Reittier, MusicController, ThrowableArray, PauseMenu, ScreenManager,
    CameraSwapper, GameSpeak, BackgroundMusic …) sind Spieler- oder Weltobjekte. Sie bekommen beim
    Entladen einer Zelle **kein** `VScreenChanged`, nur bei Pfad- oder Levelwechsel wie heute. Für jede
    dieser Klassen ist zu prüfen, ob sie heute auf einen Bildwechsel im selben Pfad reagiert (z. B.
    MusicController setzt ein Flag, Abe übernimmt Pfad/Level) und was davon Anzeige ist (Task 4).
  - *`ScreenChange_4444D0` im Netzwerkspiel:* `VScreenChanged` nur an Objekte, deren Zelle entladen wird.
    Pfad- und Levelwechsel bleiben wie heute (alle). Der Bildwechsel des lokalen Spielers löst gar kein
    `VScreenChanged` mehr aus (gehört zu Task 4).
  - *Was `VScreenChanged` nicht abräumt:* Viele Klassen überleben es im selben Pfad (siehe Code-Punkt 1:
    Slig, Scrab, Paramite, Slog, Mine, LiftPoint, TrapDoor, Mudokon mit Persist, MeatSaw nahe am gesteuerten
    Charakter …). Sie laufen in einer entladenen Zelle weiter wie im Original, bis sie sich selbst löschen
    oder der Pfad wechselt. Der Plansatz "Objekte räumen sich nur ab, wenn ihre Zelle in keiner aktiven liegt"
    wird so nicht erreicht. Entweder das ausdrücklich so hinnehmen (Verhalten wie Original) oder ein eigenes
    Abräumen für diese Klassen planen.
  - *Baukontext:* beim Bauen einer Zelle `field_20/22_camX/Y_idx`, `field_4_current_camera` und
    `field_2C_camera_offset` vorübergehend auf diese Zelle setzen (oder die Fundstellen aus Code-Punkt 2
    umstellen). Sonst suchen Factories und Konstruktoren relativ zur falschen Zelle [Code; im Test nicht als
    Fehler beobachtet].
  - *Laden:* vor dem Bauen blockierend laden (deterministisch, im Test ohne Fehler). Eine neue Zelle, die kein
    Nachbar einer aktiven ist (Speicherpunkt, Task 6), kostet einen spürbaren Ladehänger.
  - *Heap:* 12 MB / 1024 Einträge, Ladefehler loggen.
- **Task 5** muss erweitert werden: Neben den Kamera-Abfragen braucht es die Abhängigkeiten vom gesteuerten
  Charakter bzw. Helden (`sControlledCharacter_50767C`, `sActiveHero_507678`, z. B. MeatSaw::VScreenChanged,
  DeathGas). Die sucht keine Kamera-Grep-Liste. Die gemessene Liste oben ist ein Startpunkt. Wichtigste
  Regel-Fundstellen: Slig sieht/sucht (Brains), Slig-Selbstlöschung, Mudokon-GameSpeak, Besessenheit
  (`FindObjectToPossess`).
- **Task 4/6:** keine neuen Erkenntnisse aus dem Spike (CameraSwapper-Zähler nicht untersucht).

## Nicht getestet – braucht einen Menschen

- **Pfad 16:** Kein Bot-Lauf kam aus Pfad 15 heraus (alle Ziele: Level 1, Pfad 15). Ein Start in Pfad 16
  geht nur über das Level-Auswahlmenü; einen Kommandozeilenschalter dafür gibt es nicht.
- **Ein Abe steht in der zweiten Zelle:** Im heutigen Build zieht `CoopPullHeroesAlong` beide Abes immer ins
  selbe Bild. Die zweite Zelle war also immer leer. Wie ein Slig dort auf einen Abe reagiert, ist nicht gemessen.
- **Bild und Ton:** Fenster liefen minimiert. Ob etwas falsch gezeichnet wird oder Töne aus der Nachbarzelle
  zu hören sind (MeatSaw, ElectricWall, Slig fragen die Richtung ab), ist nicht gesehen.
- **Hebel/Tür in der Nachbarzelle bedienen** und dann das Bild wechseln: Hebel und Tür werden neu gebaut (gemessen,
  ohne Bedienung), der Schalterzustand (`SwitchStates`) bleibt [Code]. Laufende Animationen und Bewegungsmelder
  starten neu [Code].
- Handtest-Vorschlag: `set COOPSPIKE_ZELLEN=1`, Spike-Build starten, RuptureFarms Pfad 15/16 über die
  Levelauswahl, an einer Zellgrenze hin und her laufen, auf Schalter, Slig und Mudokons der Nachbarzelle achten.
  Im Log nach `COOPSPIKE` suchen.

## Nachbauen

```powershell
git checkout spike/zwei-zellen
& $cmake --build build --config Debug --target relive
$env:COOPSPIKE_ZELLEN = "6"   # 0 = aus
powershell -File Scripts\netplay_localhost.ps1 -GameDir ..\gamedata -Exe build\Source\relive\Debug\relive.exe -Frames 3600 -HostArgs "-netbot=7" -GuestArgs "-netbot=8"
Select-String ..\netplay-run\host\logs\myeasylog.log -Pattern COOPSPIKE
```
