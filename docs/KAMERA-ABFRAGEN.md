# Kamera-Abfragen im freien Modus ("frei im Abschnitt", Task 8)

Stand: Fundstellen gesucht auf `55e943fec` (vor Task 8), Zeilennummern beziehen sich auf diesen Stand.
Umgesetzt in den Task-8-Commits (Gruppen Gegner, Mudokons, Besessenheit, Fallen, Items, Effekte).

## Kategorien

- **Regel**: entscheidet Spielverlauf. Im freien Modus nach den aktiven Zellen (`CoopActiveCells`, auf beiden PCs gleich):
  `CoopInActiveCamera`, `CoopObjInActiveCamera`, `CoopRectInActiveCamera` (`Source/AliveLibAO/CoopCamera.hpp`).
- **Relativ zur Zelle**: upstream steht der Beobachter immer im Bild; im freien Modus zaehlt das Bild der Zelle, in der
  das Objekt (bzw. der Sprecher) steht: `CoopInCameraOf`, `CoopObjInCameraOf`, `CoopHearsSpeech`, `CoopCameraOffsetOf`.
- **Anzeige**: nur Zeichnen. Beim Zeichnen zeigt die Kamera der Map auf das lokale Bild (`CoopViewRenderScope`, Task 7),
  die Originalabfrage bleibt also richtig.
- **Anzeige (Ton)**: Ton-Entscheidungen in der Simulation. Bleiben an der Simulationskamera (auf beiden PCs gleich).
  Bekannte Abweichung: der Nicht-Eigner hoert positionsabhaengige Toene seiner Zelle leiser oder nicht (Task-7-Bedenken 1).
  Toene, die Zufall ziehen (ParticleBurst), duerfen nie an das lokale Bild gebunden werden.
- **Kamera-Steuerung**: setzt die Simulationskamera. Bleibt; im freien Modus kann sie dabei zum Nicht-Eigner wandern
  (Tueren, Brunnen, Hochziehen, Besessenheit endet), `CoopCameraFallback` holt sie zurueck.
- **Menue/Spielende**, **Definition**, **Nur ohne freien Modus**: im freien Netzspiel ohne Bedeutung bzw. die Abfrage selbst.

Ohne freien Modus (`CoopFreeRoam()` falsch) und im OFF-Build sind alle neuen Funktionen genau die Originalabfrage.

Sicht-Kontext: Slig, Slog, Schleuder-Mudokon, Sicherheitskugel und Hintergrund-Glukkon laufen im freien Modus im Kontext
des Slots, den sie sehen (`CoopSightSlot`, `Netplay/CellCamera.hpp` `SelectSightSlot`: zuerst wer lebend in ihrer Zelle
steht, dann ein Toter dort, dann der naechste Lebende). `CoopAiTargetHero` (Paramite, Scrab, Klaue, Elum ohne Reiter)
nimmt im freien Modus ebenso zuerst den Abe in der Zelle des Gegners.

## Suche (a): "im Bild?"

| Datei:Zeile | Funktion | Suchwort | Einordnung | Umsetzung | Gruppe |
|---|---|---|---|---|---|
| Abe.cpp:1422 | `Abe::vUpdate_41FDB0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Selbstgespraech nur, wenn Abe im Bild seiner (aktiven) Zelle | Besessenheit |
| Abe.cpp:1776 | `Abe::FindObjectToPossess_421410` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjInCameraOf: Slig im Bild der Zelle des chantenden Abe (sActiveHero_507678) | Besessenheit |
| Abe.cpp:2938 | `Abe::BulletDamage_4220B0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Kugelschaden | Besessenheit |
| Abe.cpp:9774 | `Abe::Motion_147_ShotRolling_4295C0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Absturz nach Schuss | Besessenheit |
| Abe.cpp:9806 | `Abe::Motion_148_Shot_4296A0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Absturz nach Schuss | Besessenheit |
| Abe.cpp:9987 | `Abe::Motion_150_Chant_42FD50` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjInCameraOf: Ziel bleibt im Bild der Zelle des chantenden Abe | Besessenheit |
| AbilityRing.cpp:308 | `AbilityRing::VRender_456340` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BaseAliveGameObject.cpp:708 | `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90` | `Is_In_Current_Camera_417CC0` | Kamera-Steuerung | unveraendert: Kamerawechsel des gesteuerten Koerpers, schon durch CoopMayStepCamera begrenzt (Task 6) |  |
| BaseAnimatedWithPhysicsGameObject.cpp:111 | `BaseAnimatedWithPhysicsGameObject::Is_In_Current_Camera` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Definition | unveraendert |  |
| BaseAnimatedWithPhysicsGameObject.cpp:506 | `BaseAnimatedWithPhysicsGameObject::Is_In_Current_Camera_417CC0` | `Is_In_Current_Camera_417CC0` | Definition | unveraendert |  |
| BaseAnimatedWithPhysicsGameObject.cpp:510 | `BaseAnimatedWithPhysicsGameObject::Is_In_Current_Camera_417CC0` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Definition | unveraendert |  |
| BeeSwarm.cpp:234 | `BeeSwarm::VUpdate_47FF50` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - ruhender Schwarm verschwindet ausser Sicht | Fallen |
| BeeSwarmHole.cpp:47 | `BeeSwarmHole::VUpdate_478320` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Regel | CoopRectInActiveCamera - Loch verschwindet ausser Sicht, TLV zurueck | Fallen |
| Blood.cpp:237 | `Blood::VRender_407810` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Bullet.cpp:53 | `Bullet::VUpdate_408E30` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Kugel verschwindet ausser Sicht | Gegner |
| BulletShell.cpp:129 | `BulletShell::VUpdate_4628C0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Items |
| CoopState.cpp:437 | `CoopMudokonHero` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopHearsSpeech: Mudokon hoert nur den Sprecher in seiner Zelle | Mudokons |
| CoopState.cpp:592 | `CoopPullHeroesAlong` | `Is_Point_In_Current_Camera_4449C0` | Nur ohne freien Modus | unveraendert: CoopPullHeroesAlong laeuft im freien Modus nicht (Task 6) |  |
| DoorFlame.cpp:87 | `?` | `Is_In_Current_Camera_417CC0` | Anzeige | unveraendert (VRender) |  |
| DoorFlame.cpp:246 | `?` | `Get_Camera_World_Rect_444C30` | Anzeige | unveraendert: FlameSparks setzt seine Position jedes Update an die Ecke der Simulationskamera; nur sein Zeichnen liest sie. Folge: Funken nur im Bild der Simulationskamera sichtbar (bekannte Abweichung) |  |
| DoorFlame.cpp:566 | `DoorFlame::VUpdate_432BA0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Tuerflamme verschwindet ausser Sicht | Effekte |
| Elum.cpp:992 | `Elum::FindHoney_411600` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): Honig in der Zelle des Elum | Items |
| Elum.cpp:998 | `Elum::FindHoney_411600` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Items |
| Elum.cpp:1169 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1184 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1195 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1205 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1303 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1320 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1332 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:1342 | `Elum::Brain_0_WithoutAbe_416190` | `Is_In_Current_Camera_417CC0` | Relativ zur Zelle | CoopObjHearsSpeech: GameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Elum.cpp:2454 | `Elum::Motion_19_Dead_415F90` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Heulen, wenn ausser Sicht (Simulationskamera) |  |
| FallingItem.cpp:315 | `FallingItem::VUpdate_41A120` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Aufprall-Ton oder Sequenz je nach Sicht (Simulationskamera) |  |
| FallingItem.cpp:349 | `FallingItem::VUpdate_41A120` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Erzeuger endet ausser Sicht | Fallen |
| FlintLockFire.cpp:315 | `FlintLockFire::VRender_41B0F0` | `Is_In_Current_Camera_417CC0` | Anzeige | unveraendert (VRender) |  |
| HoistRocksEffect.cpp:59 | `HoistParticle::VUpdate_431BD0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Effekte |
| HoneySack.cpp:186 | `HoneySack::VUpdate_42BFE0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Fallen |
| HoneySack.cpp:303 | `HoneySack::VUpdate_42BFE0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Fallen |
| Leaf.cpp:72 | `Leaf::VUpdate_48B650` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Effekte |
| LiftPoint.cpp:634 | `LiftPoint::VRender_435780` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |
| Map.cpp:652 | `Map::RemoveObjectsWithPurpleLight_4440D0` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Kamera-Steuerung | unveraendert: Purpur-Licht beim FMV-Kamerawechsel (beide PCs halten an, betrifft die Kamerazelle) |  |
| Map.cpp:1110 | `Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert: Umgebungston der Simulationskamera; CoopView stellt den Ton der Bildzelle wieder her (Task 7) |  |
| Map.cpp:1115 | `Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert: Umgebungston der Simulationskamera; CoopView stellt den Ton der Bildzelle wieder her (Task 7) |  |
| Map.cpp:1120 | `Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert: Umgebungston der Simulationskamera; CoopView stellt den Ton der Bildzelle wieder her (Task 7) |  |
| Map.cpp:1125 | `Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert: Umgebungston der Simulationskamera; CoopView stellt den Ton der Bildzelle wieder her (Task 7) |  |
| Map.cpp:1214 | `Map::Is_Point_In_Current_Camera_4449C0` | `Is_Point_In_Current_Camera_4449C0` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Map.cpp:1226 | `Map::Is_Point_In_Current_Camera_4449C0` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Map.cpp:1229 | `Map::Get_Camera_World_Rect_444C30` | `Get_Camera_World_Rect_444C30` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Map.cpp:1259 | `Map::Rect_Location_Relative_To_Active_Camera_4448C0` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Map.cpp:1322 | `Map::GetDirection_444A40` | `Rect_Location_Relative_To_Active_Camera_4448C0` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Map.cpp:1325 | `Map::GetDirection_444A40` | `Get_Camera_World_Rect_444C30` | Definition | unveraendert (Map::GetDirection_444A40 nutzen nur Toene) |  |
| Meat.cpp:562 | `Meat::VUpdate_438A20` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Items |
| Meat.cpp:587 | `Meat::VUpdate_438A20` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Items |
| MeatSaw.cpp:429 | `MeatSaw::VRender_439F50` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender; Hoehenversatz setzt im freien Modus VUpdate, Task 7) |  |
| Mine.cpp:272 | `Mine::VRender_43A970` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |
| Mine.cpp:296 | `Mine::vUpdate_43A7F0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: nur fuer den Tick-Ton |  |
| Mudokon.cpp:1172 | `Mudokon::LastGameSpeak_4400B0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopHearsSpeech: LastGameSpeak nur aus der Zelle des Sprechers | Mudokons |
| Mudokon.cpp:1622 | `Mudokon::Motion_16_StandScrubLoop_43D7C0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Schrubb-Ton |  |
| Mudokon.cpp:1705 | `Mudokon::Motion_22_CrouchScrub_43D910` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Schrubb-Ton |  |
| Mudokon.cpp:3776 | `Mudokon::Brain_ListeningToAbe_10_440300` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Trost-Ereignis | Mudokons |
| Mudokon.cpp:4033 | `Mudokon::Brain_ListeningToAbe_10_440300` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): Umdrehen zum Besitzer nur in dessen Zelle | Mudokons |
| Mudokon.cpp:4048 | `Mudokon::Brain_ListeningToAbe_10_440300` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Trost-Ereignis | Mudokons |
| Paramite.cpp:500 | `Paramite::VUpdate_44A490` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Musik-Sequenz "Paramite nah" |  |
| Paramite.cpp:523 | `Paramite::VUpdate_44A490` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Musik-Sequenz "Paramite nah" |  |
| Paramite.cpp:772 | `Paramite::AnotherParamiteNear_44AF80` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): anderer Paramite in der eigenen Zelle | Gegner |
| Paramite.cpp:778 | `Paramite::AnotherParamiteNear_44AF80` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Paramite.cpp:836 | `Paramite::FindMeat_44B160` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): Fleisch in der eigenen Zelle | Gegner |
| Paramite.cpp:936 | `Paramite::Sound_44DBB0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert |  |
| Paramite.cpp:1613 | `Paramite::Brain_1_SurpriseWeb_448D00` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, Zielheld, breit): Ueberraschungsnetz nur, wenn der Zielheld im Bild der Zelle des Paramite ist (Review I1, Fix 1) | Gegner |
| Paramite.cpp:1632 | `Paramite::Brain_1_SurpriseWeb_448D00` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, Zielheld, breit): Ueberraschungsnetz nur, wenn der Zielheld im Bild der Zelle des Paramite ist (Review I1, Fix 1) | Gegner |
| ParticleBurst.cpp:242 | `ParticleBurst::VUpdate_40D600` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Ton mit Math_RandomRange - muss an einer auf beiden PCs gleichen Abfrage bleiben, nie lokal |  |
| Rock.cpp:220 | `Rock::VUpdate_456EC0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Items |
| RollingBall.cpp:175 | `RollingBall::VUpdate_457AF0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Fallen |
| Scrab.cpp:809 | `Scrab::Scrab_SFX_460B80` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert |  |
| Scrab.cpp:983 | `Scrab::FindScrabToFight_45BE30` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): Gegner-Scrab in der eigenen Zelle | Gegner |
| Scrab.cpp:989 | `Scrab::FindScrabToFight_45BE30` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:2391 | `Scrab::Brain_Fighting_45C370` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): Punkt neben dem Scrab in der eigenen Zelle | Gegner |
| Scrab.cpp:2685 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:2738 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:2759 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:2965 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:3046 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| Scrab.cpp:3185 | `Scrab::Brain_ChasingEnemy_45CC90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Gegner |
| ScreenWave.cpp:197 | `ScreenWave::VRender_463130` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |
| Shrykull.cpp:148 | `Shrykull::CanKill` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopInCameraOf (Zelle des Objekts): nur Ziele in der Zelle des Shrykull | Besessenheit |
| Slig.cpp:245 | `Slig::Slig_SoundEffect_46F310` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert |  |
| Slig.cpp:1316 | `Slig::ShouldStilBeAlive_46C0D0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:1331 | `Slig::ShouldStilBeAlive_46C0D0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:3515 | `Slig::Motion_33_Sleeping_46A410` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Schnarchteilchen (Objekt, Simulation) | Gegner |
| Slig.cpp:3540 | `Slig::Motion_33_Sleeping_46A410` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Schnarchteilchen (Objekt, Simulation) | Gegner |
| Slig.cpp:4152 | `Slig::Brain_SpottedEnemy_465EB0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:4258 | `Slig::Brain_Paused_466030` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4302 | `Slig::Brain_EnemyDead_466190` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4368 | `Slig::Brain_Unknown_46B250` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:4383 | `Slig::Brain_Unknown_46B250` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:4413 | `Slig::Brain_Unknown_46B250` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:4485 | `Slig::Brain_Sleeping_46B4E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4495 | `Slig::Brain_Sleeping_46B4E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4502 | `Slig::Brain_Sleeping_46B4E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4702 | `Slig::Brain_Death_46C3A0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4809 | `Slig::Brain_PanicTurning_46C7C0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4895 | `Slig::Brain_PanicRunning_46CA20` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:4901 | `Slig::Brain_PanicRunning_46CA20` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:4969 | `Slig::Brain_Chasing_46CD60` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:4998 | `Slig::Brain_Chasing_46CD60` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5007 | `Slig::Brain_Chasing_46CD60` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5044 | `Slig::Brain_StartChasing_46CF90` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5092 | `Slig::Brain_Idle_46D6E0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5114 | `Slig::Brain_Idle_46D6E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5125 | `Slig::Brain_Idle_46D6E0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5216 | `Slig::Brain_Turning_46DC70` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5309 | `Slig::Brain_Walking_46DE90` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5322 | `Slig::Brain_Walking_46DE90` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Slig im Bild einer aktiven Zelle UND Ziel im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5342 | `Slig::Brain_Walking_46DE90` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5383 | `Slig::Brain_Walking_46DE90` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:5497 | `Slig::Brain_GetAlerted_46E800` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:5518 | `Slig::Brain_GetAlerted_46E800` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, pEvent): Ziel des Geraeuschs im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5532 | `Slig::Brain_GetAlerted_46E800` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, pEvent): Ziel des Geraeuschs im Bild der Zelle des Slig (Review I1, Fix 1) | Gegner |
| Slig.cpp:5698 | `Slig::Brain_ChaseAndDisappear_46EEE0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5746 | `Slig::Brain_Shooting_46EFD0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| Slig.cpp:5752 | `Slig::Brain_Shooting_46EFD0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Sehen/Selbstloeschung/Patrouille (Selbstposition) | Gegner |
| Slig.cpp:5770 | `Slig::Brain_Shooting_46EFD0` | `Is_Point_In_Current_Camera_4449C0` | Relativ zur Zelle | CoopSeesTarget(*this, sControlledCharacter_50767C): Brain_Unknown, Z-Schuss im Gehen, GetAlerted, Schiessen (Weiterfeuern/Verfolgen) nur bei Ziel im Bild der Zelle des Slig (Review I1, Fix 2) | Gegner |
| SlingMudokon.cpp:235 | `SlingMudokon::VCallBrain_46F880` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Mudokons |
| Slog.cpp:817 | `Slog::Sfx_475BD0` | `Get_Camera_World_Rect_444C30` | Anzeige (Ton) | unveraendert |  |
| Slog.cpp:1034 | `Slog::Motion_0_Idle_4742E0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Musik-Sequenz |  |
| Slog.cpp:1593 | `Slog::Motion_16_Sleeping_4752E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Schnarchteilchen (Objekt, Simulation) | Gegner |
| Slog.cpp:1607 | `Slog::Motion_16_Sleeping_4752E0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) - Schnarchteilchen (Objekt, Simulation) | Gegner |
| Sparks.cpp:70 | `Sparks::VUpdate_40A4F0` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Effekte |
| TimedMine.cpp:197 | `TimedMine::VRender_408960` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |
| UXB.cpp:77 | `UXB::ctor_488C80` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Tick-Ton |  |
| UXB.cpp:369 | `UXB::VOnPickUpOrSlapped_4897E0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Tick-Ton |  |
| UXB.cpp:390 | `UXB::VOnPickUpOrSlapped_4897E0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Tick-Ton |  |
| UXB.cpp:473 | `UXB::VUpdate_489380` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Tick-Ton |  |
| UXB.cpp:483 | `UXB::VUpdate_489380` | `Is_Point_In_Current_Camera_4449C0` | Anzeige (Ton) | unveraendert: Tick-Ton |  |
| UXB.cpp:579 | `UXB::VRender_4896C0` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |
| ZBall.cpp:195 | `ZBall::VUpdate_478720` | `Is_Point_In_Current_Camera_4449C0` | Regel | CoopInActiveCamera (aktive Zellen) | Fallen |
| ZapLine.cpp:196 | `ZapLine::VRender_479840` | `Is_Point_In_Current_Camera_4449C0` | Anzeige | unveraendert (VRender) |  |

## Suche (a): Kameraposition (`field_10_pCamPos`, `field_2C_camera_offset`)

| Datei:Zeile | Funktion | Suchwort | Einordnung | Umsetzung | Gruppe |
|---|---|---|---|---|---|
| Abe.cpp:3374 | `Abe::VOn_Tlv_Collision_421130` | `field_10_pCamPos` | Relativ zur Zelle | CoopCameraOffsetOf: Speicher-Funken links/rechts der Bildmitte der Zelle des Abe | Effekte |
| Abe.cpp:7489 | `Abe::Motion_61_Respawn_42CD20` | `field_10_pCamPos` | Relativ zur Zelle | CoopCameraOffsetOf: Respawn-Tauben am Bildrand der Zelle des Abe | Effekte |
| Abe.cpp:7490 | `Abe::Motion_61_Respawn_42CD20` | `field_10_pCamPos` | Relativ zur Zelle | CoopCameraOffsetOf: Respawn-Tauben am Bildrand der Zelle des Abe | Effekte |
| AbilityRing.cpp:29 | `?` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildursprung des Rings; im freien Modus rechnet CoopComputeCollideRects in der Zelle des Rings (Task 7, 55e943fec) |  |
| AbilityRing.cpp:151 | `AbilityRing::ctor_455860` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildursprung des Rings; im freien Modus rechnet CoopComputeCollideRects in der Zelle des Rings (Task 7, 55e943fec) |  |
| AbilityRing.cpp:152 | `AbilityRing::ctor_455860` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildursprung des Rings; im freien Modus rechnet CoopComputeCollideRects in der Zelle des Rings (Task 7, 55e943fec) |  |
| AbilityRing.cpp:324 | `AbilityRing::VRender_456340` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| AbilityRing.cpp:325 | `AbilityRing::VRender_456340` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| AbilityRing.cpp:423 | `AbilityRing::VUpdate_455ED0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildursprung des Rings; im freien Modus rechnet CoopComputeCollideRects in der Zelle des Rings (Task 7, 55e943fec) |  |
| AbilityRing.cpp:424 | `AbilityRing::VUpdate_455ED0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildursprung des Rings; im freien Modus rechnet CoopComputeCollideRects in der Zelle des Rings (Task 7, 55e943fec) |  |
| BaseAnimatedWithPhysicsGameObject.cpp:165 | `BaseAnimatedWithPhysicsGameObject::VRender_417DA0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BaseAnimatedWithPhysicsGameObject.cpp:166 | `BaseAnimatedWithPhysicsGameObject::VRender_417DA0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BeeSwarm.cpp:606 | `BeeSwarm::VRender_480AC0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BeeSwarm.cpp:607 | `BeeSwarm::VRender_480AC0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BeeSwarm.cpp:608 | `BeeSwarm::VRender_480AC0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BeeSwarm.cpp:609 | `BeeSwarm::VRender_480AC0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| BirdPortal.cpp:1168 | `BirdPortal::VPortalClipper_4533E0` | `field_10_pCamPos` | Anzeige | unveraendert: Schnittkante des Vogelportals (ScreenClipper, reine Anzeige) relativ zur Simulationskamera; im Bild einer anderen Zelle sitzt der Schnitt falsch, Task 6 begrenzt ihn auf das Bild (bekannte Abweichung) |  |
| Blood.cpp:71 | `Blood::ctor_4072B0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildposition beim Bau, Bauzelle gemerkt und beim Zeichnen verschoben (Task 7) |  |
| Blood.cpp:72 | `Blood::ctor_4072B0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildposition beim Bau, Bauzelle gemerkt und beim Zeichnen verschoben (Task 7) |  |
| CircularFade.cpp:84 | `CircularFade::VRender_47A080` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| CircularFade.cpp:85 | `CircularFade::VRender_47A080` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| CoopCells.cpp:580 | `CoopBuildContextScope::CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopCells.cpp:581 | `CoopBuildContextScope::CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopCells.cpp:587 | `CoopBuildContextScope::CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopCells.cpp:588 | `CoopBuildContextScope::CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopCells.cpp:600 | `CoopBuildContextScope::~CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopCells.cpp:601 | `CoopBuildContextScope::~CoopBuildContextScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:251 | `CoopViewRenderScope::CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:252 | `CoopViewRenderScope::CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:258 | `CoopViewRenderScope::CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:259 | `CoopViewRenderScope::CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:270 | `CoopViewRenderScope::~CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| CoopView.cpp:271 | `CoopViewRenderScope::~CoopViewRenderScope` | `field_2C_camera_offset` | Definition | unveraendert: Bau- bzw. Zeichen-Kontext (Task 5/7), stellt die Kamera danach zurueck |  |
| DoorFlame.cpp:121 | `?` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen) |  |
| DoorFlame.cpp:303 | `?` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen) |  |
| DoorLight.cpp:246 | `DoorLight::VRender_406370` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| DoorLight.cpp:247 | `DoorLight::VRender_406370` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Dove.cpp:445 | `Dove::VUpdate_40F430` | `field_10_pCamPos` | Regel | im freien Modus: lebt, solange sie im Bild einer aktiven Zelle ist (CoopInActiveCamera) | Effekte |
| Dove.cpp:451 | `Dove::VUpdate_40F430` | `field_10_pCamPos` | Regel | im freien Modus: lebt, solange sie im Bild einer aktiven Zelle ist (CoopInActiveCamera) | Effekte |
| FG1.cpp:240 | `FG1::ctor_4539C0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: FG1 je aktiver Zelle mit Heimatzelle (Task 7) |  |
| FG1.cpp:241 | `FG1::ctor_4539C0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: FG1 je aktiver Zelle mit Heimatzelle (Task 7) |  |
| FlintLockFire.cpp:365 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:366 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:372 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:373 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:380 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:381 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:389 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| FlintLockFire.cpp:392 | `FlintLockFire::VRender_41B0F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| GasCountDown.cpp:73 | `GasCountDown::ctor_40BF60` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildschirm-Overlay, nur in eigener Zelle gezeichnet (Task 7) |  |
| GasCountDown.cpp:75 | `GasCountDown::ctor_40BF60` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildschirm-Overlay, nur in eigener Zelle gezeichnet (Task 7) |  |
| Gibs.cpp:285 | `Gibs::VRender_408200` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| HintFly.cpp:1462 | `HintFly::ctor_42A820` | `field_10_pCamPos` | Anzeige | unveraendert: Bildposition beim Bau, nur Zeichnen liest sie (Task-7-Minor) |  |
| HintFly.cpp:1463 | `HintFly::ctor_42A820` | `field_10_pCamPos` | Anzeige | unveraendert: Bildposition beim Bau, nur Zeichnen liest sie (Task-7-Minor) |  |
| LCDScreen.cpp:392 | `LCDScreen::VUpdate_4341B0` | `field_10_pCamPos` | Relativ zur Zelle | CoopCameraOffsetOf: Laufschrift relativ zum Bild der Zelle des Schirms | Effekte |
| LCDScreen.cpp:393 | `LCDScreen::VUpdate_4341B0` | `field_10_pCamPos` | Relativ zur Zelle | CoopCameraOffsetOf: Laufschrift relativ zum Bild der Zelle des Schirms | Effekte |
| LCDScreen.cpp:432 | `LCDScreen::VRender_434400` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LCDStatusBoard.cpp:106 | `LCDStatusBoard::ctor_4418E0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildschirm-Overlay, nur in eigener Zelle gezeichnet (Task 7) |  |
| LCDStatusBoard.cpp:107 | `LCDStatusBoard::ctor_4418E0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bildschirm-Overlay, nur in eigener Zelle gezeichnet (Task 7) |  |
| LiftPoint.cpp:613 | `LiftPoint::VRender_435780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LiftPoint.cpp:616 | `LiftPoint::VRender_435780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LiftPoint.cpp:658 | `LiftPoint::VRender_435780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LiftPoint.cpp:659 | `LiftPoint::VRender_435780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LightEffect.cpp:80 | `LightEffect::VRender_4067F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| LightEffect.cpp:81 | `LightEffect::VRender_4067F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| MainMenu.cpp:2737 | `Menu::GameSpeak_Update_47CBD0` | `field_10_pCamPos` | Menue/Spielende | unveraendert |  |
| MainMenu.cpp:2738 | `Menu::GameSpeak_Update_47CBD0` | `field_10_pCamPos` | Menue/Spielende | unveraendert |  |
| Map.cpp:1279 | `Map::Rect_Location_Relative_To_Active_Camera_4448C0` | `field_2C_camera_offset` | Definition | unveraendert |  |
| Map.cpp:1284 | `Map::Rect_Location_Relative_To_Active_Camera_4448C0` | `field_2C_camera_offset` | Definition | unveraendert |  |
| Map.cpp:1289 | `Map::Rect_Location_Relative_To_Active_Camera_4448C0` | `field_2C_camera_offset` | Definition | unveraendert |  |
| Map.cpp:1291 | `Map::Rect_Location_Relative_To_Active_Camera_4448C0` | `field_2C_camera_offset` | Definition | unveraendert |  |
| Map.cpp:2000 | `Map::GoTo_Camera_445050` | `field_2C_camera_offset` | Definition | unveraendert (GoTo_Camera_445050 setzt die Kamera) |  |
| Map.cpp:2001 | `Map::GoTo_Camera_445050` | `field_2C_camera_offset` | Definition | unveraendert (GoTo_Camera_445050 setzt die Kamera) |  |
| Map.cpp:2098 | `Map::GoTo_Camera_445050` | `field_2C_camera_offset` | Definition | unveraendert (GoTo_Camera_445050 setzt die Kamera) |  |
| Map.cpp:2146 | `Map::GoTo_Camera_445050` | `field_10_pCamPos` | Definition | unveraendert (GoTo_Camera_445050 setzt die Kamera) |  |
| MeatSaw.cpp:442 | `MeatSaw::VRender_439F50` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| MeatSaw.cpp:445 | `MeatSaw::VRender_439F50` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Mine.cpp:280 | `Mine::VRender_43A970` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Mine.cpp:281 | `Mine::VRender_43A970` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| MotionDetector.cpp:336 | `MotionDetector::VRender_438250` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| MotionDetector.cpp:338 | `MotionDetector::VRender_438250` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| OrbWhirlWindParticle.cpp:58 | `OrbWhirlWindParticle::VRender_48C430` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| OrbWhirlWindParticle.cpp:62 | `OrbWhirlWindParticle::VRender_48C430` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ParamiteWeb.cpp:150 | `ParamiteWeb::VRender_48AB10` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ParamiteWeb.cpp:151 | `ParamiteWeb::VRender_48AB10` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ParticleBurst.cpp:301 | `ParticleBurst::VRender_40D7F0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Rope.cpp:167 | `Rope::VRender_458780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Rope.cpp:181 | `Rope::VRender_458780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Rope.cpp:190 | `Rope::VRender_458780` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ScreenManager.cpp:126 | `ScreenManager::ctor_406830` | `field_10_pCamPos` | Definition | unveraendert |  |
| ScreenWave.cpp:63 | `ScreenWave::ctor_462A70` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: im freien Modus beim Zeichnen neu gerechnet (Task 7) |  |
| ScreenWave.cpp:64 | `ScreenWave::ctor_462A70` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: im freien Modus beim Zeichnen neu gerechnet (Task 7) |  |
| ScreenWave.cpp:216 | `ScreenWave::VRender_463130` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ScreenWave.cpp:217 | `ScreenWave::VRender_463130` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Shadow.cpp:57 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:78 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:100 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:102 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:110 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:117 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:131 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| Shadow.cpp:148 | `Shadow::Calculate_Position_462040` | `field_10_pCamPos` | Anzeige | unveraendert: Schatten, nur Zeichnen liest die Felder (Task-7-Durchgang) |  |
| SnoozeParticle.cpp:230 | `SnoozeParticle::VRender_464620` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| Spark.cpp:200 | `Spark::VRender_477ED0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ThrowableTotalIndicator.cpp:278 | `ThrowableTotalIndicator::VRender_41B810` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| TimedMine.cpp:205 | `TimedMine::VRender_408960` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| TimedMine.cpp:207 | `TimedMine::VRender_408960` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| UXB.cpp:589 | `UXB::VRender_4896C0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| UXB.cpp:592 | `UXB::VRender_4896C0` | `field_10_pCamPos` | Anzeige | unveraendert (Zeichnen: Kamera zeigt auf das lokale Bild) |  |
| ZapLine.cpp:152 | `ZapLine::CalculateSourceAndDestinationPositions_478CF0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bauzelle gemerkt, in anderer Bildzelle nicht gezeichnet (Task 7) |  |
| ZapLine.cpp:153 | `ZapLine::CalculateSourceAndDestinationPositions_478CF0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bauzelle gemerkt, in anderer Bildzelle nicht gezeichnet (Task 7) |  |
| ZapLine.cpp:154 | `ZapLine::CalculateSourceAndDestinationPositions_478CF0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bauzelle gemerkt, in anderer Bildzelle nicht gezeichnet (Task 7) |  |
| ZapLine.cpp:155 | `ZapLine::CalculateSourceAndDestinationPositions_478CF0` | `field_10_pCamPos` | Relativ zur Zelle | unveraendert: Bauzelle gemerkt, in anderer Bildzelle nicht gezeichnet (Task 7) |  |

## Suche (a): Kamerawechsel (`SetActiveCam_444660`, `SetActiveCameraDelayed_444CA0`)

| Datei:Zeile | Funktion | Suchwort | Einordnung | Umsetzung | Gruppe |
|---|---|---|---|---|---|
| Abe.cpp:5142 | `Abe::Motion_17_HoistIdle_4269E0` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: Hochziehen in die Zelle darueber zieht die Simulationskamera (auch beim Nicht-Eigner); CoopCameraFallback holt sie zum Eigner zurueck |  |
| Abe.cpp:5781 | `Abe::IntoPortalStates_4262A0` | `SetActiveCam_444660` | Kamera-Steuerung | Task 11: Vogelportal fragt vorher (`CoopTravelGate`, Abschnitt "Abfrage beim Abschnittswechsel") |  |
| Abe.cpp:7401 | `Abe::Motion_61_Respawn_42CD20` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Respawn am Speicherpunkt (Task 9) |  |
| Abe.cpp:8397 | `Abe::Motion_81_InsideWellExpress_431320` | `SetActiveCam_444660` | Kamera-Steuerung | Brunnen-Express zieht die Simulationskamera zum Benutzer; Rueckfall holt sie zum Eigner. Task 11: in einen anderen Pfad/Level nur nach Abfrage |  |
| Abe.cpp:8401 | `Abe::Motion_81_InsideWellExpress_431320` | `SetActiveCam_444660` | Kamera-Steuerung | Brunnen-Express zieht die Simulationskamera zum Benutzer; Rueckfall holt sie zum Eigner. Task 11: in einen anderen Pfad/Level nur nach Abfrage |  |
| Abe.cpp:8688 | `Abe::Motion_88_HandstoneBegin_430590` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Handstein-Vorschau bewegt die Simulationskamera. Bekannte Abweichung: das lokale Bild folgt dem Koerper (CoopView), die Vorschau ist im freien Modus nicht zu sehen |  |
| Abe.cpp:8812 | `Abe::Motion_88_HandstoneBegin_430590` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Handstein-Vorschau bewegt die Simulationskamera. Bekannte Abweichung: das lokale Bild folgt dem Koerper (CoopView), die Vorschau ist im freien Modus nicht zu sehen |  |
| Abe.cpp:8822 | `Abe::Motion_88_HandstoneBegin_430590` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Handstein-Vorschau bewegt die Simulationskamera. Bekannte Abweichung: das lokale Bild folgt dem Koerper (CoopView), die Vorschau ist im freien Modus nicht zu sehen |  |
| Abe.cpp:10223 | `Abe::Motion_156_DoorEnter_42D370` | `SetActiveCam_444660` | Kamera-Steuerung | Tuer im selben Pfad zieht die Simulationskamera zum Benutzer (Spec: nur der eine Abe geht durch); Rueckfall holt sie zum Eigner. Task 11: Tuer in einen anderen Pfad/Level nur nach Abfrage |  |
| BaseAliveGameObject.cpp:600 | `BaseAliveGameObject::MapFollowMe_401D30` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:602 | `BaseAliveGameObject::MapFollowMe_401D30` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:631 | `BaseAliveGameObject::MapFollowMe_401D30` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:633 | `BaseAliveGameObject::MapFollowMe_401D30` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:717 | `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:728 | `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:739 | `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| BaseAliveGameObject.cpp:750 | `BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90` | `SetActiveCameraDelayed_444CA0` | Kamera-Steuerung | unveraendert: schon begrenzt (CoopMayTriggerCamera / CoopMayStepCamera, Task 6) |  |
| CoopState.cpp:209 | `CoopCameraFallback` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Kamera-Rueckfall zum Eigner |  |
| CreditsController.cpp:63 | `CreditsController::VUpdate_40D020` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| CreditsController.cpp:68 | `CreditsController::VUpdate_40D020` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| DDCheat.cpp:497 | `DDCheat::Teleport_409CE0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| DemoPlayback.cpp:128 | `DemoPlayback::VUpdate_451960` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:135 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:141 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:197 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:208 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:221 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| GameEnderController.cpp:229 | `GameEnderController::VUpdate_41C860` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1011 | `Menu::CopyRight_Update_47B4C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1018 | `Menu::CopyRight_Update_47B4C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1122 | `Menu::FMV_Select_Update_47E8D0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1619 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1626 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1640 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1644 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1667 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1673 | `Menu::GoToSelectedMenuPage_47BC50` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1776 | `Menu::ToLoading_47B7E0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1803 | `Menu::GameSpeak_Render_47D700` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:1807 | `Menu::GameSpeak_Render_47D700` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2195 | `Menu::NewGameStart_47B9C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2203 | `Menu::NewGameStart_47B9C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2327 | `Menu::Option_GoTo_Selected_Update_47C2C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2332 | `Menu::Option_GoTo_Selected_Update_47C2C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2337 | `Menu::Option_GoTo_Selected_Update_47C2C0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:2697 | `Menu::Options_WaitForScreenTrans_Update_47C760` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3070 | `Menu::FMV_Or_Level_Select_To_Back_Update_47EC70` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3134 | `Menu::GoTo_ControllerConfigure_Or_Back_AfterScreenTrans_Update_47F330` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3139 | `Menu::GoTo_ControllerConfigure_Or_Back_AfterScreenTrans_Update_47F330` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3605 | `Menu::To_ShowAbeMotions_ChangeCamera_Update_47F8A0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3648 | `Menu::Credits_Update_47F190` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3655 | `Menu::Credits_Update_47F190` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3844 | `Menu::ToggleMotions_Update_47C800` | `SetActiveCameraDelayed_444CA0` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3848 | `Menu::ToggleMotions_Update_47C800` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3887 | `Menu::Toggle_Motions_Screens_Update_47C8F0` | `SetActiveCameraDelayed_444CA0` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3891 | `Menu::Toggle_Motions_Screens_Update_47C8F0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3917 | `Menu::MotionsScreen_Back_Update_47CA10` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3967 | `Menu::Load_BackToMainScreen_Update_47DA40` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3971 | `Menu::Load_BackToMainScreen_Update_47DA40` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| MainMenu.cpp:3997 | `Menu::GamespeakBack_WaitForScreenTrans_Update_47D650` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| Map.cpp:372 | `Map::Init_443EE0` | `SetActiveCam_444660` | Definition | unveraendert |  |
| Map.cpp:419 | `Map::SetActiveCam_444660` | `SetActiveCam_444660` | Definition | unveraendert |  |
| Map.cpp:1136 | `Map::SetActiveCameraDelayed_444CA0` | `SetActiveCameraDelayed_444CA0` | Definition | unveraendert |  |
| PauseMenu.cpp:592 | `PauseMenu::VUpdate_44DFB0` | `SetActiveCam_444660` | Menue/Spielende | unveraendert: Menue, Abspann, Demo, Cheat oder Spielende - nicht im freien Netzspiel |  |
| SaveGame.cpp:143 | `SaveGame::LoadFromMemory_459970` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Spielstand laden (beide PCs) |  |
| Slig.cpp:424 | `Slig::dtor_465320` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Besessenheit endet, Kamera zurueck zum Besitzer; ist der Besitzer nicht Eigner, holt der Rueckfall sie zurueck |  |
| Slig.cpp:446 | `Slig::dtor_465320` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Besessenheit endet, Kamera zurueck zum Besitzer; ist der Besitzer nicht Eigner, holt der Rueckfall sie zurueck |  |
| Slig.cpp:4690 | `Slig::Brain_Death_46C3A0` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Besessenheit endet, Kamera zurueck zum Besitzer; ist der Besitzer nicht Eigner, holt der Rueckfall sie zurueck |  |
| Slig.cpp:4771 | `Slig::Brain_DeathDropDeath_46C5A0` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Besessenheit endet, Kamera zurueck zum Besitzer; ist der Besitzer nicht Eigner, holt der Rueckfall sie zurueck |  |
| Slig.cpp:4794 | `Slig::Brain_ReturnControlToAbeAndDie_46C760` | `SetActiveCam_444660` | Kamera-Steuerung | unveraendert: Besessenheit endet, Kamera zurueck zum Besitzer; ist der Besitzer nicht Eigner, holt der Rueckfall sie zurueck |  |

## Abfrage beim Abschnittswechsel (Task 11)

Nur im freien Modus (`CoopFreeRoam()`: Netzwerksitzung ohne `-coop_leash` beim Host, seit Task 12 Standard), nur im Coop-Build. Jeder Weg eines Spielers (Held oder gerittener Elum) in einen
**anderen Pfad oder ein anderes Level** fragt den anderen Spieler; Ziele im selben Pfad fragen nie. Logik engine-frei in
`Source/AliveLibCommon/Netplay/TravelPrompts.hpp` (StepTravelPrompts, Unit-Tests `TravelPrompts.*`), Anbindung in
`Source/AliveLibAO/CoopTravel.cpp`. Zeilen Stand Task-11-Fix-1.

| Weg | Datei:Zeile | Was passiert ohne Zustimmung |
|---|---|---|
| Bildschirmrand links/rechts auf einer Linie (PathTransition-TLV) | Map.cpp:1191 (`SetActiveCameraDelayed_444CA0`), BaseAliveGameObject.cpp:607/664 (`CoopFreeRoamPathExit`, auch ausserhalb der Kamerazelle) | bleibt am Rand stehen (Bewegung des Frames zurueck); die Frage bleibt offen, solange er auf dem Feld steht; bei Ja reist er sofort |
| Tuer (Door-TLV, Ziel anderer Pfad/Level) | Abe.cpp:10290 (`Motion_156_DoorEnter`, Zustand 3, vor ResetPath) | wartet unsichtbar in der Tuer; bei Nein (oder eigenem Nein) kommt er heraus |
| Brunnen-Express (Ziel anderer Pfad/Level) | Abe.cpp:8429 (`Motion_81_InsideWellExpress`) | wartet im Brunnen; bei Nein schiesst er aus demselben Brunnen (wie der Lines-Rueckweg) |
| Vogelportal (Abe-Portal) | BaseAliveGameObject.cpp:223/236 (`CoopPortalAllowed` in `IntoBirdPortal_402350`, vor dem Sprung) | springt nicht hinein, wartet davor; die Frage bleibt offen, solange er beim offenen Portal steht |

Ablauf: `CoopStepTravelPrompts` (Game.cpp:447, Anfang jedes Frames) liest Ausgang und Antworten beider Slots
(`CoopNetplayAnswer`, Bits `kCoopYes`/`kCoopNo` aus dem Lockstep-Frame, in Takten ohne Simulationsframe gemerkt) und
erteilt die Zustimmung (verfaellt nach 120 Frames); der Ausgang laesst den Spieler im naechsten Durchlauf durch
(`CoopTravelGate` = eGo); am Rand loest `CoopTravelBeforeScreenChange` (Game.cpp:679, nach allen Updates) den Wechsel aus,
wenn er noch auf dem Feld steht. Nach dem Wechsel (`CoopTravelOnScreenChange`, Map.cpp:833; gilt nur als Reise, wenn er
ins gemerkte Ziel fuehrt, sonst wird sie abgebrochen) landen die anderen lebenden Abes am Rand
sofort neben dem Ausloeser; bei Tuer, Brunnen und Portal warten sie unsichtbar, bis der Reisende abgesetzt ist
(`CoopTravelArrived`: Abe.cpp:10441 Tuer, 8561 Brunnen, 5802 Portal). Solange setzt `CoopSettleArrival` keine
Speicherpunkte (CoopState.cpp:885, task-9-rereview Minor 2). Ein PathTransition-Feld allein oeffnet keine Frage.

Nicht gefragt: Hochziehen und Fallen ueber eine PathTransition oben/unten sowie ein Rand im Sprung oder Flug (laesst sich
nicht anhalten) - die anderen reisen ohne Frage mit (`ReiseOhneFrage`). Respawn/Neustart (Abe.cpp:7420),
Handstein-Vorschau (8777/8901/8911), Spielstand laden, Pfadwechsel besessener Gegner: unveraendert. Bei jedem Pfadwechsel
ohne Abfrage wird geholt, wer in Tuer, Brunnen oder Portal wartet (task-11-review C1); ohne Ausloeser am Rand wartet er
unsichtbar, bis die Kamera in den Pfad des Ankers zurueckkehrt (hoechstens 600 Frames).

## Suche (b): `sControlledCharacter_50767C` / `sActiveHero_507678` in Regeln nach Naehe oder Vorhandensein eines Helden

Jede Fundstelle der beiden Namen ist eingeordnet: einzeln, wo eine Regel nach Naehe oder Vorhandensein **eines** Helden
entscheidet; sonst je Datei (die Stelle laeuft im Kontext eines bestimmten Helden oder ist keine solche Regel).

### Einzeln

| Datei:Zeile | Funktion | Einordnung | Umsetzung | Gruppe |
|---|---|---|---|---|
| BackgroundGlukkon.cpp:165 | `BackgroundGlukkon::VUpdate_41DD60` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Fallen |
| BackgroundGlukkon.cpp:181 | `BackgroundGlukkon::VUpdate_41DD60` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Fallen |
| BackgroundGlukkon.cpp:197 | `BackgroundGlukkon::VUpdate_41DD60` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Fallen |
| BackgroundGlukkon.cpp:213 | `BackgroundGlukkon::VUpdate_41DD60` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Fallen |
| Bat.cpp:248 | `Bat::VUpdate_404950` | Regel | unveraendert: Schrumpf-Zustand am Spielende, gilt fuer beide |  |
| BeeNest.cpp:122 | `BeeNest::VUpdate_480F30` | Regel | CoopFreeRoamTargetHero: Schwarm jagt zuerst den Abe in seiner Zelle | Fallen |
| BeeSwarm.cpp:157 | `BeeSwarm::VScreenChange_480D40` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarm.cpp:286 | `BeeSwarm::VUpdate_47FF50` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarm.cpp:299 | `BeeSwarm::VUpdate_47FF50` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarm.cpp:314 | `BeeSwarm::VUpdate_47FF50` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarm.cpp:317 | `BeeSwarm::VUpdate_47FF50` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarm.cpp:321 | `BeeSwarm::VUpdate_47FF50` | Regel | CoopBeeTargetScope: im Update meint sActiveHero_507678 den gejagten Abe | Fallen |
| BeeSwarmHole.cpp:106 | `BeeSwarmHole::VUpdate_478320` | Regel | CoopFreeRoamTargetHero | Fallen |
| Bullet.cpp:164 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:166 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:171 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:173 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:177 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:179 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:184 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:185 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:201 | `Bullet::VUpdate_408E30` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Z-Kugel) | Gegner |
| Bullet.cpp:293 | `Bullet::ShootObject_409400` | Regel | trifft im freien Modus auch den besessenen Slig des anderen Slots (CoopRiderSlot), aber nur Ziele im Bild der Zelle, in der die Kugel fliegt (CoopObjInCameraOf, Review I1, Fix 2) | Gegner |
| DeathGas.cpp:102 | `DeathGas::VScreenChanged_41D700` | Regel | unveraendert: nur "Held vorhanden" (Zeiger), im Spiel nie null |  |
| DoorLight.cpp:204 | `DoorLight::VUpdate_4060A0` | Anzeige (Ton) | unveraendert: nur Musikwahl |  |
| Dove.cpp:339 | `Dove::VUpdate_40F430` | Regel | im freien Modus: irgendein gesteuerter Koerper naeher als 100 | Effekte |
| FallingItem.cpp:222 | `FallingItem::VUpdate_41A120` | Anzeige (Ton) | unveraendert: nur Fall-Ton |  |
| GasCountDown.cpp:182 | `GasCountDown::DealDamage` | Regel | im freien Modus trifft das Gas jeden Helden | Fallen |
| HoneySack.cpp:256 | `HoneySack::VUpdate_42BFE0` | Regel | CoopFreeRoamTargetHero | Fallen |
| InvisibleSwitch.cpp:80 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:81 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:87 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:88 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:91 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:95 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:96 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:97 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:101 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| InvisibleSwitch.cpp:102 | `InvisibleSwitch::VUpdate_4335A0` | Regel | im freien Modus loest der erste Slot aus, dessen Koerper im Feld steht (CoopSlotBodyInRect) | Fallen |
| MeatSaw.cpp:206 | `MeatSaw::VScreenChanged_43A060` | Regel | im freien Modus bleibt die Saege, wenn irgendein gesteuerter Koerper naeher als 1024 ist | Fallen |
| MeatSaw.cpp:207 | `MeatSaw::VScreenChanged_43A060` | Regel | im freien Modus bleibt die Saege, wenn irgendein gesteuerter Koerper naeher als 1024 ist | Fallen |
| MotionDetector.cpp:225 | `MotionDetector::VUpdate_437E90` | Anzeige (Ton) | unveraendert: nur Ton |  |
| MotionDetector.cpp:262 | `MotionDetector::VUpdate_437E90` | Anzeige (Ton) | unveraendert: nur Ton |  |
| MovingBomb.cpp:398 | `MovingBomb::VUpdate_43B440` | Anzeige (Ton) | unveraendert: nur Warnton (Slot 0) |  |
| MovingBomb.cpp:400 | `MovingBomb::VUpdate_43B440` | Anzeige (Ton) | unveraendert: nur Warnton (Slot 0) |  |
| RollingBall.cpp:332 | `RollingBall::VUpdate_457AF0` | Regel | unveraendert: Schrumpf-Zustand am Spielende |  |
| SecurityDoor.cpp:119 | `SecurityDoor::IsPlayerNear` | Regel | im freien Modus: Koerper irgendeines Slots im Feld (CoopSlotBodyInRect) | Fallen |
| SecurityDoor.cpp:120 | `SecurityDoor::IsPlayerNear` | Regel | im freien Modus: Koerper irgendeines Slots im Feld (CoopSlotBodyInRect) | Fallen |
| SecurityOrb.cpp:194 | `SecurityOrb::VUpdate_436DF0` | Regel | gezappt wird der chantende Abe aus der Zelle der Kugel (CoopChantTarget, Review I2), sonst wie upstream | Fallen |
| SecurityOrb.cpp:215 | `SecurityOrb::VUpdate_436DF0` | Regel | gezappt wird der chantende Abe aus der Zelle der Kugel (CoopChantTarget, Review I2), sonst wie upstream | Fallen |
| SecurityOrb.cpp:218 | `SecurityOrb::VUpdate_436DF0` | Regel | gezappt wird der chantende Abe aus der Zelle der Kugel (CoopChantTarget, Review I2), sonst wie upstream | Fallen |
| SlingMudokon.cpp:452 | `SlingMudokon::Brain_0_GiveCode_46FEC0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:463 | `SlingMudokon::Brain_0_GiveCode_46FEC0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:480 | `SlingMudokon::Brain_0_GiveCode_46FEC0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:591 | `SlingMudokon::Brain_1_Spawn_470230` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:601 | `SlingMudokon::Brain_1_Spawn_470230` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:641 | `SlingMudokon::Brain_1_Spawn_470230` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:649 | `SlingMudokon::Brain_1_Spawn_470230` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:671 | `SlingMudokon::Brain_1_Spawn_470230` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:778 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:789 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:806 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:845 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:943 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| SlingMudokon.cpp:966 | `SlingMudokon::Brain_2_AskForPassword_4707B0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Mudokons |
| Slog.cpp:178 | `Slog::ctor_473050` | Regel | neuer Slog zielt im freien Modus auf CoopSightSlot | Gegner |
| Slog.cpp:180 | `Slog::ctor_473050` | Regel | neuer Slog zielt im freien Modus auf CoopSightSlot | Gegner |
| Slog.cpp:858 | `Slog::IsPlayerNear_471930` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Gegner |
| Slog.cpp:2271 | `Slog::Brain_1_Idle_4719C0` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Gegner |
| Slog.cpp:2507 | `Slog::Brain_2_ChasingAbe_470F50` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Gegner |
| Slog.cpp:2534 | `Slog::Brain_2_ChasingAbe_470F50` | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht | Gegner |

### Je Datei

| Datei | Zeilen | Einordnung | Begruendung |
|---|---|---|---|
| Abe.cpp | 585, 586, 775, 1018, 1162, 1166, 1206, 1210, 1236, 1313, 1453, 1804, 1840, 2675, 2775, 2781, 2783, 2788, 2792, 2882, 3211, 3262, 3267, 3404, 3406, 3940, 4000, 4011, 4013, 4018, 4022, 4024, 4028, 4032, 4034, 7318, 7319, 7595, 7596, 7597, 7598, 7604, 7605, 7606, 7610, 7612, 7613, 7614, 7615, 7616, 7617, 7618, 7619, 7620, 7632, 7689, 9214, 9470, 9472, 9582, 9587, 9834, 9964, 10030, 10034, 10042, 10057, 10062 | Definition | Update des Helden selbst: Kontext ist der eigene Slot (Game.cpp, Stufe 1) |
| AbilityRing.cpp | 203, 497 | Definition | entsteht im Kontext des Helden |
| Animation.cpp | 203, 207 | Definition | Wurf im Kontext (Stufe 1) |
| BaseAliveGameObject.cpp | 517, 568, 602, 633, 706 | Kamera-Steuerung | Kamerawechsel, Task 6 |
| BirdPortal.cpp | 230, 232, 236, 240, 409, 674, 675, 680, 681, 682, 694, 695, 696, 698, 921, 933, 934, 935, 938, 940, 946, 948, 1059, 1088, 1093, 1096, 1098, 1099, 1145 | Definition | laeuft im Kontext CoopPortalHero (Stufe 1) |
| ChimeLock.cpp | 222, 225 | Definition | Besitzer ueber CoopRiderSlot (Stufe 1) |
| CoopState.cpp | 83, 229, 232, 234, 236, 342, 357, 427, 450, 528, 570, 572, 582, 673, 675, 796 | Definition | Coop-Verwaltung selbst |
| DDCheat.cpp | 212, 232, 256, 257, 258, 262, 267, 272, 299, 301, 302, 335, 339, 340, 518, 519, 520, 524, 526, 527, 528, 533, 538, 568, 573, 575, 576, 577, 582, 583 | Menue/Spielende | Cheat |
| DemoPlayback.cpp | 105, 106 | Menue/Spielende | Demo |
| Door.cpp | 94, 97, 445 | Definition | CoopDoorHero (Stufe 1) |
| Elum.cpp | 231, 267, 290, 307, 601, 653, 655, 659, 678, 829, 838, 840, 1070, 1122, 1141, 1146, 1158, 1212, 1251, 1283, 1295, 1421, 1452, 1503, 1521, 1565, 1589, 1617, 1630, 1656, 1903, 1905, 1909, 1915, 1973, 2003, 2039, 2071, 2116, 2118, 2290, 2436, 2438, 2463, 2497, 2530, 2672, 2681, 2802, 2946, 3029, 3117, 3127, 3452, 3474, 3515, 3545, 3618, 3619, 3756, 3758, 3789, 3791, 3803, 3809, 3811, 3812, 3813, 3824, 3826, 3827, 3828, 3874, 3981, 4013, 4014, 4024 | Regel | laeuft im Kontext des Reiters bzw. von CoopAiTargetHero (Stufe 1; Task 8: zuerst der Abe in seiner Zelle) |
| Events.cpp | 49 | Definition | Ereignis-Slot des laufenden Kontexts |
| Factory.cpp | 1121, 1123, 1124, 1126, 1127, 1128, 1131, 2605, 2607, 2610, 2616, 2618 | Definition | Bau von Abe 1 bzw. Ring-Abbruch im Kontext des Helden |
| FootSwitch.cpp | 158, 179, 181, 183, 185 | Regel | jeder lebende Held (Stufe 1) |
| Game.cpp | 335, 336, 479, 481, 485, 493, 494, 500, 501, 508, 514, 516, 522, 526, 527 | Definition | Kontext-Umschaltung im Spieltakt |
| GameEnderController.cpp | 97, 100, 134, 195, 204 | Menue/Spielende | Spielende |
| MainMenu.cpp | 2139, 2141, 2142, 2196, 2197, 2206, 2207, 2212, 3520, 3522, 3523, 3534, 3540 | Menue/Spielende | Menue |
| Map.cpp | 510, 511, 514, 520, 521, 524, 641, 1642, 2105, 2107, 2110, 2139 | Kamera-Steuerung | Pfadwechsel/GoTo_Camera: Abe 1 als Traeger (Task 10/11) bzw. Purpur-Licht |
| Meat.cpp | 151, 158 | Regel | Sack: jeder Held (Stufe 1) |
| Midi.cpp | 967 | Definition | Ressourcen |
| Mudokon.cpp | 428, 432, 434, 538, 708, 742, 743, 749, 930, 939, 941, 1015, 1016, 1017, 1018, 1019, 1020, 1143, 1234, 1235, 1239, 1240, 1295, 2819, 3300, 3337, 3346, 3358, 3362, 3366, 3372, 3691, 3740, 3746, 3895, 3901, 3932, 3933, 3939, 3945, 3984, 3995, 4000, 4013, 4041 | Regel | laeuft im Kontext seines Besitzers (CoopMudokonHero, Stufe 1); Besitz nach Sprecherzelle (Task 8) |
| MusicController.cpp | 453, 665 | Anzeige (Ton) | Musik, auf beiden PCs gleich |
| Paramite.cpp | 207, 552, 1032, 1036, 1568, 1572, 1828, 1832, 3034, 3416, 3467, 3539, 3593, 3629, 3684, 3855 | Regel | CoopAiTargetHero (Stufe 1; Task 8: zuerst der Abe in seiner Zelle) |
| RockSack.cpp | 91, 96, 101 | Regel | Sack: jeder Held (Stufe 1) |
| SaveGame.cpp | 69, 71, 72, 73, 74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 91, 92, 93, 94, 95, 96, 98, 99, 100, 102, 104, 108, 110, 137, 138, 139, 141, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 361, 363, 368, 369, 370, 371, 372, 374, 380, 381, 382, 383, 384, 385, 386, 387, 389, 393 | Definition | Spielstand: Abe 1 als Traeger, Stufe 1 / Task 9 |
| Scrab.cpp | 334, 338, 1011, 1054, 1064, 1066, 1067, 1080, 1280 | Regel | CoopAiTargetHero (Stufe 1; Task 8: zuerst der Abe in seiner Zelle) |
| SecurityClaw.cpp | 278, 281, 300, 302 | Regel | CoopAiTargetHero (Stufe 1; Task 8: zuerst der Abe in seiner Zelle) |
| Shrykull.cpp | 107, 109, 110, 111, 112, 115, 178, 338 | Definition | laeuft im Kontext CoopShrykullHero (Stufe 1) |
| Slig.cpp | 409, 430, 439, 513, 515, 518, 725, 730, 1007, 1039, 1099, 1151, 1443, 1578, 1591, 1593, 1658, 1925, 2486, 2614, 2692, 2730, 2763, 2852, 2934, 3155, 3191, 3228, 3251, 3406, 3667, 3750, 3879, 4160, 4161, 4162, 4166, 4168, 4174, 4185, 4224, 4338, 4364, 4365, 4366, 4367, 4375, 4379, 4380, 4381, 4382, 4391, 4403, 4406, 4408, 4410, 4411, 4412, 4419, 4537, 4539, 4540, 4541, 4542, 4543, 4612, 4629, 4674, 4685, 4700, 4764, 4767, 4785, 4787, 4789, 4834, 4842, 4853, 4855, 4891, 4892, 4893, 4894, 4911, 4975, 4976, 4977, 4978, 4979, 5063, 5084, 5085, 5086, 5087, 5089, 5090, 5102, 5116, 5119, 5121, 5123, 5125, 5131, 5174, 5181, 5183, 5196, 5205, 5236, 5244, 5254, 5255, 5258, 5260, 5309, 5312, 5314, 5322, 5332, 5344, 5346, 5357, 5366, 5373, 5376, 5378, 5380, 5381, 5382, 5389, 5418, 5430, 5446, 5451, 5458, 5464, 5493, 5494, 5495, 5496, 5503, 5504, 5515, 5530, 5540, 5549, 5678, 5721, 5722, 5723, 5724, 5730, 5736, 5742, 5743, 5744, 5745, 5764, 5814, 5815, 5816, 5817, 5824, 5888 | Regel | Sicht-Kontext (Game.cpp, CoopSightSlot): sActiveHero_507678 und sControlledCharacter_50767C meinen den Slot, der in der Zelle steht (Task 8); Zuweisungen nur beim besessenen Slig (eigener Kontext, Stufe 1) |
| TestAnimation.cpp | 90, 91, 92 | Menue/Spielende | Test |

## Ausloeser am globalen Chant-Ereignis `kEventAbeOhm_8` (Review I2, Fix 1)

`Event_Get_417250` liest die Ereignisplaetze aller Spieler ohne Position. Upstream kam ein Chant immer aus dem einen
Bild; im freien Modus kaeme er sonst aus jeder Zelle. Diese Stellen fragen im freien Modus `CoopEventFromCellOf`:
nur ein Chant, dessen Abe im Bild der Zelle des Beobachters steht. Einordnung: **Relativ zur Zelle** (Gruppe Gegner/Fallen, Fix 1).
Zeilen auf Stand `55e943fec`.

| Datei | Zeilen | Folge | Umsetzung |
|---|---|---|---|
| SecurityOrb.cpp | 183 | zappt | CoopEventFromCellOf; gezappt wird der chantende Abe (CoopChantTarget, Slot in field_112_pad) |
| SecurityClaw.cpp | 382 | zappt | CoopEventFromCellOf; gezappt wird der chantende Abe (CoopChantTarget, Slot in field_112) |
| Slig.cpp | 4167, 5322 | schiesst auf das gesehene Ziel | CoopEventFromCellOf (Slig-Position) |
| Slig.cpp | 5078, 5327, 5507 | Panik / Alarm | CoopEventFromCellOf (Slig-Position) |
| Slig.cpp | 1859 | Chant macht im Unsichtbarkeitsfeld sichtbar | CoopEventFromCellOf (Position des Ziels) |
| Paramite.cpp | 1076, 1500, 1541, 1850, 2340 | Flucht / Panik | CoopEventFromCellOf (Paramite-Position) |
| Scrab.cpp | 2717, 3327, 3366, 3630, 3669, 3909 | Panik | CoopEventFromCellOf (Scrab-Position) |
| HintFly.cpp | 1682, 1695, 1742, 1768, 1801, 1835, 1857 | Hinweisfliegen erscheinen/verschwinden | CoopEventFromCellOf (Position der Fliege) |
| BirdPortal.cpp | 447, 449 | Portal oeffnet/flieht | unveraendert: laeuft im Kontext CoopPortalHero, der Chant-Abe ist der Portal-Held (Stufe 1) |

## Ortsgebundene Ereignisse: Sprache und Geraeusch (Abschluss-Review C-I1)

Dieselbe Klasse wie der Chant: `kEventSpeaking_1`, `kEventSuspiciousNoise_10` und `kEventNoise_0` kamen upstream immer aus
dem einen Bild. Im freien Modus fragen diese Stellen `CoopEventFromCellOf` an der Position des Beobachters. Alarm
(`kEvent_Alarm_17`) und `kEvent_14` bleiben global. Einordnung: **Relativ zur Zelle**. Ohne freien Modus und im OFF-Build
wie upstream (`Event_Get_417250`).

| Datei | Stelle | Folge | Umsetzung |
|---|---|---|---|
| Slig.cpp | `Brain_Unknown_46B250` (Geraeusch, Sprache) | dreht sich um | CoopEventFromCellOf (Slig-Position) |
| Slig.cpp | `Brain_Sleeping_46B4E0` (Sprache) | wacht auf | CoopEventFromCellOf (Slig-Position) |
| Slig.cpp | `Brain_Idle_46D6E0` (Geraeusch, Sprache) | GetAlerted / Turn / Discussion | CoopEventFromCellOf (Slig-Position) |
| Slig.cpp | `Brain_Walking_46DE90` (Geraeusch, Sprache) | GetAlerted / Turn / Discussion | CoopEventFromCellOf (Slig-Position) |
| Dove.cpp | `VUpdate` (Sprache, Geraeusch) | Tauben fliegen auf | CoopEventFromCellOf (Tauben-Position); im freien Modus nur die Tauben derselben Zelle |
