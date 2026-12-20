#pragma once

// COOP: Entscheidung beim Respawn eines Helden. Header-only und engine-frei.
// Upstream laedt beim Respawn den ganzen Spielstand neu (Karte springt zum Pruefpunkt). Mit zwei Helden
// liesse das den lebenden Partner ausserhalb des Bildes zurueck. Daher:
//   eJoinPartner: der Partner lebt, der Tote kommt neben ihm zurueck, ohne Kartenwechsel.
//   eReload:      niemand lebt (oder es gibt keinen Partner): Neustart wie upstream.
//   eWait:        der Partner steckt mitten in seinem Respawn, nachdem er den Neustart schon ausgefuehrt hat;
//                 ein zweiter Neustart wuerde seinen unterbrechen, also warten und danach neben ihm erscheinen.
//   eOwnCheckpoint: nur frei im Abschnitt (freeRoam) und der Partner lebt: der Tote kommt an seinem eigenen
//                 Speicherpunkt zurueck (Schnappschuss), ohne Neustart; der Partner spielt weiter (Spec "Tod und Respawn").
enum class RespawnPlan
{
    eReload,
    eJoinPartner,
    eWait,
    eOwnCheckpoint,
};

constexpr RespawnPlan DecideRespawn(bool hasPartner, bool partnerRespawning, bool partnerPastReload, bool partnerAlive, bool freeRoam)
{
    if (!hasPartner)
    {
        return RespawnPlan::eReload;
    }
    if (partnerRespawning)
    {
        return partnerPastReload ? RespawnPlan::eWait : RespawnPlan::eReload;
    }
    if (!partnerAlive)
    {
        return RespawnPlan::eReload;
    }
    return freeRoam ? RespawnPlan::eOwnCheckpoint : RespawnPlan::eJoinPartner;
}

// COOP: Kann der Held bei eOwnCheckpoint wirklich an seinen Speicherpunkt? Nur mit gueltigem Schnappschuss, der im
// aktiven Pfad liegt; sonst stuende er gestrandet in einem anderen Pfad. Ist das nicht so, kommt er wie bei
// eJoinPartner neben dem Partner zurueck (nie ein Neustart, der Partner lebt ja).
constexpr bool OwnCheckpointReachable(bool snapshotValid, bool snapshotOnActivePath)
{
    return snapshotValid && snapshotOnActivePath;
}

// COOP: Anker der Ankunft nach einem Pfad-/Levelwechsel. activeMask: lebende Slots; recordedSlot: Ausloeser des
// Wechsels (nur Bildschirmrand, sonst -1); inCameraCellMask: Slots, deren (gefahrener) Koerper im aktiven Pfad in der
// neuen Kamerazelle steht. Bevorzugt den Ausloeser, sonst den ersten lebenden Slot im neuen Bild. -1: niemand dort,
// die Ankunft bleibt vorgemerkt (ein Slot ausserhalb steht noch auf Koordinaten des alten Pfades).
constexpr int SelectArrivalAnchor(unsigned int activeMask, int recordedSlot, unsigned int inCameraCellMask)
{
    const unsigned int candidates = activeMask & inCameraCellMask;
    if (recordedSlot >= 0 && recordedSlot < 32 && (candidates & (1u << recordedSlot)))
    {
        return recordedSlot;
    }
    for (int slot = 0; slot < 32; slot++)
    {
        if (candidates & (1u << slot))
        {
            return slot;
        }
    }
    return -1;
}

// COOP: Nach einem Pfad- oder Levelwechsel im freien Modus bekommen beide Slots den Ankunftspunkt als Speicherpunkt
// (CoopSetCheckpointsOnArrival). Geschrieben wird erst, wenn der Ankommende (Anker) lebt, im neuen Pfad steht, auf
// einer Linie steht (nicht mehr faellt, die Tuer hat ihn abgesetzt) und kein Kamerawechsel mehr laeuft.
constexpr bool ArrivalCheckpointReady(bool pending, bool anchorActive, bool anchorOnActivePath, bool anchorGrounded, bool mapIdle)
{
    return pending && anchorActive && anchorOnActivePath && anchorGrounded && mapIdle;
}

// Meldet der sterbende Held den Welt-Reset (kEventDeathReset)? Der Reset laesst alle Objekte sich loeschen; nur das
// Neuladen des ganzen Spielstands stellt sie wieder her. Kommt der Held aus seinem Schnappschuss oder neben dem Partner
// zurueck, bleibt die Welt stehen.
constexpr bool DeathResetsWorld(RespawnPlan plan, bool restoresFromSnapshot)
{
    return plan == RespawnPlan::eReload && !restoresFromSnapshot;
}

// Geht die Kamera mit dem Respawn mit? Upstream laedt den Spielstand und setzt damit die Kamera des Pruefpunkts.
// Kommt der Held im Coop nur aus seinem Schnappschuss zurueck (eReload, niemand lebt), muss das ebenso geschehen,
// sonst steht er am Pruefpunkt ausserhalb des Bildes. Neben dem Partner (eJoinPartner) bleibt die Kamera, wo sie ist.
constexpr bool CameraFollowsRespawn(RespawnPlan plan, bool restoredFromSnapshot)
{
    return plan == RespawnPlan::eReload && restoredFromSnapshot;
}
