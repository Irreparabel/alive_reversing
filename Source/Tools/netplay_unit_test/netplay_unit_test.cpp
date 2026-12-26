#include <gmock/gmock.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

#include "Netplay/ActiveCells.hpp"
#include "Netplay/BotInput.hpp"
#include "Netplay/CameraCell.hpp"
#include "Netplay/WorldResetPrompt.hpp"
#include "Netplay/CellCamera.hpp"
#include "Netplay/CameraOwner.hpp"
#include "Netplay/CellLeash.hpp"
#include "Netplay/ClipRect.hpp"
#include "Netplay/CoopPlayers.hpp"
#include "Netplay/DataHash.hpp"
#include "Netplay/DesyncReport.hpp"
#include "Netplay/ElumSurvival.hpp"
#include "Netplay/EventSlots.hpp"
#include "Netplay/ExclusiveLock.hpp"
#include "Netplay/SaveTransfer.hpp"
#include "Netplay/FirstMatchingHero.hpp"
#include "Netplay/Handshake.hpp"
#include "Netplay/HeroAlive.hpp"
#include "Netplay/HeroSnapshot.hpp"
#include "Netplay/InputSourceCache.hpp"
#include "Netplay/Lockstep.hpp"
#include "Netplay/MudokonOwner.hpp"
#include "Netplay/NetplayArgs.hpp"
#include "Netplay/NetplayInput.hpp"
#include "Netplay/NearestHero.hpp"
#include "Netplay/ObjectCell.hpp"
#include "Netplay/OutOfMap.hpp"
#include "Netplay/PauseOwner.hpp"
#include "Netplay/Protocol.hpp"
#include "Netplay/SessionEnd.hpp"
#include "Netplay/PullAlong.hpp"
#include "Netplay/RespawnPlan.hpp"
#include "Netplay/ScopedPlayerContext.hpp"
#include "Netplay/ScopedSlotValue.hpp"
#include "Netplay/ScreenChangeFollow.hpp"
#include "Netplay/StateHash.hpp"
#include "Netplay/TransitionPrompt.hpp"
#include "Netplay/TravelPrompts.hpp"
#include "Netplay/ViewSlot.hpp"

TEST(CoopPlayers, LeereTabelleKenntKeineHelden) {
    CoopPlayers<int*> t;
    EXPECT_EQ(0u, t.Count());
    EXPECT_EQ(-1, t.SlotOf(reinterpret_cast<int*>(1)));
    EXPECT_EQ(nullptr, t.HeroAt(0));
}

TEST(CoopPlayers, RegistriertZweiHeldenMitEigenemPadIndex) {
    int a{}, b{};
    CoopPlayers<int*> t;
    EXPECT_TRUE(t.Register(&a, 0));
    EXPECT_TRUE(t.Register(&b, 1));
    EXPECT_EQ(2u, t.Count());
    EXPECT_EQ(0, t.SlotOf(&a));
    EXPECT_EQ(1, t.SlotOf(&b));
    EXPECT_EQ(0u, t.PadIndexAt(0));
    EXPECT_EQ(1u, t.PadIndexAt(1));
}

TEST(CoopPlayers, LehntDrittenHeldenAb) {
    int a{}, b{}, c{};
    CoopPlayers<int*> t;
    t.Register(&a, 0);
    t.Register(&b, 1);
    EXPECT_FALSE(t.Register(&c, 0));
    EXPECT_EQ(2u, t.Count());
}

TEST(CoopPlayers, LehntDoppelteRegistrierungDesselbenHeldenAb) {
    int a{};
    CoopPlayers<int*> t;
    t.Register(&a, 0);
    EXPECT_FALSE(t.Register(&a, 1));
    EXPECT_EQ(0u, t.PadIndexAt(0));
}

TEST(CoopPlayers, AbmeldungGibtDenSlotFreiUndBehaeltDieUebrigen) {
    int a{}, b{}, c{};
    CoopPlayers<int*> t;
    t.Register(&a, 0);
    t.Register(&b, 1);
    t.Unregister(&a);
    EXPECT_EQ(1u, t.Count());
    EXPECT_EQ(-1, t.SlotOf(&a));
    EXPECT_EQ(1, t.SlotOf(&b));
    EXPECT_TRUE(t.Register(&c, 0));
    EXPECT_EQ(0, t.SlotOf(&c));
}

TEST(CoopPlayers, AbmeldungEinesUnbekanntenHeldenAendertNichts) {
    int a{}, fremd{};
    CoopPlayers<int*> t;
    t.Register(&a, 0);
    t.Unregister(&fremd);
    EXPECT_EQ(1u, t.Count());
}

TEST(CoopPlayers, SlotBleibtStabilUeberRegistrierungHinweg) {
    int a{}, b{};
    CoopPlayers<int*> t;
    t.Register(&a, 0);
    const s32 slotA = t.SlotOf(&a);
    t.Register(&b, 1);
    EXPECT_EQ(slotA, t.SlotOf(&a));
}

int main(int argc, char* argv[])
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}

TEST(ScopedPlayerContext, SetztBeideWerteImGueltigkeitsbereich) {
    int* hero = nullptr; u16 idx = 0;
    int zwei{};
    {
        ScopedPlayerContext<int*, u16> guard(hero, idx, &zwei, 1);
        EXPECT_EQ(&zwei, hero);
        EXPECT_EQ(1, idx);
    }
}

TEST(ScopedPlayerContext, StelltDieAltenWerteWiederHer) {
    int eins{}, zwei{};
    int* hero = &eins; u16 idx = 0;
    {
        ScopedPlayerContext<int*, u16> guard(hero, idx, &zwei, 1);
    }
    EXPECT_EQ(&eins, hero);
    EXPECT_EQ(0, idx);
}

TEST(ScopedPlayerContext, StelltAuchBeiFruehemRuecksprungWiederHer) {
    int eins{}, zwei{};
    int* hero = &eins; u16 idx = 0;
    const auto fn = [&]() {
        ScopedPlayerContext<int*, u16> guard(hero, idx, &zwei, 1);
        return;
    };
    fn();
    EXPECT_EQ(&eins, hero);
    EXPECT_EQ(0, idx);
}

TEST(ScopedSlotValue, SetztDenSlotwertImGueltigkeitsbereich) {
    int eins{}, zwei{};
    int* global = &eins;
    int* slot = &zwei;
    {
        ScopedSlotValue<int*> guard(global, slot);
        EXPECT_EQ(&zwei, global);
    }
}

TEST(ScopedSlotValue, StelltDenAeusserenWertWiederHer) {
    int eins{}, zwei{};
    int* global = &eins;
    int* slot = &zwei;
    {
        ScopedSlotValue<int*> guard(global, slot);
    }
    EXPECT_EQ(&eins, global);
}

TEST(ScopedSlotValue, SchreibtEineAenderungImGueltigkeitsbereichInDenSlotZurueck) {
    int eins{}, zwei{}, drei{};
    int* global = &eins;
    int* slot = &zwei;
    {
        ScopedSlotValue<int*> guard(global, slot);
        global = &drei; // der Held uebernimmt im eigenen Update einen anderen Charakter
    }
    EXPECT_EQ(&drei, slot);
    EXPECT_EQ(&eins, global);
}

TEST(ScopedSlotValue, ZweiSlotsBehaltenJederSeinenEigenenWert) {
    int eins{}, zwei{}, drei{}, vier{};
    int* global = &eins;
    int* slotA = &zwei;
    int* slotB = &drei;
    {
        ScopedSlotValue<int*> guard(global, slotA);
        global = &vier;
    }
    {
        ScopedSlotValue<int*> guard(global, slotB);
        EXPECT_EQ(&drei, global);
    }
    EXPECT_EQ(&vier, slotA);
    EXPECT_EQ(&drei, slotB);
}

TEST(ScopedSlotValue, VerschachtelungSchreibtJedemSlotSeinenEigenenWertZurueck) {
    int eins{}, zwei{}, drei{}, vier{}, fuenf{};
    int* global = &eins;
    int* slotA = &zwei;
    int* slotB = &drei;
    {
        ScopedSlotValue<int*> aussen(global, slotA);
        global = &vier;
        {
            ScopedSlotValue<int*> innen(global, slotB);
            global = &fuenf;
        }
        EXPECT_EQ(&fuenf, slotB);
        EXPECT_EQ(&vier, global);
    }
    EXPECT_EQ(&vier, slotA);
    EXPECT_EQ(&eins, global);
}

TEST(ScopedPlayerContext, VerschachtelungStelltInUmgekehrterReihenfolgeHer) {
    int eins{}, zwei{}, drei{};
    int* hero = &eins; u16 idx = 0;
    {
        ScopedPlayerContext<int*, u16> aussen(hero, idx, &zwei, 1);
        {
            ScopedPlayerContext<int*, u16> innen(hero, idx, &drei, 0);
            EXPECT_EQ(&drei, hero);
        }
        EXPECT_EQ(&zwei, hero);
        EXPECT_EQ(1, idx);
    }
    EXPECT_EQ(&eins, hero);
}

static u32 gReads0 = 0;
static u32 gReads1 = 0;
static u32 Lies0() { ++gReads0; return 0xAA; }
static u32 Lies1() { ++gReads1; return 0xBB; }

TEST(InputSourceCache, LiestJedeQuelleProFrameGenauEinmal) {
    gReads0 = 0;
    InputSourceCache c;
    c.BeginFrame();
    EXPECT_EQ(0xAAu, c.Read(0, &Lies0));
    EXPECT_EQ(0xAAu, c.Read(0, &Lies0));
    EXPECT_EQ(0xAAu, c.Read(0, &Lies0));
    EXPECT_EQ(1u, gReads0);
}

TEST(InputSourceCache, HaeltQuellenAuseinander) {
    gReads0 = 0; gReads1 = 0;
    InputSourceCache c;
    c.BeginFrame();
    EXPECT_EQ(0xAAu, c.Read(0, &Lies0));
    EXPECT_EQ(0xBBu, c.Read(1, &Lies1));
    EXPECT_EQ(1u, gReads0);
    EXPECT_EQ(1u, gReads1);
}

TEST(InputSourceCache, NeuerFrameLiestWiederNeu) {
    gReads0 = 0;
    InputSourceCache c;
    c.BeginFrame();
    c.Read(0, &Lies0);
    c.BeginFrame();
    c.Read(0, &Lies0);
    EXPECT_EQ(2u, gReads0);
}

TEST(InputSourceCache, OhneBeginFrameWirdNichtGelesen) {
    gReads0 = 0;
    InputSourceCache c;
    EXPECT_EQ(0u, c.Read(0, &Lies0));
    EXPECT_EQ(0u, gReads0);
}

TEST(EventSlots, ZweiSpielerImSelbenFrameUeberschreibenSichNicht) {
    int a{}, b{};
    EventSlots<int*> s;
    s.Broadcast(0, 1 /*kEventSpeaking_1*/, &a);
    s.Broadcast(1, 1, &b);
    s.Flip();
    EXPECT_EQ(&a, s.Get(0, 1));
    EXPECT_EQ(&b, s.Get(1, 1));
}

TEST(EventSlots, DerselbeSpielerUeberschreibtSeinenEigenenPlatz) {
    int a{}, b{};
    EventSlots<int*> s;
    s.Broadcast(0, 1, &a);
    s.Broadcast(0, 1, &b);
    s.Flip();
    EXPECT_EQ(&b, s.Get(0, 1));
}

TEST(EventSlots, EreignistypenSindUnabhaengig) {
    int a{}, b{};
    EventSlots<int*> s;
    s.Broadcast(0, 0 /*kEventNoise_0*/, &a);
    s.Broadcast(0, 1, &b);
    s.Flip();
    EXPECT_EQ(&a, s.Get(0, 0));
    EXPECT_EQ(&b, s.Get(0, 1));
}

TEST(EventSlots, LeererPlatzLiefertNullptr) {
    EventSlots<int*> s;
    EXPECT_EQ(nullptr, s.Get(0, 1));
    EXPECT_EQ(nullptr, s.Get(1, 1));
}

TEST(EventSlots, ResetActiveLeertNurDieAktiveSeite) {
    int a{};
    EventSlots<int*> s;
    s.Broadcast(0, 1, &a);   // schreibt in die inaktive Seite
    s.Flip();                 // macht sie aktiv
    EXPECT_EQ(&a, s.Get(0, 1));
    s.ResetActive();
    EXPECT_EQ(nullptr, s.Get(0, 1));
}

TEST(EventSlots, AusserhalbDesBereichsLiegendeIndizesSindFolgenlos) {
    int a{};
    EventSlots<int*> s;
    s.Broadcast(99, 1, &a);
    s.Broadcast(0, 99, &a);
    EXPECT_EQ(nullptr, s.Get(0, 1));
    EXPECT_EQ(nullptr, s.Get(99, 1));
}

TEST(EventSlots, VorDemFlipIstDieAktiveSeiteLeer) {
    int a{};
    EventSlots<int*> s;
    s.Broadcast(0, 1, &a);
    EXPECT_EQ(nullptr, s.Get(0, 1));
    s.Flip();
    EXPECT_EQ(&a, s.Get(0, 1));
}

TEST(EventSlots, ResetActiveLaesstDieInaktiveSeiteStehen) {
    int a{};
    EventSlots<int*> s;
    s.Broadcast(0, 1, &a);
    s.ResetActive();
    s.Flip();
    EXPECT_EQ(&a, s.Get(0, 1));
}

TEST(EventSlots, CancelForObjLeertBeideSeiten) {
    int a{}, b{};
    EventSlots<int*> s;
    s.Broadcast(0, 1, &a);
    s.Flip();
    s.Broadcast(1, 2, &a);
    s.Broadcast(0, 3, &b);
    s.CancelForObj(&a);
    EXPECT_EQ(nullptr, s.Get(0, 1));
    s.Flip();
    EXPECT_EQ(nullptr, s.Get(1, 2));
    EXPECT_EQ(&b, s.Get(0, 3));
}

TEST(CellLeash, KamerafolgerDarfDieZelleVerlassen) {
    EXPECT_FALSE(IsCellExitBlocked(200, -1, true));
    EXPECT_FALSE(IsCellExitBlocked(700, +1, true));
}

TEST(CellLeash, NichtfolgerWirdAnDerLinkenGrenzeGehalten) {
    EXPECT_TRUE(IsCellExitBlocked(200, -1, false));
}

TEST(CellLeash, NichtfolgerWirdAnDerRechtenGrenzeGehalten) {
    EXPECT_TRUE(IsCellExitBlocked(700, +1, false));
}

TEST(CellLeash, NichtfolgerDarfSichInDerZelleFreiBewegen) {
    EXPECT_FALSE(IsCellExitBlocked(400, +1, false));
    EXPECT_FALSE(IsCellExitBlocked(400, -1, false));
}

TEST(CellLeash, NichtfolgerDarfVonDerGrenzeWiederWegLaufen) {
    EXPECT_FALSE(IsCellExitBlocked(200, +1, false));
    EXPECT_FALSE(IsCellExitBlocked(700, -1, false));
}

TEST(CellLeash, StillstandBlockiertNie) {
    EXPECT_FALSE(IsCellExitBlocked(200, 0, false));
    EXPECT_FALSE(IsCellExitBlocked(700, 0, false));
}

TEST(CellLeash, PfadwechselErstWennAlleBereitSind) {
    EXPECT_FALSE(IsPathChangeAllowed(0b01, 0b11));
    EXPECT_FALSE(IsPathChangeAllowed(0b10, 0b11));
    EXPECT_TRUE(IsPathChangeAllowed(0b11, 0b11));
}

TEST(CellLeash, EinzelnerSpielerWechseltAllein) {
    EXPECT_TRUE(IsPathChangeAllowed(0b01, 0b01));
}

TEST(CellLeash, OhneAktiveSpielerKeinPfadwechsel) {
    EXPECT_FALSE(IsPathChangeAllowed(0b00, 0b00));
}

TEST(HeroSnapshot, FrischAngelegtIstUngueltig) {
    HeroSnapshot s{};
    EXPECT_FALSE(s.mValid);
}

TEST(HeroSnapshot, RundreiseErhaeltAlleFelder) {
    HeroSnapshot a{};
    a.mValid = true;
    a.mXPos = 1234; a.mYPos = -567; a.mVelX = 8; a.mVelY = -9;
    a.mHealth = 65536; a.mCurrentMotion = 61; a.mNextMotion = 0;
    a.mPreviousMotion = 7; a.mThrowableCount = 3;
    a.mSavedCamera = 5; a.mSavedPath = 16; a.mSavedLevel = 1;
    const HeroSnapshot b = a;
    EXPECT_EQ(0, std::memcmp(&a, &b, sizeof(HeroSnapshot)));
}

TEST(HeroSnapshot, IstTrivialKopierbarUndOhneLuecken) {
    EXPECT_TRUE(std::is_trivially_copyable<HeroSnapshot>::value);
    EXPECT_TRUE(std::is_standard_layout<HeroSnapshot>::value);
}

TEST(ExclusiveLock, FrischIstFrei) {
    ExclusiveLock l;
    EXPECT_EQ(-1, l.Holder());
}

TEST(ExclusiveLock, ErsterNehmerBekommtSie) {
    ExclusiveLock l;
    EXPECT_TRUE(l.TryAcquire(0));
    EXPECT_EQ(0, l.Holder());
    EXPECT_TRUE(l.IsHeldBy(0));
}

TEST(ExclusiveLock, ZweiterNehmerWirdAbgewiesen) {
    ExclusiveLock l;
    l.TryAcquire(0);
    EXPECT_FALSE(l.TryAcquire(1));
    EXPECT_EQ(0, l.Holder());
}

TEST(ExclusiveLock, HalterDarfErneutNehmen) {
    ExclusiveLock l;
    l.TryAcquire(0);
    EXPECT_TRUE(l.TryAcquire(0));
}

TEST(ExclusiveLock, FreigabeDurchDenHalterGibtSieFrei) {
    ExclusiveLock l;
    l.TryAcquire(0);
    l.Release(0);
    EXPECT_EQ(-1, l.Holder());
    EXPECT_TRUE(l.TryAcquire(1));
}

TEST(ExclusiveLock, FreigabeDurchEinenFremdenAendertNichts) {
    ExclusiveLock l;
    l.TryAcquire(0);
    l.Release(1);
    EXPECT_EQ(0, l.Holder());
}

TEST(ExclusiveLock, ForceReleaseGibtSieUnabhaengigVomHalterFrei) {
    ExclusiveLock l;
    l.TryAcquire(0);
    l.ForceRelease();
    EXPECT_EQ(-1, l.Holder());
    EXPECT_TRUE(l.TryAcquire(1));
}

TEST(NearestHero, OhneHeldenMinusEins) {
    EXPECT_EQ(-1, SelectNearestHero(nullptr, 0, 0, 0));
}

TEST(NearestHero, AlleTotMinusEins) {
    const HeroPos h[2] = {{0, 0, false}, {10, 0, false}};
    EXPECT_EQ(-1, SelectNearestHero(h, 2, 5, 0));
}

TEST(NearestHero, EinzigerLebenderWirdGewaehltAuchWennWeiterWeg) {
    const HeroPos h[2] = {{0, 0, false}, {1000, 0, true}};
    EXPECT_EQ(1, SelectNearestHero(h, 2, 1, 0));
}

TEST(NearestHero, WaehltDenNaeheren) {
    const HeroPos h[2] = {{0, 0, true}, {100, 0, true}};
    EXPECT_EQ(0, SelectNearestHero(h, 2, 10, 0));
    EXPECT_EQ(1, SelectNearestHero(h, 2, 90, 0));
}

TEST(NearestHero, BeiGleicherDistanzGewinntDerKleinereIndex) {
    const HeroPos h[2] = {{-50, 0, true}, {50, 0, true}};
    EXPECT_EQ(0, SelectNearestHero(h, 2, 0, 0));
}

TEST(NearestHero, TiebreakerIstUnabhaengigVonDerPruefreihenfolge) {
    const HeroPos vorwaerts[2] = {{-50, 0, true}, {50, 0, true}};
    const HeroPos rueckwaerts[2] = {{50, 0, true}, {-50, 0, true}};
    EXPECT_EQ(0, SelectNearestHero(vorwaerts, 2, 0, 0));
    EXPECT_EQ(0, SelectNearestHero(rueckwaerts, 2, 0, 0));
}

TEST(NearestHero, BeruecksichtigtBeideAchsen) {
    const HeroPos h[2] = {{0, 100, true}, {30, 0, true}};
    EXPECT_EQ(1, SelectNearestHero(h, 2, 0, 0));
}

TEST(CameraOwner, BeideLebenSlotNullZiehtDieKamera) {
    EXPECT_EQ(0u, SelectCameraOwnerSlot(0b11u));
}

TEST(CameraOwner, SlotNullTotDerLebendeSlotEinsZieht) {
    EXPECT_EQ(1u, SelectCameraOwnerSlot(0b10u));
}

TEST(CameraOwner, NiemandLebtLiefertSlotNull) {
    EXPECT_EQ(0u, SelectCameraOwnerSlot(0u));
}

TEST(ScreenChangeFollow, WerSichSelbstSteuertZiehtMit) {
    int abe2{}, elum{};
    EXPECT_TRUE(CoopFollowsScreenChange(&abe2, &abe2, &elum));
}

TEST(ScreenChangeFollow, WerAufElumReitetZiehtMit) {
    int abe2{}, elum{};
    EXPECT_TRUE(CoopFollowsScreenChange(&elum, &abe2, &elum));
}

TEST(ScreenChangeFollow, WerEinenGegnerBesitztBleibtStehen) {
    int abe2{}, elum{}, slig{};
    EXPECT_FALSE(CoopFollowsScreenChange(&slig, &abe2, &elum));
}

TEST(ScreenChangeFollow, DerGesteuerteCharakterEinesFremdenSlotsZiehtNichtMit) {
    // Genau der Fehler: am ungewaechterten Global steht Abe 1, gefragt ist aber Abe 2.
    int abe1{}, abe2{}, elum{};
    EXPECT_FALSE(CoopFollowsScreenChange(&abe1, &abe2, &elum));
}

TEST(ScreenChangeFollow, OhneGesteuertenCharakterZiehtNiemandMit) {
    int abe2{};
    EXPECT_FALSE(CoopFollowsScreenChange<int>(nullptr, &abe2, nullptr));
}

TEST(ScreenChangeFollow, OhneElumBleibtDieSelbststeuerungMassgeblich) {
    int abe2{};
    EXPECT_TRUE(CoopFollowsScreenChange<int>(&abe2, &abe2, nullptr));
}

TEST(FirstMatchingHero, KeinTrefferMinusEins) {
    EXPECT_EQ(-1, SelectFirstMatchingSlot(0u));
}

TEST(FirstMatchingHero, NurSlotEinsTrifftLiefertEins) {
    // Genau der Tuer-/Schalterfall: Abe 1 steht daneben, Abe 2 geht durch die Tuer.
    EXPECT_EQ(1, SelectFirstMatchingSlot(0b10u));
}

TEST(FirstMatchingHero, BeideTreffenKleinsterSlotGewinnt) {
    EXPECT_EQ(0, SelectFirstMatchingSlot(0b11u));
}

TEST(PullAlong, NiemandInDerKameraKeinAnker) {
    const PullAlongDecision d = DecidePullAlong(0b00u, 0b11u);
    EXPECT_EQ(-1, d.anchorSlot);
    EXPECT_EQ(0u, d.pullMask);
}

TEST(PullAlong, BeideInDerKameraNiemandWirdGezogen) {
    const PullAlongDecision d = DecidePullAlong(0b11u, 0b11u);
    EXPECT_EQ(0, d.anchorSlot);
    EXPECT_EQ(0u, d.pullMask);
}

TEST(PullAlong, NurSlotEinsImBildZiehtSlotNull) {
    // Abe 2 loest den Kamerawechsel aus, Abe 1 steht noch in der alten Zelle.
    const PullAlongDecision d = DecidePullAlong(0b10u, 0b11u);
    EXPECT_EQ(1, d.anchorSlot);
    EXPECT_EQ(0b01u, d.pullMask);
}

TEST(PullAlong, ToterHeldWirdWederAnkerNochGezogen) {
    // Slot 0 ist tot (nicht aktiv): Slot 1 ist allein, es gibt niemanden zu ziehen.
    const PullAlongDecision d = DecidePullAlong(0b10u, 0b10u);
    EXPECT_EQ(1, d.anchorSlot);
    EXPECT_EQ(0u, d.pullMask);
    // Ein toter Held im Bild zaehlt nicht als Anker.
    const PullAlongDecision e = DecidePullAlong(0b01u, 0b10u);
    EXPECT_EQ(-1, e.anchorSlot);
}

TEST(RespawnPlan, OhnePartnerNeustartWieUpstream) {
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(false, false, false, false, false));
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(false, false, false, false, true));
}

TEST(RespawnPlan, LebenderPartnerHeisstNebenIhmWiederKommen) {
    // Genau der Fehler: der Neustart lud die Karte neu und liess den lebenden Abe ausserhalb des Bildes zurueck.
    EXPECT_EQ(RespawnPlan::eJoinPartner, DecideRespawn(true, false, false, true, false));
}

TEST(RespawnPlan, ToterPartnerNeustart) {
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, false, false, false, false));
}

TEST(RespawnPlan, BeideTotErsterLaedtDerZweiteWartetAufIhn) {
    // Partner steht noch im Respawn, hat aber den Neustart noch nicht ausgefuehrt: dieser Held ist der erste.
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, true, false, false, false));
    // Partner hat den Neustart ausgefuehrt und ist mitten im Respawn: nicht ein zweites Mal laden, warten.
    EXPECT_EQ(RespawnPlan::eWait, DecideRespawn(true, true, true, true, false));
}

TEST(RespawnPlan, FreiImAbschnittEigenerSpeicherpunktWennDerPartnerLebt) {
    EXPECT_EQ(RespawnPlan::eOwnCheckpoint, DecideRespawn(true, false, false, true, true));
    EXPECT_EQ(RespawnPlan::eJoinPartner, DecideRespawn(true, false, false, true, false));
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, false, false, false, true));
}

TEST(RespawnPlan, FreiImAbschnittBeideTotBleibtWieHeute) {
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, true, false, false, true));
    EXPECT_EQ(RespawnPlan::eWait, DecideRespawn(true, true, true, true, true));
}

TEST(RespawnPlan, EigenerSpeicherpunktLaesstDieWeltStehen) {
    EXPECT_FALSE(DeathResetsWorld(RespawnPlan::eOwnCheckpoint, false));
    EXPECT_FALSE(DeathResetsWorld(RespawnPlan::eOwnCheckpoint, true));
    // Die Kamera bleibt beim Kameraeigner; die Anzeige des Toten folgt ihm ueber seine eigene Zelle (Task 7).
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eOwnCheckpoint, true));
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eOwnCheckpoint, false));
}

TEST(RespawnPlan, EigenerSpeicherpunktNurMitSchnappschussImAktivenPfad) {
    EXPECT_TRUE(OwnCheckpointReachable(true, true));
    EXPECT_FALSE(OwnCheckpointReachable(false, true)); // noch kein Pruefpunkt: neben den Partner
    EXPECT_FALSE(OwnCheckpointReachable(true, false)); // Pruefpunkt in anderem Pfad: Held waere gestrandet
}

TEST(ArrivalCheckpoint, AnkerIstDerLebendeInDerNeuenKamerazelle) {
    // Bildschirmrand: der vorgemerkte Ausloeser, wenn er lebt und im Bild steht.
    EXPECT_EQ(1, SelectArrivalAnchor(0b11, 1, 0b11));
    // Tuer/Brunnen/Portal (kein Ausloeser vorgemerkt): der erste lebende Slot im neuen Bild, nicht Slot 0.
    EXPECT_EQ(1, SelectArrivalAnchor(0b11, -1, 0b10));
    // Vorgemerkter Slot steht nicht im neuen Bild (veralteter Ausloeser): abgelehnt.
    EXPECT_EQ(0, SelectArrivalAnchor(0b11, 1, 0b01));
    // Ausloeser tot: nicht er, auch wenn seine Zelle passt.
    EXPECT_EQ(0, SelectArrivalAnchor(0b01, 1, 0b11));
    // Niemand Lebendes im neuen Bild: kein Anker, die Ankunft bleibt vorgemerkt.
    EXPECT_EQ(-1, SelectArrivalAnchor(0b11, -1, 0b00));
    EXPECT_EQ(-1, SelectArrivalAnchor(0b00, 0, 0b11));
}

TEST(ArrivalCheckpoint, ErstWennDerAnkommendeSteht) {
    EXPECT_TRUE(ArrivalCheckpointReady(true, true, true, true, true));
    EXPECT_FALSE(ArrivalCheckpointReady(false, true, true, true, true)); // kein Wechsel offen
    EXPECT_FALSE(ArrivalCheckpointReady(true, false, true, true, true)); // Anker tot oder im Respawn
    EXPECT_FALSE(ArrivalCheckpointReady(true, true, false, true, true)); // Anker noch im alten Pfad
    EXPECT_FALSE(ArrivalCheckpointReady(true, true, true, false, true)); // Anker faellt noch / steht auf keiner Linie
    EXPECT_FALSE(ArrivalCheckpointReady(true, true, true, true, false)); // Kamerawechsel laeuft noch
}

TEST(HeroAlive, GesunderHeldIstAktiv) {
    EXPECT_TRUE(IsHeroActive(false, true, false));
}

TEST(HeroAlive, ZerstoertesObjektIstNichtAktiv) {
    EXPECT_FALSE(IsHeroActive(true, true, false));
}

TEST(HeroAlive, SterbenderHeldMitGesundheitNullIstNichtAktiv) {
    // Genau der Fehler: nur das Zerstoert-Bit zaehlte, ein Abe in der Todesanimation blieb "aktiv".
    EXPECT_FALSE(IsHeroActive(false, false, false));
}

TEST(HeroAlive, HeldImRespawnIstNichtAktiv) {
    // Im Respawn hat der Held schon wieder Gesundheit 1, steht aber unsichtbar und ist kein Ziel.
    EXPECT_FALSE(IsHeroActive(false, true, true));
}

TEST(ElumSurvival, TodDesPartnersLaesstDenGerittenenElumStehen) {
    // Absturz 12.12. 01:58: Abe 1 starb, seine Todessequenz loeschte den Elum unter Abe 2.
    EXPECT_TRUE(ElumSurvivesHeroDeath(0b10u, 1));
}

TEST(ElumSurvival, UngerittenerElumBleibtSolangeEinHeldLebt) {
    EXPECT_TRUE(ElumSurvivesHeroDeath(0b01u, -1));
}

TEST(ElumSurvival, StirbtDerReiterGiltUpstream) {
    EXPECT_FALSE(ElumSurvivesHeroDeath(0b01u, 1));
}

TEST(ElumSurvival, LebtNiemandGiltUpstream) {
    EXPECT_FALSE(ElumSurvivesHeroDeath(0u, -1));
    EXPECT_FALSE(ElumSurvivesHeroDeath(0u, 0));
}

TEST(MudokonOwner, WerSprichtDemGehoertEr) {
    EXPECT_EQ(1, MudokonOwnerAfterSpeech(-1, 1, true));
    EXPECT_EQ(0, MudokonOwnerAfterSpeech(1, 0, true));
}

TEST(MudokonOwner, UngehoertesOderKeinNeuesGespraechAendertNichts) {
    EXPECT_EQ(1, MudokonOwnerAfterSpeech(1, 0, false));
    EXPECT_EQ(1, MudokonOwnerAfterSpeech(1, -1, true));
}

TEST(MudokonOwner, BesitzerZaehltSolangeErLebt) {
    EXPECT_EQ(1, MudokonEffectiveSlot(1, 0, 0b11u));
}

TEST(MudokonOwner, OhneLebendenBesitzerZaehltDerNaechste) {
    EXPECT_EQ(0, MudokonEffectiveSlot(-1, 0, 0b11u));
    EXPECT_EQ(0, MudokonEffectiveSlot(1, 0, 0b01u));
}

TEST(MudokonOwner, FolgenderHoertNurAufSeinenAbe) {
    EXPECT_TRUE(MudokonRefusesSpeaker(0, 1, 0b11u, true, false, false));
    EXPECT_TRUE(MudokonRefusesSpeaker(0, 1, 0b11u, true, false, true));
    EXPECT_FALSE(MudokonRefusesSpeaker(0, 0, 0b11u, true, false, false));
}

TEST(MudokonOwner, WartendenUebernimmtDerAndereNurMitHallo) {
    EXPECT_FALSE(MudokonRefusesSpeaker(0, 1, 0b11u, true, true, true));
    EXPECT_TRUE(MudokonRefusesSpeaker(0, 1, 0b11u, true, true, false));
}

TEST(MudokonOwner, FreierOderVerwaisterHoertAufJeden) {
    EXPECT_FALSE(MudokonRefusesSpeaker(0, 1, 0b11u, false, false, true));
    EXPECT_FALSE(MudokonRefusesSpeaker(-1, 1, 0b11u, true, false, false));
    EXPECT_FALSE(MudokonRefusesSpeaker(0, 1, 0b10u, true, false, false));
}

TEST(BothDead, NeustartNachKurzerPauseUndNurEinmal) {
    BothDeadState s;
    EXPECT_FALSE(StepBothDead(s, true, true, true, 100u));
    // Einer steht inzwischen wieder auf: gemerkt bleibt gemerkt.
    EXPECT_FALSE(StepBothDead(s, false, true, true, 159u));
    EXPECT_TRUE(StepBothDead(s, false, true, true, 160u));
    EXPECT_FALSE(StepBothDead(s, false, true, true, 161u));
}

TEST(BothDead, NurEinerTotOderKeinSpeicherpunktNichts) {
    BothDeadState s;
    EXPECT_FALSE(StepBothDead(s, false, true, true, 100u));
    EXPECT_FALSE(StepBothDead(s, false, true, true, 500u));
    EXPECT_FALSE(StepBothDead(s, true, false, true, 600u));
    EXPECT_FALSE(StepBothDead(s, false, false, true, 900u));
}

TEST(BothDead, WartetAufDieRuhendeKarte) {
    BothDeadState s;
    EXPECT_FALSE(StepBothDead(s, true, true, false, 100u));
    EXPECT_FALSE(StepBothDead(s, true, true, false, 300u));
    EXPECT_TRUE(StepBothDead(s, true, true, true, 301u));
}

TEST(OutOfMap, HeldUnterDemKartenbodenStirbt) {
    // Lauf 4 (netbot 7/8): Abe faellt nach dem Teleport aus MapFollowMe unter den Pfad (Boden 1440) und faellt ewig.
    EXPECT_TRUE(HeroFellOutOfMap(1441, 1440, true, true, false, false));
    EXPECT_TRUE(HeroFellOutOfMap(30684, 1440, true, true, false, false));
}

TEST(OutOfMap, InnerhalbDerKarteNichts) {
    EXPECT_FALSE(HeroFellOutOfMap(1440, 1440, true, true, false, false));
    EXPECT_FALSE(HeroFellOutOfMap(924, 1440, true, true, false, false));
    EXPECT_FALSE(HeroFellOutOfMap(-50, 1440, true, true, false, false)); // Sprung ueber den oberen Rand
}

TEST(OutOfMap, NurLebenderFallenderHeldAufDemAktivenPfad) {
    EXPECT_FALSE(HeroFellOutOfMap(2000, 1440, false, true, false, false)); // anderer Pfad: anderer Kartenboden
    EXPECT_FALSE(HeroFellOutOfMap(2000, 1440, true, false, false, false)); // stirbt schon
    EXPECT_FALSE(HeroFellOutOfMap(2000, 1440, true, true, true, false));  // steht auf einer Linie
    // Im Respawn steht der Held mit Gesundheit 1 noch an der alten Stelle, bis Schritt 1 ihn versetzt.
    EXPECT_FALSE(HeroFellOutOfMap(2000, 1440, true, true, false, true));
}

TEST(CameraCell, ZelleEinerWeltposition) {
    // Pfad 15: Raster 1024 x 480. Lauf 2 (netbot 3/4): Kamera 16 = Spalte 1, Zeile 2.
    const CameraCell hero = CameraCellOf(2369, 314, 1024, 480);
    EXPECT_EQ(2, hero.mX);
    EXPECT_EQ(0, hero.mY);
    EXPECT_TRUE(SameCameraCell(CameraCellOf(1024, 960, 1024, 480), CameraCell{1, 2}));
    EXPECT_TRUE(SameCameraCell(CameraCellOf(2047, 1439, 1024, 480), CameraCell{1, 2}));
}

TEST(CameraCell, NegativeKoordinatenRundenAb) {
    // Links vom oder ueber dem Pfad liegt Zelle -1, nicht 0 (Abschneiden wuerde -500 in Zelle 0 legen).
    EXPECT_EQ(-1, CameraCellOf(-500, 0, 1024, 480).mX);
    EXPECT_EQ(-1, CameraCellOf(0, -1, 1024, 480).mY);
    EXPECT_EQ(-1, CameraCellOf(-1024, 0, 1024, 480).mX);
    EXPECT_EQ(-2, CameraCellOf(-1025, 0, 1024, 480).mX);
}

TEST(CameraCell, HochziehenInDenBildschirmDarueber) {
    // Spieltest 2026-12-25: Gast bei x 1564 y 581 (Zelle 1/1), Kamera beim Host auf 1/0 -> Endlosschleife.
    const CameraCell guest = CameraCellOf(1564, 581, 1024, 480);
    EXPECT_FALSE(OffScreenHoistMovesCamera(true, false, guest, CameraCell{1, 0}));
    EXPECT_FALSE(OffScreenHoistMovesCamera(true, false, guest, guest)); // der Gast zieht die Kamera nie
    EXPECT_FALSE(OffScreenHoistMovesCamera(true, true, guest, CameraCell{1, 0})); // Eigner ausserhalb der Kamerazelle
    EXPECT_TRUE(OffScreenHoistMovesCamera(true, true, guest, guest));
    EXPECT_TRUE(OffScreenHoistMovesCamera(false, false, guest, CameraCell{1, 0})); // ohne freien Modus wie Upstream
}

TEST(WorldReset, FragtNachMudTodUndBrauchtBeideJa) {
    WorldResetState s;
    WorldResetIn in;
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in));
    in.mKilled = 1;
    in.mYes[0] = true; // Tasten im Takt der Frage zaehlen nicht
    EXPECT_EQ(WorldResetAction::eAsk, StepWorldReset(s, in));
    EXPECT_FALSE(s.mYes[0]);
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in)); // nur Slot 0 hat Ja
    in.mYes[0] = false;
    in.mYes[1] = true;
    EXPECT_EQ(WorldResetAction::eReset, StepWorldReset(s, in));
    EXPECT_FALSE(s.mOpen);
}

TEST(WorldReset, NeinSchliesstBisZumNaechstenTod) {
    WorldResetState s;
    WorldResetIn in;
    StepWorldReset(s, in);
    in.mKilled = 1;
    StepWorldReset(s, in);
    in.mNo[1] = true;
    EXPECT_EQ(WorldResetAction::eDeclined, StepWorldReset(s, in));
    in.mNo[1] = false;
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in));
    in.mKilled = 2;
    EXPECT_EQ(WorldResetAction::eAsk, StepWorldReset(s, in));
}

TEST(WorldReset, KeineFrageWennDerSpeicherpunktDenTodEnthaelt) {
    WorldResetState s;
    WorldResetIn in;
    StepWorldReset(s, in);
    in.mKilled = 1;
    EXPECT_EQ(WorldResetAction::eAsk, StepWorldReset(s, in));
    in.mCheckpointKilled = 1; // Speicherpunkt nach dem Tod beruehrt
    in.mYes[0] = in.mYes[1] = true;
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in));
    EXPECT_FALSE(s.mOpen);
}

TEST(WorldReset, WartetSolangeBlockiert) {
    WorldResetState s;
    WorldResetIn in;
    StepWorldReset(s, in);
    in.mKilled = 1;
    in.mBlocked = true; // Reiseabfrage offen oder ein Abe gerade tot
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in));
    in.mBlocked = false;
    EXPECT_EQ(WorldResetAction::eAsk, StepWorldReset(s, in));
    in.mBlocked = true;
    in.mYes[0] = in.mYes[1] = true;
    EXPECT_EQ(WorldResetAction::eNone, StepWorldReset(s, in));
}

TEST(CameraCell, SteinNurInDerAktuellenKamerazelle) {
    // Lauf 2: Slot 0 benutzt bei x 2369 y 314 (Zelle 2/0) einen Handstein, die Kamera steht auf Zelle 1/2 -> Absturz.
    EXPECT_FALSE(HeroMayUseStone(true, CameraCellOf(2369, 314, 1024, 480), CameraCell{1, 2}));
    EXPECT_TRUE(HeroMayUseStone(true, CameraCellOf(1300, 1200, 1024, 480), CameraCell{1, 2}));
    EXPECT_FALSE(HeroMayUseStone(false, CameraCellOf(1300, 1200, 1024, 480), CameraCell{1, 2})); // anderer Pfad
}

TEST(CameraCell, KamerawechselNurAusDerKamerazelle) {
    const CameraCell cam{1, 1};
    // Upstream-Faelle: der Ausloeser verlaesst das Bild noch innerhalb der Kamerazelle (Pfad 15: 1024 x 480).
    EXPECT_TRUE(HeroMayStepCamera(true, CameraCellOf(1024 + 440, 480 + 100, 1024, 480), cam));  // "oben": Fuesse < Bild +120
    EXPECT_TRUE(HeroMayStepCamera(true, CameraCellOf(1024 + 440, 480 + 460, 1024, 480), cam));  // "unten": Fuesse knapp vor 960
    EXPECT_TRUE(HeroMayStepCamera(true, CameraCellOf(1024 + 200, 480 + 300, 1024, 480), cam));  // "links"
    EXPECT_TRUE(HeroMayStepCamera(true, CameraCellOf(2047, 480 + 300, 1024, 480), cam));        // Zellgrenze 2047 noch drin
    // Zielzelle (tief darin wuerde VSetYSpawn bis ~300 px versetzen), Gegenrichtung, Diagonale, zwei Zellen weg.
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCell{1, 0}, cam));
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCell{1, 2}, cam));
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCell{0, 1}, cam));
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCellOf(2048, 480 + 300, 1024, 480), cam));      // Zellgrenze 2048 draussen
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCell{2, 2}, cam));
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCell{3, 1}, cam));
    // Horizontaler Wechsel aus der Kamera-Spalte, aber einer anderen Zeile (MapFollowMe prueft nur die Spalte).
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCellOf(1024 + 200, 100, 1024, 480), cam));
    EXPECT_FALSE(HeroMayStepCamera(false, cam, cam)); // anderer Pfad
}

TEST(CameraCell, KamerapendelAusDenBotLaeufen) {
    // Lauf 4 (netbot 7/8): Slot 1 in Zeile 0 springt, Kamera 16 steht auf Zelle 1/2 -> "oben", Slot 1 glitt nach y 884.
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCellOf(1330, 304, 1024, 480), CameraCell{1, 2}));
    // Lauf 2 (netbot 3/4): Slot 0 faellt in Spalte 0 (x 531), Kamera 1 steht auf Zelle 1/0 -> "unten".
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCellOf(531, 423, 1024, 480), CameraCell{1, 0}));
    // Unter dem Pfad (y 30684).
    EXPECT_FALSE(HeroMayStepCamera(true, CameraCellOf(-3130, 30684, 1024, 480), CameraCell{1, 1}));
}

namespace {
CameraFallbackResult RunCameraFallback(const CameraFallbackSlot (&slots)[2], CameraCell cam, bool blocked, s32 frames)
{
    CameraFallbackResult r;
    for (s32 i = 0; i < frames; i++)
    {
        r = StepCameraFallback(slots, 2, cam, blocked, r.mCounter);
        if (r.mTargetSlot >= 0)
        {
            return r;
        }
    }
    return r;
}
} // namespace

TEST(CameraFallback, BeideAusserhalbDerKameraZiehtKameraZumEigner) {
    // Kamera 16 (Zelle 1/2), beide Helden in Zeile 0: keiner darf ausloesen, PullAlong hat keinen Anker.
    const CameraFallbackSlot slots[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{2, 0}, true}};
    const CameraFallbackResult before = RunCameraFallback(slots, CameraCell{1, 2}, false, kCameraFallbackFrames - 1);
    EXPECT_EQ(-1, before.mTargetSlot);
    EXPECT_EQ(kCameraFallbackFrames - 1, before.mCounter);
    const CameraFallbackResult r = StepCameraFallback(slots, 2, CameraCell{1, 2}, false, before.mCounter);
    EXPECT_EQ(0, r.mTargetSlot); // Slot 0 = Kameraeigner
    EXPECT_EQ(0, r.mCounter);
}

TEST(CameraFallback, EignerOhneKameraOderTotDannDerNaechsteSlot) {
    const CameraFallbackSlot ohneKamera[2] = {{true, CameraCell{0, 5}, false}, {true, CameraCell{2, 0}, true}};
    EXPECT_EQ(1, RunCameraFallback(ohneKamera, CameraCell{1, 2}, false, kCameraFallbackFrames).mTargetSlot);
    const CameraFallbackSlot eignerTot[2] = {{false, CameraCell{}, false}, {true, CameraCell{2, 0}, true}};
    EXPECT_EQ(1, RunCameraFallback(eignerTot, CameraCell{1, 2}, false, kCameraFallbackFrames).mTargetSlot);
}

TEST(CameraFallback, EinHeldInDerKameraOderBlockiertNichts) {
    const CameraFallbackSlot einerDrin[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{1, 2}, true}};
    const CameraFallbackResult r = RunCameraFallback(einerDrin, CameraCell{1, 2}, false, 10 * kCameraFallbackFrames);
    EXPECT_EQ(-1, r.mTargetSlot);
    EXPECT_EQ(0, r.mCounter);
    const CameraFallbackSlot beideDraussen[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{2, 0}, true}};
    EXPECT_EQ(-1, RunCameraFallback(beideDraussen, CameraCell{1, 2}, true, 10 * kCameraFallbackFrames).mTargetSlot);
    const CameraFallbackSlot niemand[2] = {{false, CameraCell{}, false}, {false, CameraCell{}, false}};
    EXPECT_EQ(-1, RunCameraFallback(niemand, CameraCell{1, 2}, false, 10 * kCameraFallbackFrames).mTargetSlot);
}

TEST(CameraFallback, ZaehlerBeginntNeuWennEinHeldZurueckkommt) {
    const CameraFallbackSlot draussen[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{2, 0}, true}};
    const CameraFallbackSlot drin[2] = {{true, CameraCell{1, 2}, true}, {true, CameraCell{2, 0}, true}};
    CameraFallbackResult r = RunCameraFallback(draussen, CameraCell{1, 2}, false, kCameraFallbackFrames - 1);
    r = StepCameraFallback(drin, 2, CameraCell{1, 2}, false, r.mCounter);
    EXPECT_EQ(0, r.mCounter);
    r = StepCameraFallback(draussen, 2, CameraCell{1, 2}, false, r.mCounter);
    EXPECT_EQ(-1, r.mTargetSlot);
    EXPECT_EQ(1, r.mCounter);
}

TEST(DeathResetsWorld, NurVorEinemEchtenNeustart) {
    EXPECT_TRUE(DeathResetsWorld(RespawnPlan::eReload, false));
    EXPECT_FALSE(DeathResetsWorld(RespawnPlan::eReload, true));
}

TEST(DeathResetsWorld, NieWennDerPartnerWeiterspielt) {
    EXPECT_FALSE(DeathResetsWorld(RespawnPlan::eJoinPartner, false));
    EXPECT_FALSE(DeathResetsWorld(RespawnPlan::eWait, false));
}

TEST(ScreenChangeFollow, FremderPfadwechselImLevelZiehtKeinenHeldenMit) {
    EXPECT_TRUE(CoopStrangerChangesPath(true, false, true, true));
}

TEST(ScreenChangeFollow, HeldLevelwechselKameraschrittUndSofortwechselZiehenWieBisher) {
    EXPECT_FALSE(CoopStrangerChangesPath(true, false, true, false));
    EXPECT_FALSE(CoopStrangerChangesPath(true, true, true, true));
    EXPECT_FALSE(CoopStrangerChangesPath(true, false, false, true));
    EXPECT_FALSE(CoopStrangerChangesPath(false, false, true, true));
}

TEST(ScreenChangeFollow, NurDerUnbeteiligteAufFremdemPfadStehtStill) {
    EXPECT_TRUE(CoopHeroIsStranded(false, false, true));
    EXPECT_FALSE(CoopHeroIsStranded(true, false, true));
    EXPECT_FALSE(CoopHeroIsStranded(false, true, false));
    EXPECT_FALSE(CoopHeroIsStranded(false, false, false));
}

TEST(ScreenChangeFollow, ShrykullBildwechselVerwandeltNurEinenNochVerwandeltenAbeZurueck) {
    EXPECT_TRUE(CoopShrykullMustRevert(true, true, false));
    EXPECT_FALSE(CoopShrykullMustRevert(false, false, false));
    EXPECT_FALSE(CoopShrykullMustRevert(true, false, false));
    EXPECT_FALSE(CoopShrykullMustRevert(true, true, true));
}

TEST(Protocol, HelloRundreise) {
    Netplay::Hello h{Netplay::kMagic, Netplay::kProtocolVersion, 0x1122334455667788ull, 0xA1B2C3D4E5F60718ull};
    auto bytes = Netplay::Encode(h);
    EXPECT_EQ(1u + 4u + 2u + 8u + 8u, bytes.size());
    EXPECT_EQ(0x41, bytes[1]); // Little-Endian
    Netplay::Message m;
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(0x1122334455667788ull, std::get<Netplay::Hello>(m).buildId);
    EXPECT_EQ(Netplay::kMagic, std::get<Netplay::Hello>(m).magic);
    EXPECT_EQ(Netplay::kProtocolVersion, std::get<Netplay::Hello>(m).protocolVersion);
    EXPECT_EQ(0xA1B2C3D4E5F60718ull, std::get<Netplay::Hello>(m).dataHash);
}

static Netplay::StartSession BeispielStartSession()
{
    return {3, 30, 0x01020304u, {1, 37, 8, 0, 4}, 1, 0x0102, 2, 3, -5, -32768, 1, 1};
}

TEST(Protocol, StartSessionRundreiseMitNegativenKoordinaten) {
    const Netplay::StartSession a = BeispielStartSession();
    const auto bytes = Netplay::Encode(a);
    EXPECT_EQ(1u + 1u + 2u + 4u + 5u + 1u + 3u * 2u + 2u * 2u + 1u + 1u, bytes.size());
    Netplay::Message m;
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    const auto& b = std::get<Netplay::StartSession>(m);
    EXPECT_EQ(a.inputDelay, b.inputDelay);
    EXPECT_EQ(a.checksumInterval, b.checksumInterval);
    EXPECT_EQ(a.frameCount, b.frameCount);
    EXPECT_EQ(0, std::memcmp(a.rng, b.rng, sizeof(a.rng)));
    EXPECT_EQ(a.startInMap, b.startInMap);
    EXPECT_EQ(a.level, b.level);
    EXPECT_EQ(a.path, b.path);
    EXPECT_EQ(a.camera, b.camera);
    EXPECT_EQ(-5, b.xpos);
    EXPECT_EQ(-32768, b.ypos);
    EXPECT_EQ(1, b.freeRoam); // -coop_free des Hosts gilt fuer beide
    EXPECT_EQ(1, b.loadSave);
}

TEST(Protocol, InputRundreiseVolleBreite) {
    const auto bytes = Netplay::Encode(Netplay::InputMsg{0xFFFFFFFEu, 0x80000001u, 0xA5});
    EXPECT_EQ(1u + 4u + 4u + 1u, bytes.size());
    Netplay::Message m;
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(0xFFFFFFFEu, std::get<Netplay::InputMsg>(m).frame);
    EXPECT_EQ(0x80000001u, std::get<Netplay::InputMsg>(m).pad);
    EXPECT_EQ(0xA5, std::get<Netplay::InputMsg>(m).session);
}

TEST(Protocol, UebrigeNachrichtenRundreise) {
    Netplay::Message m;
    auto bytes = Netplay::Encode(Netplay::Welcome{1});
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(1, std::get<Netplay::Welcome>(m).guestSlot);

    bytes = Netplay::Encode(Netplay::Reject{Netplay::RejectReason::Busy});
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(Netplay::RejectReason::Busy, std::get<Netplay::Reject>(m).reason);

    bytes = Netplay::Encode(Netplay::ChecksumMsg{90, 0x8877665544332211ull, 0xC3});
    EXPECT_EQ(1u + 4u + 8u + 1u, bytes.size());
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(90u, std::get<Netplay::ChecksumMsg>(m).simFrame);
    EXPECT_EQ(0x8877665544332211ull, std::get<Netplay::ChecksumMsg>(m).hash);
    EXPECT_EQ(0xC3, std::get<Netplay::ChecksumMsg>(m).session);

    bytes = Netplay::Encode(Netplay::DesyncMsg{120, 0x3C});
    EXPECT_EQ(1u + 4u + 1u, bytes.size());
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(120u, std::get<Netplay::DesyncMsg>(m).simFrame);
    EXPECT_EQ(0x3C, std::get<Netplay::DesyncMsg>(m).session);

    bytes = Netplay::Encode(Netplay::Bye{2});
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(2, std::get<Netplay::Bye>(m).reason);
}

TEST(Protocol, ProtokollVersionFuenfMitSpielstand) {
    EXPECT_EQ(5, Netplay::kProtocolVersion);
}

TEST(Protocol, ChallengeUndAuthRundreise) {
    Netplay::Challenge c{};
    Netplay::AuthMsg a{};
    for (size_t i = 0; i < c.nonce.size(); ++i) {
        c.nonce[i] = static_cast<u8>(i * 7 + 1);
        a.mac[i] = static_cast<u8>(255 - i);
    }
    Netplay::Message m;
    auto bytes = Netplay::Encode(c);
    EXPECT_EQ(1u + 32u, bytes.size());
    EXPECT_EQ(9, bytes[0]);
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(c.nonce, std::get<Netplay::Challenge>(m).nonce);

    bytes = Netplay::Encode(a);
    EXPECT_EQ(1u + 32u, bytes.size());
    EXPECT_EQ(10, bytes[0]);
    ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
    EXPECT_EQ(a.mac, std::get<Netplay::AuthMsg>(m).mac);
}

static std::vector<Netplay::Message> EineNachrichtJeTyp()
{
    return {Netplay::Hello{Netplay::kMagic, Netplay::kProtocolVersion, 1, 2},
            Netplay::Welcome{1},
            Netplay::Reject{Netplay::RejectReason::Data},
            BeispielStartSession(),
            Netplay::InputMsg{1, 2, 3},
            Netplay::ChecksumMsg{30, 3, 4},
            Netplay::DesyncMsg{30, 5},
            Netplay::Bye{0},
            Netplay::Challenge{},
            Netplay::AuthMsg{},
            Netplay::SaveChunk{}};
}

TEST(Protocol, ErstesByteIstDerNachrichtentyp) {
    u8 typ = 1;
    for (const auto& msg : EineNachrichtJeTyp()) {
        EXPECT_EQ(typ++, Netplay::Encode(msg)[0]);
    }
}

TEST(Protocol, AbgeschnittenerPufferWirdAbgelehnt) {
    for (const auto& msg : EineNachrichtJeTyp()) {
        const auto bytes = Netplay::Encode(msg);
        for (size_t len = 0; len < bytes.size(); ++len) {
            Netplay::Message m = Netplay::Bye{42};
            EXPECT_FALSE(Netplay::Decode(bytes.data(), len, m)) << int(bytes[0]) << " " << len;
            EXPECT_EQ(42, std::get<Netplay::Bye>(m).reason); // Ausgabe bleibt unberuehrt
        }
    }
}

TEST(Protocol, UnbekannterTypWirdAbgelehnt) {
    Netplay::Message m;
    for (const u8 typ : {u8{0}, u8{12}, u8{255}}) {
        const u8 bytes[2] = {typ, 0};
        EXPECT_FALSE(Netplay::Decode(bytes, 1, m));
        EXPECT_FALSE(Netplay::Decode(bytes, 2, m));
    }
}

TEST(Protocol, UeberlangerPufferWirdAbgelehnt) {
    for (const auto& msg : EineNachrichtJeTyp()) {
        auto bytes = Netplay::Encode(msg);
        bytes.push_back(0);
        Netplay::Message m;
        EXPECT_FALSE(Netplay::Decode(bytes.data(), bytes.size(), m)) << int(bytes[0]);
    }
}

namespace {

Netplay::Hello BeispielHello()
{
    return Netplay::Hello{Netplay::kMagic, Netplay::kProtocolVersion, 0x1122334455667788ull, 0x99aabbccddeeff00ull};
}

// Frisches Verzeichnis unter %TEMP%, wird am Ende wieder entfernt.
class TempDir final
{
public:
    TempDir()
    {
        static int sNr = 0;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        mPath = std::filesystem::temp_directory_path() / ("netplay_test_" + std::to_string(stamp) + "_" + std::to_string(sNr++));
        std::filesystem::create_directories(mPath);
    }

    ~TempDir()
    {
        std::error_code ec;
        std::filesystem::remove_all(mPath, ec);
    }

    void Write(const std::string& name, const std::string& content) const
    {
        std::ofstream f(mPath / name, std::ios::binary);
        f.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    std::filesystem::path mPath;
};

} // namespace

TEST(Handshake, GleicheHellosPassen) {
    const auto h = BeispielHello();
    EXPECT_FALSE(Netplay::CheckHello(h, h).has_value());
}

TEST(Handshake, AndereExeWirdAbgelehnt) {
    const auto h = BeispielHello();
    auto r = h;
    r.buildId ^= 1;
    EXPECT_EQ(Netplay::RejectReason::Build, Netplay::CheckHello(r, h));
}

TEST(Handshake, AndereDatenWerdenAbgelehnt) {
    const auto h = BeispielHello();
    auto r = h;
    r.dataHash ^= 1;
    EXPECT_EQ(Netplay::RejectReason::Data, Netplay::CheckHello(r, h));
}

TEST(Handshake, BuildVorDaten) {
    const auto h = BeispielHello();
    auto r = h;
    r.buildId ^= 1;
    r.dataHash ^= 1;
    EXPECT_EQ(Netplay::RejectReason::Build, Netplay::CheckHello(r, h));
}

TEST(Handshake, ProtokollVorBuild) {
    const auto h = BeispielHello();
    auto r = h;
    r.protocolVersion = Netplay::kProtocolVersion + 1;
    r.buildId ^= 1;
    EXPECT_EQ(Netplay::RejectReason::Protocol, Netplay::CheckHello(r, h));
}

TEST(Handshake, FalschesMagicZuerst) {
    const auto h = BeispielHello();
    auto r = h;
    r.magic ^= 1;
    r.protocolVersion = Netplay::kProtocolVersion + 1;
    r.buildId ^= 1;
    r.dataHash ^= 1;
    EXPECT_EQ(Netplay::RejectReason::BadMagic, Netplay::CheckHello(r, h));
}

// Ein Hash von 0 heisst "nicht lesbar" und darf auch dann nicht passen, wenn beide Seiten 0 melden.
TEST(Handshake, NullPruefsummePasstNie) {
    auto h = BeispielHello();
    h.buildId = 0;
    EXPECT_EQ(Netplay::RejectReason::Build, Netplay::CheckHello(h, h));
    h = BeispielHello();
    h.dataHash = 0;
    EXPECT_EQ(Netplay::RejectReason::Data, Netplay::CheckHello(h, h));
}

TEST(Handshake, AblehnungsTexte) {
    using R = Netplay::RejectReason;
    EXPECT_STREQ("Gegenstelle ist kein Abe-Coop.", Netplay::RejectText(R::BadMagic));
    EXPECT_STREQ("Unterschiedliche Protokollversion.", Netplay::RejectText(R::Protocol));
    EXPECT_STREQ("Unterschiedliche relive.exe \xe2\x80\x93 beide brauchen dieselbe Datei.", Netplay::RejectText(R::Build));
    EXPECT_STREQ("Unterschiedliche Spieldaten (.lvl) \xe2\x80\x93 beide brauchen dieselbe Fassung.", Netplay::RejectText(R::Data));
    EXPECT_STREQ("Der Host hat schon einen Mitspieler.", Netplay::RejectText(R::Busy));
    EXPECT_STREQ("Falscher Sitzungscode.", Netplay::RejectText(R::Code));
    EXPECT_STREQ("Zu viele falsche Sitzungscodes \xe2\x80\x93 der Host nimmt keine Mitspieler mehr an.", Netplay::RejectText(R::Locked));
}

TEST(Handshake, UnbekannterAblehnungsgrundHatText) {
    for (const u8 wert : {u8{0}, u8{8}, u8{255}}) {
        EXPECT_STREQ("Verbindung abgelehnt.", Netplay::RejectText(static_cast<Netplay::RejectReason>(wert)));
    }
}

TEST(DataHash, Fnv1a64Referenzwert) {
    EXPECT_EQ(0xaf63dc4c8601ec8cull, Netplay::Fnv1a64(reinterpret_cast<const u8*>("a"), 1));
}

TEST(DataHash, DateiHashEntsprichtInhaltAuchUeberBlockgrenzen) {
    TempDir d;
    std::string inhalt(3 * 64 * 1024 + 5, '\0');
    for (size_t i = 0; i < inhalt.size(); ++i) {
        inhalt[i] = static_cast<char>(i % 251);
    }
    d.Write("x.bin", inhalt);
    EXPECT_EQ(Netplay::Fnv1a64(reinterpret_cast<const u8*>(inhalt.data()), inhalt.size()),
              Netplay::HashFile(d.mPath / "x.bin"));
}

TEST(DataHash, LesefehlerLiefertNull) {
    TempDir d;
    EXPECT_EQ(0u, Netplay::HashFile(d.mPath / "fehlt.lvl"));
    EXPECT_EQ(0u, Netplay::HashFile(d.mPath));
    EXPECT_EQ(0u, Netplay::HashGameData(d.mPath / "fehlt"));
    EXPECT_EQ(0u, Netplay::HashGameData(d.mPath)); // keine einzige .lvl
}

TEST(DataHash, ReihenfolgeUndGrossschreibungEgal) {
    TempDir d1, d2;
    d1.Write("R1.LVL", "abc");
    d1.Write("c1.lvl", "de");
    d2.Write("C1.Lvl", "de");
    d2.Write("r1.lvl", "abc");
    EXPECT_NE(0u, Netplay::HashGameData(d1.mPath));
    EXPECT_EQ(Netplay::HashGameData(d1.mPath), Netplay::HashGameData(d2.mPath));
}

TEST(DataHash, EinGeaendertesByteAendertDenHash) {
    TempDir d;
    d.Write("r1.lvl", "abc");
    const u64 vorher = Netplay::HashGameData(d.mPath);
    d.Write("r1.lvl", "abd");
    EXPECT_NE(vorher, Netplay::HashGameData(d.mPath));
}

TEST(DataHash, NameUndGroessenGrenzeGehenEin) {
    TempDir d1, d2, d3;
    d1.Write("a.lvl", "xy");
    d1.Write("b.lvl", "z");
    d2.Write("a.lvl", "x");
    d2.Write("b.lvl", "yz");
    d3.Write("a.lvl", "xy");
    d3.Write("c.lvl", "z");
    EXPECT_NE(Netplay::HashGameData(d1.mPath), Netplay::HashGameData(d2.mPath));
    EXPECT_NE(Netplay::HashGameData(d1.mPath), Netplay::HashGameData(d3.mPath));
}

TEST(DataHash, DdvUndUnterordnerZaehlenNicht) {
    TempDir d;
    d.Write("r1.lvl", "abc");
    const u64 vorher = Netplay::HashGameData(d.mPath);
    d.Write("x.ddv", "film");
    std::filesystem::create_directories(d.mPath / "sub");
    d.Write("sub/r1.lvl", "anders");
    std::filesystem::create_directories(d.mPath / "ordner.lvl");
    EXPECT_EQ(vorher, Netplay::HashGameData(d.mPath));
}

// Messung, nur per --gtest_also_run_disabled_tests --gtest_filter=*Laufzeit*. Liest ..\gamedata neben dem Repo.
TEST(DataHash, DISABLED_DataHash_Laufzeit) {
    auto repo = std::filesystem::path(__FILE__);
    for (int i = 0; i < 4; ++i) {
        repo = repo.parent_path();
    }
    const auto dir = repo.parent_path() / "gamedata";

    const auto start = std::chrono::steady_clock::now();
    const u64 hash = Netplay::HashGameData(dir);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

    ASSERT_NE(0u, hash);
    std::cout << "HashGameData: " << ms << " ms, Hash " << std::hex << hash << std::dec << std::endl;
}

TEST(Lockstep, ErsteDelayFramesSindSofortBereitUndLeer) {
    Netplay::Lockstep l(0, 3);
    for (u32 f = 0; f < 3; ++f) {
        l.ScheduleLocal(0xF);
        ASSERT_TRUE(l.Ready());
        const auto p = l.Consume();
        EXPECT_EQ(0u, p.pad[0]);
        EXPECT_EQ(0u, p.pad[1]);
    }
    l.ScheduleLocal(0);
    EXPECT_FALSE(l.Ready()); // Frame 3 braucht das Remote-Pad
}

TEST(Lockstep, LokalesPadErscheintDelayFramesSpaeterImEigenenSlot) {
    Netplay::Lockstep l(1, 2); // Gast
    EXPECT_EQ(2u, l.ScheduleLocal(0x10));
    l.Consume();
    l.ScheduleLocal(0);
    l.Consume();
    ASSERT_TRUE(l.OnRemote(2, 0x20));
    l.ScheduleLocal(0);
    const auto p = l.Consume();
    EXPECT_EQ(0x20u, p.pad[0]);
    EXPECT_EQ(0x10u, p.pad[1]);
}

TEST(Lockstep, VorbelegteFramesNehmenKeinRemoteAn) {
    Netplay::Lockstep l(0, 3);
    EXPECT_FALSE(l.OnRemote(0, 0x1));
    EXPECT_FALSE(l.OnRemote(2, 0x1));
    EXPECT_EQ(0u, l.Consume().pad[1]);
}

TEST(Lockstep, RemoteAusserReihenfolgeWirdGepuffert) {
    Netplay::Lockstep l(0, 3);
    EXPECT_TRUE(l.OnRemote(4, 0x44));
    EXPECT_TRUE(l.OnRemote(3, 0x33));
    for (u32 f = 0; f < 3; ++f) {
        l.ScheduleLocal(0x100 + f);
        l.Consume();
    }
    l.ScheduleLocal(0);
    auto p = l.Consume();
    EXPECT_EQ(0x100u, p.pad[0]);
    EXPECT_EQ(0x33u, p.pad[1]);
    l.ScheduleLocal(0);
    p = l.Consume();
    EXPECT_EQ(0x101u, p.pad[0]);
    EXPECT_EQ(0x44u, p.pad[1]);
}

TEST(Lockstep, DoppeltesRemoteWirdAbgelehnt) {
    Netplay::Lockstep l(0, 1);
    l.ScheduleLocal(0x5); // Frame 1
    EXPECT_TRUE(l.OnRemote(1, 0x1));
    EXPECT_FALSE(l.OnRemote(1, 0x2));
    l.Consume();
    ASSERT_TRUE(l.Ready());
    EXPECT_EQ(0x1u, l.Consume().pad[1]);
}

TEST(Lockstep, RemoteAusserhalbDesFenstersWirdAbgelehnt) {
    Netplay::Lockstep l(0, 3);
    l.Consume();
    l.Consume();
    ASSERT_EQ(2u, l.Current());
    const u32 letzter = 2 + 3 + Netplay::Lockstep::kWindow;
    EXPECT_FALSE(l.OnRemote(1, 0x1));
    EXPECT_FALSE(l.OnRemote(letzter + 1, 0x1));
    EXPECT_FALSE(l.OnRemote(0xFFFFFFFFu, 0x1));
    EXPECT_TRUE(l.OnRemote(letzter, 0x1));
}

// Der Ring traegt das volle Fenster: kein Frame ueberschreibt einen anderen, auch nach einem Umlauf.
TEST(Lockstep, VollesFensterUeberlebtDenRingumlauf) {
    Netplay::Lockstep l(0, 3);
    for (u32 runde = 0; runde < 3; ++runde) {
        const u32 ende = l.Current() + 3 + Netplay::Lockstep::kWindow;
        for (u32 f = l.Current(); f <= ende; ++f) {
            l.OnRemote(f, f + 1000); // schon belegte Frames werden abgelehnt
        }
        for (u32 i = 0; i < 50; ++i) {
            const u32 f = l.Current();
            l.ScheduleLocal(0);
            ASSERT_TRUE(l.Ready());
            ASSERT_EQ(f < 3 ? 0u : f + 1000, l.Consume().pad[1]);
        }
    }
}

TEST(Lockstep, ConsumeOhneReadyRuecktNichtVor) {
    Netplay::Lockstep l(0, 1);
    l.Consume();
    ASSERT_FALSE(l.Ready());
    const auto p = l.Consume();
    EXPECT_EQ(0u, p.pad[0]);
    EXPECT_EQ(0u, p.pad[1]);
    EXPECT_EQ(1u, l.Current());
}

// Slot und Verzoegerung stammen spaeter aus Kommandozeile und Netz.
TEST(Lockstep, UnerlaubteKonstruktorwerteWerdenBegrenzt) {
    Netplay::Lockstep null(0, 0);
    EXPECT_EQ(1u, null.ScheduleLocal(0));
    Netplay::Lockstep gross(0, 255);
    EXPECT_EQ(10u, gross.ScheduleLocal(0));
    Netplay::Lockstep slot(7, 1);
    slot.ScheduleLocal(0x9);
    slot.OnRemote(1, 0x8);
    slot.Consume();
    const auto p = slot.Consume();
    EXPECT_EQ(0x8u, p.pad[0]);
    EXPECT_EQ(0x9u, p.pad[1]);
}

TEST(Lockstep, ZweiSeitenErgebenDieselbeFolge) {
    constexpr u32 kTakte = 1000;
    for (const u32 delay : {1u, 3u, 10u}) {
        u32 lcg = 12345;
        const auto zufall = [&lcg] {
            lcg = lcg * 1103515245u + 12345u;
            return lcg >> 8;
        };

        struct Nachricht {
            u32 ankunft, frame, pad;
        };
        struct Seite {
            Netplay::Lockstep l;
            std::vector<Nachricht> eingang{};
            std::vector<Netplay::FramePads> folge{};
            std::vector<u32> gesendet{};
            u32 geplant = 0; // Frames, fuer die ScheduleLocal schon lief
        };
        Seite seiten[2] = {{Netplay::Lockstep(0, delay)}, {Netplay::Lockstep(1, delay)}};

        for (u32 takt = 0; takt < kTakte * 20 && (seiten[0].folge.size() < kTakte || seiten[1].folge.size() < kTakte); ++takt) {
            for (u32 s = 0; s < 2; ++s) {
                Seite& ich = seiten[s];
                for (size_t i = 0; i < ich.eingang.size();) {
                    if (ich.eingang[i].ankunft <= takt) {
                        ASSERT_TRUE(ich.l.OnRemote(ich.eingang[i].frame, ich.eingang[i].pad));
                        ich.eingang.erase(ich.eingang.begin() + i);
                    } else {
                        ++i;
                    }
                }
                if (ich.folge.size() == kTakte) {
                    continue;
                }
                if (ich.geplant == ich.l.Current()) {
                    const u32 pad = zufall();
                    const u32 frame = ich.l.ScheduleLocal(pad);
                    ich.gesendet.push_back(pad);
                    ++ich.geplant;
                    seiten[1 - s].eingang.push_back({takt + zufall() % delay, frame, pad});
                }
                if (ich.l.Ready()) {
                    ich.folge.push_back(ich.l.Consume());
                }
            }
        }

        ASSERT_EQ(kTakte, seiten[0].folge.size());
        ASSERT_EQ(kTakte, seiten[1].folge.size());
        for (u32 f = 0; f < kTakte; ++f) {
            for (u32 s = 0; s < 2; ++s) {
                const u32 erwartet = f < delay ? 0 : seiten[s].gesendet[f - delay];
                ASSERT_EQ(erwartet, seiten[0].folge[f].pad[s]) << "delay " << delay << " Frame " << f;
                ASSERT_EQ(erwartet, seiten[1].folge[f].pad[s]) << "delay " << delay << " Frame " << f;
            }
        }
    }
}

TEST(StateHash, ReihenfolgeZaehlt) {
    Netplay::StateHasher a; a.AddU32(1); a.AddU32(2);
    Netplay::StateHasher b; b.AddU32(2); b.AddU32(1);
    EXPECT_NE(a.Value(), b.Value());
}

TEST(StateHash, U16IstNichtU32) {
    Netplay::StateHasher a; a.AddU16(1);
    Netplay::StateHasher b; b.AddU32(1);
    EXPECT_NE(a.Value(), b.Value());
}

TEST(StateHash, GanzzahlenGehenLittleEndianEin) {
    Netplay::StateHasher a; a.AddU8(0xaa); a.AddU16(0x0201); a.AddU32(0x06050403);
    const u8 bytes[] = {0xaa, 1, 2, 3, 4, 5, 6};
    Netplay::StateHasher b; b.AddBytes(bytes, sizeof(bytes));
    EXPECT_EQ(a.Value(), b.Value());
    EXPECT_EQ(Netplay::Fnv1a64(bytes, sizeof(bytes)), a.Value());
}

TEST(StateHash, PruefsummenFrameNachAbstand) {
    EXPECT_TRUE(Netplay::IsChecksumFrame(0, 30));
    EXPECT_FALSE(Netplay::IsChecksumFrame(29, 30));
    EXPECT_TRUE(Netplay::IsChecksumFrame(60, 30));
}

TEST(StateHash, AbstandNullIstNieEinPruefsummenFrame) {
    EXPECT_FALSE(Netplay::IsChecksumFrame(0, 0));
    EXPECT_FALSE(Netplay::IsChecksumFrame(30, 0));
}

TEST(Ledger, GleicheWerteInBeliebigerAnkunftsreihenfolge) {
    Netplay::ChecksumLedger l; l.Remote(30, 7); l.Local(0, 5); l.Remote(0, 5); l.Local(30, 7);
    EXPECT_FALSE(l.FirstMismatch());
    EXPECT_EQ(0u, l.Pending());
}

TEST(Ledger, MeldetFruehestenAbweichendenFrame) {
    Netplay::ChecksumLedger l;
    l.Local(30, 1); l.Local(60, 2); l.Local(90, 3);
    l.Remote(30, 1);
    EXPECT_FALSE(l.FirstMismatch());
    l.Remote(90, 33);
    l.Remote(60, 22);
    ASSERT_TRUE(l.FirstMismatch());
    EXPECT_EQ(60u, *l.FirstMismatch());
    EXPECT_EQ(0u, l.Pending());
}

TEST(Ledger, OffeneEintraegeSindBegrenzt) {
    Netplay::ChecksumLedger l;
    for (u32 f = 0; f < 300; ++f) {
        l.Local(f, f);
    }
    EXPECT_EQ(256u, l.Pending());
    for (u32 f = 0; f < 300; ++f) {
        l.Remote(1000 + f, f);
    }
    EXPECT_EQ(512u, l.Pending());
}

TEST(Ledger, AeltesterEintragFaelltHeraus) {
    Netplay::ChecksumLedger l;
    for (u32 f = 0; f <= 256; ++f) {
        l.Local(f, 1);
    }
    l.Remote(0, 2); // Frame 0 ist verdraengt, bleibt also offen
    EXPECT_FALSE(l.FirstMismatch());
    l.Remote(1, 2);
    ASSERT_TRUE(l.FirstMismatch());
    EXPECT_EQ(1u, *l.FirstMismatch());
}

TEST(Ledger, UnsinnigeFramesDerGegenstelleVerstopfenNichts) {
    Netplay::ChecksumLedger l;
    for (u32 f = 0; f < 256; ++f) {
        l.Remote(0xffffff00u + f, 1);
    }
    l.Remote(30, 2);
    l.Local(30, 3);
    ASSERT_TRUE(l.FirstMismatch());
    EXPECT_EQ(30u, *l.FirstMismatch());
}

TEST(Ledger, ZweiterWertFuerOffenenFrameWirdVerworfen) {
    Netplay::ChecksumLedger l;
    l.Remote(30, 7);
    l.Remote(30, 8);
    EXPECT_EQ(1u, l.Pending());
    l.Local(30, 7);
    EXPECT_FALSE(l.FirstMismatch());
    EXPECT_EQ(0u, l.Pending());
}

// Ein zweites ScheduleLocal im selben Takt (etwa in einer Warteschleife) darf das
// schon geplante Pad nicht ueberschreiben, sonst rechnen beide Seiten verschieden.
TEST(Lockstep, ZweitesScheduleLocalImSelbenTaktBehaeltDenErstenWert) {
    Netplay::Lockstep l(0, 1);
    EXPECT_EQ(1u, l.ScheduleLocal(0x5));
    EXPECT_EQ(1u, l.ScheduleLocal(0x6)); // derselbe Takt, kein Consume dazwischen
    ASSERT_TRUE(l.OnRemote(1, 0x2));
    l.Consume(); // Frame 0 ist vorbelegt
    ASSERT_TRUE(l.Ready());
    const auto p = l.Consume();
    EXPECT_EQ(0x5u, p.pad[0]);
    EXPECT_EQ(0x2u, p.pad[1]);
}

namespace {

struct FakeNetplayDriver final : Netplay::INetplayDriver
{
    bool inSession = true;
    bool tickResult = true;
    u32 ticks = 0;
    u32 frameEnds = 0;
    u32 lastLocal = 0;
    u32 pads[2] = {0, 0};

    bool InSession() const override { return inSession; }
    bool Tick(u32 localPad, u32 out[2]) override
    {
        ++ticks;
        lastLocal = localPad;
        out[0] = pads[0];
        out[1] = pads[1];
        return tickResult;
    }
    void OnFrameEnd() override { ++frameEnds; }
};

struct LocalReads
{
    u32 count = 0;
    u32 value = 0x77;
};

u32 ReadLocalForTest(void* ctx)
{
    auto* r = static_cast<LocalReads*>(ctx);
    ++r->count;
    return r->value;
}

} // namespace

TEST(NetplayInput, OhneSitzungLiestPad0LokalUndPad1Null) {
    FakeNetplayDriver d;
    d.inSession = false;
    LocalReads r;
    Netplay::NetplayInput in;
    EXPECT_EQ(0x77u, in.Get(d, 0, ReadLocalForTest, &r));
    EXPECT_EQ(0u, in.Get(d, 1, ReadLocalForTest, &r));
    EXPECT_EQ(0u, d.ticks);
    EXPECT_EQ(1u, r.count);
    EXPECT_FALSE(in.SessionLost());
}

TEST(NetplayInput, EinTaktProPaar) {
    FakeNetplayDriver d;
    LocalReads r;
    Netplay::NetplayInput in;
    for (u32 i = 0; i < 3; ++i) {
        in.Get(d, 0, ReadLocalForTest, &r);
        in.Get(d, 1, ReadLocalForTest, &r);
    }
    EXPECT_EQ(3u, d.ticks);
    EXPECT_EQ(3u, r.count);
}

TEST(NetplayInput, Pad1KommtAusDemselbenFrame) {
    FakeNetplayDriver d;
    d.pads[0] = 0xA;
    d.pads[1] = 0xB;
    LocalReads r;
    Netplay::NetplayInput in;
    EXPECT_EQ(0xAu, in.Get(d, 0, ReadLocalForTest, &r));
    EXPECT_EQ(0x77u, d.lastLocal);
    d.pads[1] = 0xC; // ein spaeterer Frame darf Pad 1 nicht mehr aendern
    EXPECT_EQ(0xBu, in.Get(d, 1, ReadLocalForTest, &r));
    EXPECT_EQ(1u, d.ticks);
}

// Der Demo-Abbruch in AE InputObject::Update kehrt nach GetInput(0) zurueck.
// Ein weiterer GetInput(0) ist dann der naechste Takt, ein doppeltes GetInput(1) kein Takt.
TEST(NetplayInput, NurPad0ErzeugtTakte) {
    FakeNetplayDriver d;
    LocalReads r;
    Netplay::NetplayInput in;
    in.Get(d, 0, ReadLocalForTest, &r);
    in.Get(d, 0, ReadLocalForTest, &r);
    EXPECT_EQ(2u, d.ticks);
    in.Get(d, 1, ReadLocalForTest, &r);
    in.Get(d, 1, ReadLocalForTest, &r);
    EXPECT_EQ(2u, d.ticks);
    EXPECT_EQ(2u, r.count);
}

TEST(NetplayInput, SitzungsendeImTaktLiefertNull) {
    FakeNetplayDriver d;
    d.pads[0] = 0xA;
    d.pads[1] = 0xB;
    LocalReads r;
    Netplay::NetplayInput in;
    EXPECT_EQ(0xAu, in.Get(d, 0, ReadLocalForTest, &r));
    EXPECT_EQ(0xBu, in.Get(d, 1, ReadLocalForTest, &r));
    EXPECT_FALSE(in.SessionLost());
    d.tickResult = false;
    EXPECT_EQ(0u, in.Get(d, 0, ReadLocalForTest, &r));
    EXPECT_EQ(0u, in.Get(d, 1, ReadLocalForTest, &r));
    EXPECT_TRUE(in.SessionLost());
}

// --- Task 8: Kommandozeile und Sitzungsstart ---

namespace {

Netplay::NetplayArgs ParseOk(const char* cmd)
{
    Netplay::NetplayArgs a;
    std::string err;
    EXPECT_TRUE(Netplay::ParseNetplayArgs(cmd, a, err)) << cmd << ": " << err;
    EXPECT_TRUE(err.empty());
    return a;
}

std::string ParseErr(const char* cmd)
{
    Netplay::NetplayArgs a;
    std::string err;
    EXPECT_FALSE(Netplay::ParseNetplayArgs(cmd, a, err)) << cmd;
    EXPECT_FALSE(err.empty()) << cmd;
    return err;
}

} // namespace

TEST(NetplayArgs, OhneSchalterIstNetplayAus) {
    EXPECT_EQ(0, ParseOk("").role);
    EXPECT_EQ(0, ParseOk("-record=x.rec -flush").role);
    Netplay::NetplayArgs a;
    std::string err;
    EXPECT_TRUE(Netplay::ParseNetplayArgs(nullptr, a, err));
    EXPECT_EQ(0, a.role);
}

TEST(NetplayArgs, JoinMitAdresseUndPort) {
    const auto a = ParseOk("-join=10.0.0.2:7777 -code=ab23-cd45");
    EXPECT_EQ(2, a.role);
    EXPECT_EQ("10.0.0.2", a.host);
    EXPECT_EQ(7777, a.port);
    EXPECT_EQ("ab23-cd45", a.code);
    EXPECT_FALSE(a.batch);
}

TEST(NetplayArgs, HostMitPortUndDelay) {
    const auto a = ParseOk("-host=7777 -netdelay=5");
    EXPECT_EQ(1, a.role);
    EXPECT_EQ(7777, a.port);
    EXPECT_EQ(5, a.delay);
    EXPECT_EQ(30, a.checksumInterval);
}

TEST(NetplayArgs, Standardwerte) {
    const auto a = ParseOk("-host=7777");
    EXPECT_EQ(3, a.delay);
    EXPECT_EQ(30, a.checksumInterval);
    EXPECT_FALSE(a.batch);
    EXPECT_EQ(0u, a.exitAfter);
    EXPECT_EQ(0u, a.botSeed);
    EXPECT_EQ(0u, a.botPauseAt);
    EXPECT_EQ(0u, a.debugDesyncAt);
}

TEST(NetplayArgs, AlleSchalter) {
    const auto a = ParseOk("-host=1234 -netdelay=10 -netchecksum=60 -netbatch -netexit_after=1800 -netbot=7 -netbot_pause_at=600 -netdebug_desync_at=300");
    EXPECT_EQ(1234, a.port);
    EXPECT_EQ(10, a.delay);
    EXPECT_EQ(60, a.checksumInterval);
    EXPECT_TRUE(a.batch);
    EXPECT_EQ(1800u, a.exitAfter);
    EXPECT_EQ(7u, a.botSeed);
    EXPECT_EQ(600u, a.botPauseAt);
    EXPECT_EQ(300u, a.debugDesyncAt);
}

TEST(NetplayArgs, CoopFree) {
    EXPECT_TRUE(ParseOk("-host=7777").freeRoam); // COOP: frei ist Standard (Task 12)
    EXPECT_TRUE(ParseOk("-host=7777 -coop_free").freeRoam);
    EXPECT_TRUE(ParseOk("-join=10.0.0.2:7777 -code=ab23-cd45 -coop_free").freeRoam);
    EXPECT_EQ("Netzwerk-Schalter ohne -host= oder -join=.", ParseErr("-coop_free"));
}

TEST(NetplayArgs, CoopLeash) {
    EXPECT_FALSE(ParseOk("-host=7777 -coop_leash").freeRoam);
    EXPECT_FALSE(ParseOk("-join=10.0.0.2:7777 -code=ab23-cd45 -coop_leash").freeRoam);
    EXPECT_EQ("Netzwerk-Schalter ohne -host= oder -join=.", ParseErr("-coop_leash"));
    EXPECT_EQ("-coop_free und -coop_leash schliessen sich aus.", ParseErr("-host=7777 -coop_free -coop_leash"));
    EXPECT_EQ("-coop_free und -coop_leash schliessen sich aus.", ParseErr("-host=7777 -coop_leash -coop_free"));
}

TEST(NetplayArgs, NetdelayAusserhalbDesBereichs) {
    EXPECT_EQ("netdelay muss zwischen 1 und 10 liegen", ParseErr("-host=7777 -netdelay=0"));
    EXPECT_EQ("netdelay muss zwischen 1 und 10 liegen", ParseErr("-host=7777 -netdelay=11"));
    EXPECT_EQ("netdelay muss zwischen 1 und 10 liegen", ParseErr("-host=7777 -netdelay=x"));
}

TEST(NetplayArgs, NetchecksumNullIstFehler) {
    ParseErr("-host=7777 -netchecksum=0");
    ParseErr("-host=7777 -netchecksum=70000");
}

TEST(NetplayArgs, JoinOhnePortIstFehler) {
    ParseErr("-join=foo");
    ParseErr("-join=foo: -code=X");
    ParseErr("-join=:7777 -code=X");
    ParseErr("-join=1.2.3.4:0 -code=X");
    ParseErr("-join=1.2.3.4:65536 -code=X");
    ParseErr("-join=1.2.3.4:77a -code=X");
}

TEST(NetplayArgs, HostUndJoinZusammenIstFehler) {
    ParseErr("-host=7777 -join=1.2.3.4:7777 -code=X");
}

TEST(NetplayArgs, HostOhneGueltigenPortIstFehler) {
    ParseErr("-host=");
    ParseErr("-host=0");
    ParseErr("-host=99999");
}

TEST(NetplayArgs, JoinBrauchtSitzungscode) {
    ParseErr("-join=1.2.3.4:7777");
}

TEST(NetplayArgs, NetplayNichtZusammenMitAufnahmeOderWiedergabe) {
    ParseErr("-host=7777 -record=x.rec");
    ParseErr("-join=1.2.3.4:7777 -code=X -play=x.rec");
}

TEST(NetplayArgs, NetSchalterOhneRolleSindFehler) {
    // Ein vergessenes -host/-join soll nicht still ein Einzelspiel starten.
    ParseErr("-netbatch");
    ParseErr("-netdelay=3");
}

TEST(NetplayArgs, UnbekannteSchalterStoerenNicht) {
    const auto a = ParseOk("-it_is_me_your_father -host=7777 -fastest");
    EXPECT_EQ(1, a.role);
}

TEST(ApplyStartSession, UebernimmtDieWerteDesHosts) {
    Netplay::StartSession s{};
    s.startInMap = 1;
    s.level = 3;
    s.path = 4;
    s.camera = 5;
    s.xpos = -6;
    s.ypos = 7;
    Netplay::MenuStartFields f{false, 9, 9, 9, 9, 9};
    Netplay::ApplyStartSession(s, f);
    EXPECT_TRUE(f.startInMap);
    EXPECT_EQ(3, f.level);
    EXPECT_EQ(4, f.path);
    EXPECT_EQ(5, f.camera);
    EXPECT_EQ(-6, f.xpos);
    EXPECT_EQ(7, f.ypos);
}

// Review Focus 4, Variante b: der Gast hatte Level-Select gewaehlt, der Host nicht.
TEST(ApplyStartSession, VerwirftLevelSelectDesGastes) {
    Netplay::StartSession s{};
    s.startInMap = 0;
    s.level = 1;
    s.path = 15;
    s.camera = 1;
    s.xpos = 1378;
    s.ypos = 83;
    Netplay::MenuStartFields f{true, 8, 2, 3, 100, 200};
    Netplay::ApplyStartSession(s, f);
    EXPECT_FALSE(f.startInMap);
    EXPECT_EQ(1, f.level);
    EXPECT_EQ(15, f.path);
    EXPECT_EQ(1, f.camera);
    EXPECT_EQ(1378, f.xpos);
    EXPECT_EQ(83, f.ypos);
}

TEST(NetplayLobby, Fenstertitel) {
    EXPECT_EQ("[Host :7777 \xe2\x80\x93 warte auf Mitspieler] Code: AB23CD45", Netplay::LobbyTitleHostWaiting(7777, "AB23CD45"));
    EXPECT_EQ("[Verbunden mit 127.0.0.1]", Netplay::LobbyTitleConnected("127.0.0.1"));
    EXPECT_EQ("[Gast \xe2\x80\x93 verbinde mit 10.0.0.2:7777]", Netplay::LobbyTitleGuestConnecting("10.0.0.2", 7777));
    EXPECT_EQ(std::string("Warte auf Mitspieler \xe2\x80\xa6"), Netplay::kTitleWaitingForPartner);
}

TEST(NetplayLobby, Zusammenfassung) {
    EXPECT_EQ("NETPLAY-SUMMARY role=host simFrames=1800 ticks=1801 inputHash=00000000000000ff exit=0",
              Netplay::SummaryLine(true, 1800, 1801, 0xff, 0));
    EXPECT_EQ("NETPLAY-SUMMARY role=guest simFrames=0 ticks=0 inputHash=cbf29ce484222325 exit=4",
              Netplay::SummaryLine(false, 0, 0, 0xcbf29ce484222325ull, 4));
}

TEST(NetplayLobby, StartSessionZeile) {
    Netplay::StartSession s{};
    s.inputDelay = 3;
    s.checksumInterval = 30;
    s.frameCount = 1234;
    s.rng[0] = 1;
    s.rng[1] = 2;
    s.rng[2] = 3;
    s.rng[3] = 4;
    s.rng[4] = 5;
    s.startInMap = 0;
    s.level = 1;
    s.path = 15;
    s.camera = 1;
    s.xpos = 1378;
    s.ypos = 83;
    s.freeRoam = 1;
    EXPECT_EQ("NETPLAY-STARTSESSION role=guest delay=3 checksum=30 frameCount=1234 rng=1,2,3,4,5 startInMap=0 level=1 path=15 camera=1 x=1378 y=83 coopFree=1",
              Netplay::StartSessionLine(false, s));
}

// ---- Task 9: Desync-Bericht ----

TEST(DesyncReport, LogZeilenUndDateiname) {
    EXPECT_EQ("NETPLAY-CHECKSUM simFrame=0 hash=cbf29ce484222325", Netplay::ChecksumLine(0, 0xcbf29ce484222325ull));
    EXPECT_EQ("NETPLAY-CHECKSUM simFrame=30 hash=00000000000000ff", Netplay::ChecksumLine(30, 0xff));
    EXPECT_EQ("NETPLAY-DESYNC simFrame=330", Netplay::DesyncLine(330));
    EXPECT_EQ("netplay-desync-host-330.log", Netplay::DesyncFileName(true, 330));
    EXPECT_EQ("netplay-desync-guest-0.log", Netplay::DesyncFileName(false, 0));
    EXPECT_EQ("Spielstand auseinandergelaufen (Frame 330). Details: netplay-desync-guest-330.log",
              Netplay::DesyncBoxText(330, "netplay-desync-guest-330.log"));
}

TEST(DesyncReport, KopfMitBeidenHashes) {
    EXPECT_EQ("NETPLAY-DESYNC simFrame=330 role=host\n"
              "local=0000000000000001 remote=0000000000000002\n"
              "detectedAtSimFrame=332\n"
              "dump=simFrame 330\n",
              Netplay::DesyncHeader(true, 330, 1ull, 2ull, 332, true));
}

TEST(DesyncReport, KopfOhneHashesUndOhneGespeichertenDump) {
    EXPECT_EQ("NETPLAY-DESYNC simFrame=60 role=guest\n"
              "local=unbekannt remote=unbekannt\n"
              "detectedAtSimFrame=400\n"
              "dump=aktueller Zustand an simFrame 400 (simFrame 60 nicht mehr gespeichert)\n",
              Netplay::DesyncHeader(false, 60, std::nullopt, std::nullopt, 400, false));
}

TEST(ChecksumHistory, MerktLokaleUndEntfernteWerte) {
    Netplay::ChecksumHistory h;
    h.Local(30, 0xaa, "dump30");
    h.Remote(30, 0xbb);
    h.Remote(60, 0xcc); // Gegenstelle ist voraus
    ASSERT_TRUE(h.LocalHash(30).has_value());
    EXPECT_EQ(0xaau, *h.LocalHash(30));
    EXPECT_EQ(0xbbu, *h.RemoteHash(30));
    EXPECT_EQ(0xccu, *h.RemoteHash(60));
    ASSERT_NE(nullptr, h.LocalDump(30));
    EXPECT_EQ("dump30", *h.LocalDump(30));
    EXPECT_FALSE(h.LocalHash(60).has_value());
    EXPECT_EQ(nullptr, h.LocalDump(60));
}

TEST(ChecksumHistory, VergisstDieAeltestenUeberDerGrenze) {
    Netplay::ChecksumHistory h;
    for (u32 i = 0; i <= Netplay::ChecksumHistory::kKeep; ++i)
    {
        h.Local(i * 30, i, "d");
        h.Remote(i * 30, i);
    }
    EXPECT_FALSE(h.LocalHash(0).has_value());
    EXPECT_EQ(nullptr, h.LocalDump(0));
    EXPECT_FALSE(h.RemoteHash(0).has_value());
    EXPECT_TRUE(h.LocalHash(30).has_value());
    EXPECT_TRUE(h.RemoteHash(Netplay::ChecksumHistory::kKeep * 30).has_value());
}

TEST(ChecksumHistory, ErsterWertJeFrameGilt) {
    Netplay::ChecksumHistory h;
    h.Remote(30, 1);
    h.Remote(30, 2); // doppelt gesendet: wie im Ledger zaehlt der erste
    EXPECT_EQ(1u, *h.RemoteHash(30));
}

TEST(NetplayArgs, DebugDesyncAt) {
    EXPECT_EQ(0u, ParseOk("-host=7777").debugDesyncAt);
    EXPECT_EQ(300u, ParseOk("-join=127.0.0.1:7777 -code=ABCDEFGH -netdebug_desync_at=300").debugDesyncAt);
}

// Fuer Task 8, Step 7: -netbatch startet automatisch, -netfmv laesst die FMVs trotzdem laufen.
TEST(NetplayArgs, NetfmvLaesstFmvsImBatchLaufen) {
    EXPECT_FALSE(ParseOk("-host=7777 -netbatch").showFmv);
    EXPECT_TRUE(ParseOk("-host=7777 -netbatch -netfmv").showFmv);
}

// ---- Sitzungsende (Task 9 Important 1, M1 aus task-8-review) ----

TEST(SessionEnd, AbschlusspruefsummeNurWennEndframeKeinPruefframe) {
    EXPECT_FALSE(Netplay::NeedsFinalChecksum(0, 30));
    EXPECT_FALSE(Netplay::NeedsFinalChecksum(300, 30));
    EXPECT_TRUE(Netplay::NeedsFinalChecksum(301, 30));
    EXPECT_TRUE(Netplay::NeedsFinalChecksum(329, 30));
    EXPECT_FALSE(Netplay::NeedsFinalChecksum(5, 1)); // Intervall 1: jeder Frame ist Pruefframe
}

TEST(SessionEnd, IntervallNullPruefsummenAus) {
    EXPECT_FALSE(Netplay::NeedsFinalChecksum(17, 0));
}

TEST(SessionEnd, LetzterGeplanterFrame) {
    // Takt c verbraucht, der letzte Takt hat c-1+delay eingeplant.
    EXPECT_EQ(3u, Netplay::LastScheduledFrame(1, 3));
    EXPECT_EQ(609u, Netplay::LastScheduledFrame(600, 10));
}

TEST(SessionEnd, PartnerLiefWeiterNurBeiGroesseremFrame) {
    EXPECT_FALSE(Netplay::PartnerRanOn(0, 3));
    EXPECT_FALSE(Netplay::PartnerRanOn(3, 3));
    EXPECT_TRUE(Netplay::PartnerRanOn(4, 3));
    EXPECT_TRUE(Netplay::PartnerRanOn(0xFFFFFFFFu, 3));
}

TEST(SessionEnd, HostStartetErstNachAbschlusspruefsummeDesGastes) {
    EXPECT_TRUE(Netplay::HostMayStart(false, false)); // erste Sitzung: nichts abzuwarten
    EXPECT_FALSE(Netplay::HostMayStart(true, false));
    EXPECT_TRUE(Netplay::HostMayStart(true, true));
}

// ---- Bot-Eingabe und Pause (Task 10) ----

namespace {
// Maske wie in CoopNetplay.cpp: Bits 0..18 der AE-Eingabe (Richtungen, Aktionen, GameSpeak, Chant).
constexpr u32 kBotMask = (1u << 19) - 1;
constexpr u32 kDirMask = 0xFu; // Up, Down, Left, Right
u32 Bits(u32 v)
{
    u32 n = 0;
    for (; v; v &= v - 1)
    {
        ++n;
    }
    return n;
}
}

TEST(BotInput, GleicherSeedGleicheFolge) {
    Netplay::BotInput a(1234, kBotMask);
    Netplay::BotInput b(1234, kBotMask);
    for (int i = 0; i < 10000; ++i)
    {
        ASSERT_EQ(a.Next(), b.Next()) << "Aufruf " << i;
    }
}

TEST(BotInput, VerschiedeneSeedsVerschiedeneFolgen) {
    Netplay::BotInput a(1, kBotMask);
    Netplay::BotInput b(2, kBotMask);
    int different = 0;
    for (int i = 0; i < 10000; ++i)
    {
        different += a.Next() != b.Next() ? 1 : 0;
    }
    EXPECT_GT(different, 100);
}

TEST(BotInput, NurErlaubteBits) {
    for (const u32 mask : {kBotMask, 0x3u, 0x5u | (1u << 5), 0u})
    {
        Netplay::BotInput bot(7, mask);
        for (int i = 0; i < 10000; ++i)
        {
            const u32 v = bot.Next();
            ASSERT_EQ(0u, v & ~mask) << "mask " << mask << " Aufruf " << i;
        }
    }
}

TEST(BotInput, NieZweiRichtungenGegeneinander) {
    Netplay::BotInput bot(99, kBotMask);
    for (int i = 0; i < 10000; ++i)
    {
        const u32 v = bot.Next();
        ASSERT_NE(0x3u, v & 0x3u) << "Up|Down Aufruf " << i;
        ASSERT_NE(0xCu, v & 0xCu) << "Left|Right Aufruf " << i;
    }
}

TEST(BotInput, HoechstensEineRichtungUndEinAktionsbit) {
    Netplay::BotInput bot(5, kBotMask);
    u32 sawDir = 0, sawAction = 0, sawNothing = 0;
    for (int i = 0; i < 10000; ++i)
    {
        const u32 v = bot.Next();
        const u32 dir = v & kDirMask;
        const u32 act = v & ~kDirMask;
        ASSERT_LE(Bits(dir), 1u);
        ASSERT_LE(Bits(act), 1u);
        sawDir += dir ? 1 : 0;
        sawAction += act ? 1 : 0;
        sawNothing += v == 0 ? 1 : 0;
    }
    EXPECT_GT(sawDir, 0u);
    EXPECT_GT(sawAction, 0u);
    EXPECT_GT(sawNothing, 0u);
}

TEST(BotInput, HaeltJedeKombinationMindestensZehnAufrufe) {
    // Gleiche Kombinationen hintereinander verschmelzen zu laengeren Laeufen; kuerzer als 10 darf nie einer sein.
    Netplay::BotInput bot(3, kBotMask);
    u32 prev = bot.Next();
    u32 run = 1;
    int runs = 0;
    for (int i = 0; i < 20000; ++i)
    {
        const u32 v = bot.Next();
        if (v == prev)
        {
            ++run;
        }
        else
        {
            ASSERT_GE(run, 10u);
            ++runs;
            run = 1;
            prev = v;
        }
    }
    EXPECT_GT(runs, 100);   // hoechstens 60 Aufrufe je Kombination: mindestens 20000/60 Wechsel abzueglich gleicher Nachfolger
    EXPECT_LT(runs, 2001);  // mindestens 10 Aufrufe je Kombination
}

TEST(PauseOwner, KeinerEinerBeide) {
    constexpr u32 P = 1u << 10;
    EXPECT_EQ(-1, Netplay::PauseOwnerSlot(0, 0, P));
    EXPECT_EQ(0, Netplay::PauseOwnerSlot(P, 0, P));
    EXPECT_EQ(1, Netplay::PauseOwnerSlot(0, P, P));
    EXPECT_EQ(0, Netplay::PauseOwnerSlot(P, P, P));
}

TEST(PauseOwner, AndereBitsZaehlenNicht) {
    constexpr u32 P = 1u << 10;
    EXPECT_EQ(-1, Netplay::PauseOwnerSlot(~P, ~P, P));
    EXPECT_EQ(1, Netplay::PauseOwnerSlot(~P, P | 1u, P));
}

namespace {
constexpr Netplay::BotKeys kKeys{1u << 21, 1u << 20, 1u << 0}; // pause, confirm, up
u32 ScriptPad(u32 frame, u32 pauseAt, u32 quitAt)
{
    u32 pad = 0xDEADu; // Zufallswert des Bots
    Netplay::BotScriptPad(frame, pauseAt, quitAt, kKeys, pad);
    return pad;
}
}

TEST(BotScript, OhneSkriptBleibtDerZufallswert) {
    for (const u32 f : {0u, 1u, 600u, 100000u})
    {
        u32 pad = 0xDEADu;
        EXPECT_FALSE(Netplay::BotScriptPad(f, 0, 0, kKeys, pad));
        EXPECT_EQ(0xDEADu, pad);
    }
}

TEST(BotScript, PauseUndFortsetzen) {
    EXPECT_EQ(0xDEADu, ScriptPad(599, 600, 0));
    EXPECT_EQ(kKeys.pause, ScriptPad(600, 600, 0));
    EXPECT_EQ(kKeys.pause, ScriptPad(601, 600, 0));
    EXPECT_EQ(0u, ScriptPad(602, 600, 0));
    EXPECT_EQ(0u, ScriptPad(719, 600, 0));
    EXPECT_EQ(kKeys.confirm, ScriptPad(720, 600, 0));
    EXPECT_EQ(kKeys.confirm, ScriptPad(721, 600, 0));
    EXPECT_EQ(0xDEADu, ScriptPad(722, 600, 0));
}

TEST(BotScript, QuitUeberDasPausemenue) {
    // Pause, Up auf "Quit", Bestaetigen, "Ja"; jede Taste zwei Takte (eine Flanke), dazwischen Stillstand.
    EXPECT_EQ(0xDEADu, ScriptPad(299, 0, 300));
    EXPECT_EQ(kKeys.pause, ScriptPad(300, 0, 300));
    EXPECT_EQ(kKeys.pause, ScriptPad(301, 0, 300));
    EXPECT_EQ(0u, ScriptPad(302, 0, 300));
    EXPECT_EQ(0u, ScriptPad(329, 0, 300));
    EXPECT_EQ(kKeys.up, ScriptPad(330, 0, 300));
    EXPECT_EQ(kKeys.up, ScriptPad(331, 0, 300));
    EXPECT_EQ(0u, ScriptPad(332, 0, 300));
    EXPECT_EQ(kKeys.confirm, ScriptPad(360, 0, 300));
    EXPECT_EQ(kKeys.confirm, ScriptPad(361, 0, 300));
    EXPECT_EQ(0u, ScriptPad(362, 0, 300));
    EXPECT_EQ(kKeys.confirm, ScriptPad(390, 0, 300));
    EXPECT_EQ(kKeys.confirm, ScriptPad(391, 0, 300));
    // Danach bis zum Sitzungsende Stillstand: zufaellige Tasten wuerden das Hauptmenue bedienen.
    EXPECT_EQ(0u, ScriptPad(392, 0, 300));
    EXPECT_EQ(0u, ScriptPad(100000, 0, 300));
}

TEST(BotScript, QuitGehtVorPause) {
    EXPECT_EQ(kKeys.up, ScriptPad(330, 300, 300));
    EXPECT_EQ(0u, ScriptPad(420, 300, 300)); // Pause wuerde hier fortsetzen
}

TEST(NetplayArgs, BotQuitAt) {
    EXPECT_EQ(0u, ParseOk("-host=7777").botQuitAt);
    EXPECT_EQ(900u, ParseOk("-host=7777 -netbot=3 -netbot_quit_at=900").botQuitAt);
    EXPECT_EQ("netbot_quit_at erwartet eine Zahl.", ParseErr("-host=7777 -netbot_quit_at=x"));
    EXPECT_EQ("Netzwerk-Schalter ohne -host= oder -join=.", ParseErr("-netbot_quit_at=5"));
}

TEST(PauseOwner, Pad1ZaehltLokalNurMitZweitemHeldenImNetzwerkspielImmer) {
    EXPECT_FALSE(Netplay::PausePad1Counts(0, false));
    EXPECT_FALSE(Netplay::PausePad1Counts(1, false)); // lokal: streunendes Pad 2 pausiert nicht
    EXPECT_TRUE(Netplay::PausePad1Counts(2, false));
    // Netzwerkspiel: Pad 1 ist immer das echte Pad des Gastes, auch wenn nur ein Held registriert ist
    EXPECT_TRUE(Netplay::PausePad1Counts(1, true));
    EXPECT_TRUE(Netplay::PausePad1Counts(2, true));
}

TEST(SessionEnd, AbschlusspruefsummeMitZeitlimit) {
    EXPECT_GE(Netplay::kFinalChecksumTimeoutMs, 30000u); // deutlich ueber Menue-/Ladezeiten
    EXPECT_FALSE(Netplay::FinalChecksumOverdue(0, 60000));
    EXPECT_FALSE(Netplay::FinalChecksumOverdue(59999, 60000));
    EXPECT_TRUE(Netplay::FinalChecksumOverdue(60000, 60000));
    EXPECT_TRUE(Netplay::FinalChecksumOverdue(1000000, 60000));
}

TEST(NetplayArgs, DebugStallFinal) {
    EXPECT_EQ(0u, ParseOk("-host=7777").debugStallFinalSec);
    EXPECT_EQ(75u, ParseOk("-host=7777 -netdebug_stall_final=75").debugStallFinalSec);
    EXPECT_EQ("netdebug_stall_final erwartet Sekunden (0 bis 600).", ParseErr("-host=7777 -netdebug_stall_final=601"));
}

TEST(OutOfMap, ReiterAufFallendemElumStirbtUndDerElumGehtVerloren) {
    // Reitet ein Held einen fallenden Elum, ist seine Linie null (SyncToElum_42D850) und seine y die des Elums:
    // unter dem Kartenboden stirbt er wie jeder Held (Abe.cpp steigt vorher wie in der Todesgrube ab).
    EXPECT_TRUE(HeroFellOutOfMap(1441, 1440, true, true, false, false));
    // Steht der Elum auf einer Linie, teilt der Reiter sie: kein Ausloesen.
    EXPECT_FALSE(HeroFellOutOfMap(1441, 1440, true, true, true, false));
    // Danach ist der Reiter tot: der Elum ueberlebt nicht (Upstream-Verhalten beim Tod des Reiters), auch wenn
    // der Partner lebt; reitet der Partner ihn, bleibt er.
    constexpr unsigned int kPartnerOnly = 1u << 1;
    EXPECT_FALSE(ElumSurvivesHeroDeath(kPartnerOnly, 0));
    EXPECT_TRUE(ElumSurvivesHeroDeath(kPartnerOnly, 1));
}

TEST(CameraFallback, WiederholtSichAlleSechzigFramesSolangeKeinerZurueckkommt) {
    // Springt die Kamera, aber der Zielheld steht danach doch nicht in der Kamerazelle (z. B. gleiche Kameranummer
    // in zwei Zellen), loest der Rueckfall nach weiteren 60 Frames erneut aus - nicht frueher, nicht oefter.
    const CameraFallbackSlot draussen[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{2, 0}, true}};
    s32 counter = 0;
    int triggers = 0;
    for (int frame = 1; frame <= 3 * kCameraFallbackFrames; ++frame)
    {
        const CameraFallbackResult r = StepCameraFallback(draussen, 2, CameraCell{1, 2}, false, counter);
        counter = r.mCounter;
        if (r.mTargetSlot >= 0)
        {
            ++triggers;
            EXPECT_EQ(0, frame % kCameraFallbackFrames) << "Ausloesung an Frame " << frame;
        }
    }
    EXPECT_EQ(3, triggers);
}

TEST(CameraFallback, ZelleOhneKameraIstNieZielZaehlerBeginntNeu) {
    // Beide Helden in Zellen ohne Kamera: kein Ziel, der Zaehler laeuft alle 60 Frames neu an, kein Sprung.
    const CameraFallbackSlot ohneKamera[2] = {{true, CameraCell{0, 5}, false}, {true, CameraCell{3, 5}, false}};
    s32 counter = 0;
    for (int frame = 1; frame <= 3 * kCameraFallbackFrames; ++frame)
    {
        const CameraFallbackResult r = StepCameraFallback(ohneKamera, 2, CameraCell{1, 2}, false, counter);
        ASSERT_EQ(-1, r.mTargetSlot) << "Frame " << frame;
        counter = r.mCounter;
        ASSERT_EQ(frame % kCameraFallbackFrames, counter) << "Frame " << frame;
    }
}

TEST(CameraFallback, ZaehlerUeberDerGrenzeLoestSofortAusUndBeginntBeiNull) {
    const CameraFallbackSlot draussen[2] = {{true, CameraCell{1, 0}, true}, {true, CameraCell{2, 0}, true}};
    for (const s32 stale : {kCameraFallbackFrames, kCameraFallbackFrames + 1, 1000})
    {
        const CameraFallbackResult r = StepCameraFallback(draussen, 2, CameraCell{1, 2}, false, stale);
        EXPECT_EQ(0, r.mTargetSlot) << stale;
        EXPECT_EQ(0, r.mCounter) << stale;
    }
}

TEST(CameraFallback, ZaehlerVerfaelltNachEinerLuecke) {
    // Ruft niemand den Rueckfall (Eigner gestrandet, niemand aktiv), darf kein alter Stand spaeter sofort ausloesen.
    EXPECT_EQ(59, CameraFallbackCounterAfterGap(59, 100, 101));
    EXPECT_EQ(0, CameraFallbackCounterAfterGap(59, 100, 102));
    EXPECT_EQ(0, CameraFallbackCounterAfterGap(59, 100, 100));
    EXPECT_EQ(0, CameraFallbackCounterAfterGap(59, 0xFFFFFFFFu, 5));
    EXPECT_EQ(12, CameraFallbackCounterAfterGap(12, 0xFFFFFFFFu, 0)); // Ueberlauf von gnFrameCount
}

TEST(CameraCell, RastergroesseNullGibtKeineZelle) {
    // Kaputte Pfaddaten (Raster 0) teilen nicht durch null und liegen in keiner Kamerazelle.
    const CameraCell c = CameraCellOf(100, 100, 0, 0);
    EXPECT_EQ(kNoCameraCell, c.mX);
    EXPECT_EQ(kNoCameraCell, c.mY);
    EXPECT_EQ(kNoCameraCell, CameraCellFloorDiv(-5, -1));
    EXPECT_FALSE(HeroMayStepCamera(true, c, CameraCell{0, 0}));
    EXPECT_FALSE(HeroMayUseStone(true, c, CameraCell{0, 0}));
}

TEST(NetplayArgs, BotMenuLoad) {
    EXPECT_FALSE(ParseOk("-host=7777").botMenuLoad);
    EXPECT_TRUE(ParseOk("-host=7777 -netbot_menu_load").botMenuLoad);
    EXPECT_EQ("Netzwerk-Schalter ohne -host= oder -join=.", ParseErr("-netbot_menu_load"));
}

TEST(RespawnPlan, KameraFolgtNurDemNeustartAusDemSchnappschuss) {
    EXPECT_TRUE(CameraFollowsRespawn(RespawnPlan::eReload, true));
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eReload, false)); // LoadFromMemory setzt die Kamera selbst
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eJoinPartner, false));
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eJoinPartner, true));
    EXPECT_FALSE(CameraFollowsRespawn(RespawnPlan::eWait, true));
}

TEST(ActiveCells, GleicheZelleNurEinmal) { ActiveCells c{}; c.Add({1,0}); c.Add({1,0}); EXPECT_EQ(1u, c.mCount); }
TEST(ActiveCells, KeineZelleWirdIgnoriert) { ActiveCells c{}; c.Add({kNoCameraCell,0}); EXPECT_EQ(0u, c.mCount); }
TEST(ActiveCells, BesessenerKoerperHaeltZweiteZelle) { ActiveCells c{}; c.Add({1,0}); c.Add({2,0}); EXPECT_TRUE(c.Contains({1,0})); EXPECT_TRUE(c.Contains({2,0})); }
TEST(ActiveCells, BesetzteZelleBleibtBeimWechselDesAnderen) {
    ActiveCells a{}, b{}; a.Add({1,0}); a.Add({2,0}); b.Add({3,0}); b.Add({2,0});
    const CellDiff d = DiffCells(a, b);
    EXPECT_EQ(1u, d.mLoad.mCount); EXPECT_TRUE(d.mLoad.Contains({3,0}));
    EXPECT_EQ(1u, d.mUnload.mCount); EXPECT_TRUE(d.mUnload.Contains({1,0}));
}
TEST(ActiveCells, EinerVerlaesstDieGemeinsameZelle) {
    ActiveCells a{}, b{}; a.Add({1,0}); b.Add({1,0}); b.Add({2,0});
    EXPECT_EQ(0u, DiffCells(a, b).mUnload.mCount);
}
TEST(ActiveCells, UeberlaufWirdIgnoriert) {
    ActiveCells c{};
    for (s32 i = 0; i <= static_cast<s32>(kMaxActiveCells); i++) { c.Add({i,0}); }
    EXPECT_EQ(kMaxActiveCells, c.mCount);
    EXPECT_FALSE(c.Contains({static_cast<s32>(kMaxActiveCells),0}));
}
TEST(ActiveCells, KamerazelleUeberlebtUeberlauf) {
    const CameraCell slots[kMaxActiveCells + 1] = {{1,0},{2,0},{3,0},{4,0},{5,0},{6,0}};
    const ActiveCells c = ActiveCellsWithCamera({9,9}, slots, kMaxActiveCells + 1);
    EXPECT_EQ(kMaxActiveCells, c.mCount);
    EXPECT_TRUE(SameCameraCell(CameraCell{9,9}, c.mCells[0]));
    EXPECT_TRUE(SameCameraCell(CameraCell{1,0}, c.mCells[1])); // Slot-Reihenfolge bleibt
    EXPECT_FALSE(c.Contains({5,0}));
}
TEST(ActiveCells, KamerazelleNurEinmal) {
    const CameraCell slots[2] = {{2,0},{9,9}};
    const ActiveCells c = ActiveCellsWithCamera({9,9}, slots, 2);
    EXPECT_EQ(2u, c.mCount);
    EXPECT_TRUE(SameCameraCell(CameraCell{2,0}, c.mCells[1]));
}

TEST(ObjectCell, ObjektMitPositionZaehltNachPosition) {
    EXPECT_TRUE(SameCameraCell(ObjectCell(true, CameraCell{2, 1}, CameraCell{0, 0}), CameraCell{2, 1})); // gewandert
    EXPECT_TRUE(SameCameraCell(ObjectCell(true, CameraCell{2, 1}, CameraCell{kNoCameraCell, 0}), CameraCell{2, 1}));
}
TEST(ObjectCell, ObjektOhnePositionZaehltNachBauzelle) {
    EXPECT_TRUE(SameCameraCell(ObjectCell(false, CameraCell{2, 1}, CameraCell{3, 4}), CameraCell{3, 4}));
}
TEST(ObjectCell, OhnePositionUndBauzelleKeineZelle) {
    const CameraCell c = ObjectCell(false, CameraCell{0, 0}, CameraCell{kNoCameraCell, 0});
    EXPECT_EQ(kNoCameraCell, c.mX);
    EXPECT_EQ(0, c.mY);
}
TEST(ObjectCell, BauzelleGepacktUndEntpackt) {
    static_assert(PackHomeCell(3, 2, 7) == 17, "x + y * max_cams_x");
    EXPECT_TRUE(SameCameraCell(UnpackHomeCell(PackHomeCell(3, 2, 7), 7), CameraCell{3, 2}));
    EXPECT_TRUE(SameCameraCell(UnpackHomeCell(PackHomeCell(0, 0, 7), 7), CameraCell{0, 0}));
    EXPECT_EQ(kNoCameraCell, UnpackHomeCell(kNoHomeCell, 7).mX);
    EXPECT_EQ(kNoCameraCell, UnpackHomeCell(5, 0).mX); // keine Pfaddaten
}

namespace {
ActiveCells ZweiZellen()
{
    ActiveCells cells;
    cells.Add(CameraCell{3, 0}); // Kamerazelle nach dem Wechsel
    cells.Add(CameraCell{1, 0}); // Zelle des anderen Abe
    return cells;
}
}

TEST(ObjectCell, BleibtWennSeineZelleAktivBleibt) {
    EXPECT_TRUE(KeepsOnScreenChange(true, CameraCell{1, 0}, ZweiZellen()));
    EXPECT_TRUE(KeepsOnScreenChange(true, CameraCell{3, 0}, ZweiZellen()));
}
TEST(ObjectCell, VerlasseneZelleBekommtBildwechsel) {
    EXPECT_FALSE(KeepsOnScreenChange(true, CameraCell{2, 0}, ZweiZellen()));
}
TEST(ObjectCell, OhneZelleBekommtBildwechsel) {
    EXPECT_FALSE(KeepsOnScreenChange(true, CameraCell{kNoCameraCell, 0}, ZweiZellen()));
    EXPECT_FALSE(KeepsOnScreenChange(true, CameraCell{1, kNoCameraCell}, ZweiZellen()));
}
TEST(ObjectCell, PfadwechselBekommtImmerBildwechsel) {
    EXPECT_FALSE(KeepsOnScreenChange(false, CameraCell{1, 0}, ZweiZellen()));
    EXPECT_FALSE(KeepsOnScreenChange(false, CameraCell{3, 0}, ZweiZellen()));
}

namespace {
bool SameEdges(ClipEdges a, s32 l, s32 t, s32 r, s32 b)
{
    return a.mLeft == l && a.mTop == t && a.mRight == r && a.mBottom == b;
}
}

TEST(ClipRect, ImBildBleibtUnveraendert) {
    EXPECT_TRUE(SameEdges(ClampClipToScreen(ClipEdges{100, 20, 300, 200}, 640, 240), 100, 20, 300, 200));
    EXPECT_TRUE(SameEdges(ClampClipToScreen(ClipEdges{0, 0, 640, 240}, 640, 240), 0, 0, 640, 240));
}
TEST(ClipRect, TeilweiseAusserhalbWirdBeschnitten) {
    // Rechteck ragt links/oben bzw. rechts ueber den Bildrand
    EXPECT_TRUE(SameEdges(ClampClipToScreen(ClipEdges{-300, -50, 200, 300}, 640, 240), 0, 0, 200, 240));
    EXPECT_TRUE(SameEdges(ClampClipToScreen(ClipEdges{500, 0, 1400, 240}, 640, 240), 500, 0, 640, 240));
}
TEST(ClipRect, GanzAusserhalbWirdNieLeerOderNegativ) {
    // rechts ausserhalb (portalX > 640, w = 640): x > w
    const ClipEdges rechts = ClampClipToScreen(ClipEdges{1100, 0, 640, 240}, 640, 240);
    EXPECT_TRUE(SameEdges(rechts, 639, 0, 640, 240));
    // links ausserhalb (x = 0, w = portalX < 0)
    const ClipEdges links = ClampClipToScreen(ClipEdges{0, 0, -400, 240}, 640, 240);
    EXPECT_TRUE(SameEdges(links, 0, 0, 1, 240));
    // ueber dem Bild
    const ClipEdges oben = ClampClipToScreen(ClipEdges{0, -500, 640, -260}, 640, 240);
    EXPECT_TRUE(SameEdges(oben, 0, 0, 640, 1));
    for (const ClipEdges& e : {rechts, links, oben})
    {
        EXPECT_GT(e.mRight - e.mLeft, 0);
        EXPECT_GT(e.mBottom - e.mTop, 0);
    }
}

TEST(ViewSlot, FreiFolgtDemLokalenSpieler) {
    EXPECT_EQ(1u, ViewSlot(true, 1, 0));
    EXPECT_EQ(0u, ViewSlot(true, 0, 1));
}
TEST(ViewSlot, OhneFreiFolgtDemKameraeigner) {
    EXPECT_EQ(0u, ViewSlot(false, 1, 0));
    EXPECT_EQ(1u, ViewSlot(false, 0, 1));
}
TEST(ViewSlot, ZelleDesKoerpersWennBereit) {
    const CameraCell c = ChooseViewCell(true, CameraCell{3, 1}, true, CameraCell{2, 1}, CameraCell{1, 1});
    EXPECT_TRUE(SameCameraCell(c, CameraCell{3, 1}));
}
TEST(ViewSlot, NichtBereitBleibtBeimBisherigenBild) {
    // Der Koerper hat die Zelle gerade erst betreten; sie ist noch nicht geladen.
    const CameraCell c = ChooseViewCell(false, CameraCell{3, 1}, true, CameraCell{2, 1}, CameraCell{1, 1});
    EXPECT_TRUE(SameCameraCell(c, CameraCell{2, 1}));
}
TEST(ViewSlot, SonstSimulationskamera) {
    const CameraCell c = ChooseViewCell(false, CameraCell{3, 1}, false, CameraCell{2, 1}, CameraCell{1, 1});
    EXPECT_TRUE(SameCameraCell(c, CameraCell{1, 1}));
}

// COOP: Task 8 - "im Bild?" relativ zur Kamera einer Zelle (Map::Rect_Location_Relative_To_Active_Camera_4448C0)
TEST(CellCamera, MitteDerZelleIstImBild) {
    // Zelle 1/0 bei Raster 1024x480: Ursprung 1464/240, schmal +-184/120.
    EXPECT_EQ(CellCameraPos::eCurrent, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464, 240, false));
}
TEST(CellCamera, RandWieOriginal) {
    // x > Ursprung + 184 ist rechts, x == Ursprung + 184 noch im Bild; breit (+234) reicht weiter.
    EXPECT_EQ(CellCameraPos::eCurrent, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464 + 184, 240, false));
    EXPECT_EQ(CellCameraPos::eRight, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464 + 185, 240, false));
    EXPECT_EQ(CellCameraPos::eCurrent, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464 + 230, 240, true));
    EXPECT_EQ(CellCameraPos::eLeft, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464 - 185, 240, false));
    EXPECT_EQ(CellCameraPos::eBottom, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464, 240 + 121, false));
    EXPECT_EQ(CellCameraPos::eTop, PointRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1464, 240 - 121, false));
}
TEST(CellCamera, NachbarzelleIstNichtImBild) {
    EXPECT_EQ(CellCameraPos::eRight, PointRelativeToCellCamera(CameraCell{0, 0}, 1024, 480, 1464, 240, false));
    EXPECT_EQ(CellCameraPos::eLeft, PointRelativeToCellCamera(CameraCell{2, 0}, 1024, 480, 1464, 240, false));
}
TEST(CellCamera, RechteckWieOriginal) {
    // Rechteck ragt von links ins Bild: w >= Ursprung - 184 genuegt.
    EXPECT_EQ(CellCameraPos::eCurrent, RectRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1000, 200, 1464 - 184, 260, false));
    EXPECT_EQ(CellCameraPos::eLeft, RectRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 1000, 200, 1464 - 185, 260, false));
}

// COOP: Task 8 - wen ein Gegner sieht: zuerst wer in seiner Zelle steht, sonst der naechste
TEST(SightSlot, ZuerstDieEigeneZelle) {
    const SightCandidate c[2] = {{true, true, CameraCell{1, 0}, 1100, 240}, {true, true, CameraCell{2, 0}, 2500, 240}};
    // Slot 0 ist naeher (Abstand 300 gegen 1100), steht aber in der Nachbarzelle.
    EXPECT_EQ(1, SelectSightSlot(c, 2, CameraCell{2, 0}, 1400, 240));
}
TEST(SightSlot, SonstDerNaechste) {
    const SightCandidate c[2] = {{true, true, CameraCell{1, 0}, 1100, 240}, {true, true, CameraCell{3, 0}, 3500, 240}};
    EXPECT_EQ(0, SelectSightSlot(c, 2, CameraCell{2, 0}, 2100, 240));
}
TEST(SightSlot, BeideInDerZelleDerNaechsteGleichstandKleinererSlot) {
    const SightCandidate c[2] = {{true, true, CameraCell{2, 0}, 2000, 240}, {true, true, CameraCell{2, 0}, 2200, 240}};
    EXPECT_EQ(1, SelectSightSlot(c, 2, CameraCell{2, 0}, 2150, 240));
    EXPECT_EQ(0, SelectSightSlot(c, 2, CameraCell{2, 0}, 2100, 240));
}
TEST(SightSlot, LebenderInDerZelleVorToten) {
    const SightCandidate c[2] = {{true, false, CameraCell{2, 0}, 2100, 240}, {true, true, CameraCell{2, 0}, 2600, 240}};
    EXPECT_EQ(1, SelectSightSlot(c, 2, CameraCell{2, 0}, 2100, 240));
}
TEST(SightSlot, ToterInDerZelleVorLebendemWoanders) {
    // Der Gegner hat Abe 2 in seiner Zelle erschossen; er sieht den Toten, nicht Abe 1 eine Zelle weiter.
    const SightCandidate c[2] = {{true, true, CameraCell{1, 0}, 1500, 240}, {true, false, CameraCell{2, 0}, 2600, 240}};
    EXPECT_EQ(1, SelectSightSlot(c, 2, CameraCell{2, 0}, 2100, 240));
}
TEST(SightSlot, ChantZelleMitFreiemSligBesessenerNebenanNichtImBild) {
    // Review I1: Abe 1 chantet in Zelle 1 (die Zelle bleibt aktiv), sein besessener Slig steht in Zelle 2. Der freie
    // Slig in Zelle 1 bekommt in Stufe 3 den Besessenen als Kontext, sieht ihn aber nicht: dessen Rechteck liegt
    // nicht im Bild der Zelle 1 (CoopSeesTarget prueft genau das).
    const SightCandidate c[1] = {{true, true, CameraCell{2, 0}, 2300, 240}};
    EXPECT_EQ(0, SelectSightSlot(c, 1, CameraCell{1, 0}, 1700, 240));
    EXPECT_EQ(CellCameraPos::eRight, RectRelativeToCellCamera(CameraCell{1, 0}, 1024, 480, 2280, 200, 2320, 260, false));
}
TEST(SightSlot, NiemandDaKeinSlot) {
    const SightCandidate c[2] = {{false, false, CameraCell{2, 0}, 2100, 240}, {true, false, CameraCell{0, 0}, 100, 240}};
    EXPECT_EQ(-1, SelectSightSlot(c, 2, CameraCell{2, 0}, 2100, 240));
}

// COOP: Abfrage beim Abschnittswechsel (Task 10). at: Abe 1 am Ausgang, Abe 2 am anderen Ausgang, lebend,
// nicht besetzt, keine Taste gedrueckt, in der Sitzung.
static const PromptInput at = {true, false, true, false, false, false, true};
TEST(Prompt, ErstFragen) { PromptState s; auto in = at; in.yesPressed = true; EXPECT_EQ(PromptAction::eAsk, StepPrompt(s, in)); }
TEST(Prompt, JaReist) { PromptState s; StepPrompt(s, at); auto in = at; in.yesPressed = true; EXPECT_EQ(PromptAction::eTravel, StepPrompt(s, in)); }
TEST(Prompt, NeinSperrtBisZumVerlassen) { PromptState s; StepPrompt(s, at); auto in = at; in.noPressed = true;
    EXPECT_EQ(PromptAction::eDeclined, StepPrompt(s, in)); EXPECT_EQ(PromptAction::eNone, StepPrompt(s, at));
    auto weg = at; weg.requesterAtExit = false; StepPrompt(s, weg); EXPECT_EQ(PromptAction::eAsk, StepPrompt(s, at)); }
TEST(Prompt, TotWaehrendDerFrage) { PromptState s; StepPrompt(s, at); auto in = at; in.otherAlive = false; EXPECT_EQ(PromptAction::eTravel, StepPrompt(s, in)); EXPECT_FALSE(s.mOpen); }
TEST(Prompt, SitzungWegWaehrendDerFrage) { PromptState s; StepPrompt(s, at); auto in = at; in.inSession = false; EXPECT_EQ(PromptAction::eTravel, StepPrompt(s, in)); EXPECT_FALSE(s.mOpen); }
TEST(Prompt, BesetztKannNichtAnnehmen) { PromptState s; StepPrompt(s, at); auto in = at; in.otherBusy = true; in.yesPressed = true; EXPECT_EQ(PromptAction::eNone, StepPrompt(s, in)); EXPECT_TRUE(s.mOpen); }
TEST(Prompt, BeideDaOhneFrage) { PromptState s; auto in = at; in.otherAtSameExit = true; EXPECT_EQ(PromptAction::eTravel, StepPrompt(s, in)); }

// COOP: Abfrage im Spiel fuer zwei Slots (Task 11).
static TravelExit Door(s16 path, s16 srcX) { TravelExit e; e.mKind = TravelExitKind::eDoor; e.mLevel = 1; e.mPath = path; e.mCamera = 1; e.mSrcX = srcX; e.mSrcY = 100; return e; }
static TravelExit Portal() { TravelExit e; e.mKind = TravelExitKind::ePortal; e.mLevel = 2; e.mPath = 1; e.mCamera = 3; return e; }
static TravelSlotIn Slot(TravelExit exit) { TravelSlotIn s{}; s.mExit = exit; s.mAlive = true; return s; }

TEST(TravelPrompts, AntwortBitsSindFrei) {
    EXPECT_EQ(0u, (kCoopYes | kCoopNo) & ((1u << 25) - 1)); // Bits 0..24: Spiel-, Menue- und Sprachtasten
    EXPECT_EQ(0u, (kCoopYes | kCoopNo) & 0xF0000000u);      // Bild auf/ab, Entf, Konfigurieren
    EXPECT_NE(kCoopYes, kCoopNo);
}
TEST(TravelPrompts, ZweiAusgaengeKeinStillstand) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(Door(17, 900))};
    StepTravelPrompts(st, in, true, out);
    EXPECT_EQ(PromptAction::eAsk, out[0].mAction); EXPECT_EQ(PromptAction::eAsk, out[1].mAction);
    EXPECT_TRUE(TravelPromptAsks(st, 0)); EXPECT_TRUE(TravelPromptAsks(st, 1));
    in[1].mYes = true; // Slot 1 wartet selbst an einem Ausgang und sagt trotzdem Ja zu Slot 0
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[0].mGrant); EXPECT_FALSE(out[1].mGrant);
    EXPECT_FALSE(st[1].mPrompt.mOpen); // die Abfrage von Slot 1 ist vergessen, er wird mitgenommen
}
TEST(TravelPrompts, ZweiAusgaengeSlotEinsReistVergisstSlotNull) {
    // Abschluss-Review A-M1: dieselbe Regel in die andere Richtung - Slot 1 reist, die Abfrage von Slot 0 ist vergessen.
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(Door(17, 900))};
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(TravelPromptAsks(st, 0)); EXPECT_TRUE(TravelPromptAsks(st, 1));
    in[0].mYes = true; // Slot 0 wartet selbst an einem Ausgang und sagt Ja zu Slot 1
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[1].mGrant); EXPECT_FALSE(out[0].mGrant);
    EXPECT_FALSE(st[0].mPrompt.mOpen); // die Abfrage von Slot 0 ist vergessen, er wird mitgenommen
    EXPECT_EQ(PromptAction::eNone, out[0].mAction);
    EXPECT_FALSE(out[0].mBackOut);
    EXPECT_FALSE(TravelPromptAsks(st, 1)); // ein Nein von Slot 1 waehrend seiner Reise beantwortet nichts mehr
}
TEST(TravelPrompts, BeideJaGleichzeitigReistNurEiner) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(Door(17, 900))};
    StepTravelPrompts(st, in, true, out);
    in[0].mYes = true; in[1].mYes = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[0].mGrant); EXPECT_FALSE(out[1].mGrant);
}
TEST(TravelPrompts, BeideAmSelbenAusgangReistNurDerErste) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    const TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(Door(16, 100))};
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[0].mGrant); EXPECT_FALSE(out[1].mGrant);
}
TEST(TravelPrompts, AblehnungHoltAusDerTuer) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(TravelExit{})};
    StepTravelPrompts(st, in, true, out);
    in[1].mNo = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_EQ(PromptAction::eDeclined, out[0].mAction); EXPECT_TRUE(out[0].mBackOut);
    in[1].mNo = false;
    StepTravelPrompts(st, in, true, out); // noch in der Tuer: nicht neu fragen
    EXPECT_EQ(PromptAction::eNone, out[0].mAction);
}
TEST(TravelPrompts, EigenesNeinHoltAusDerTuerAuchWennDerAndereBesetztIst) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(TravelExit{})};
    in[1].mBusy = true;
    StepTravelPrompts(st, in, true, out);
    in[1].mYes = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_FALSE(out[0].mGrant); // besetzt: Ja wirkt nicht
    in[1].mYes = false; in[0].mNo = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[0].mBackOut); EXPECT_FALSE(st[0].mPrompt.mOpen);
}
TEST(TravelPrompts, EigenesNeinBeantwortetZuerstDieFrageDesAnderen) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(Door(17, 900))};
    StepTravelPrompts(st, in, true, out);
    in[1].mNo = true; // Slot 1 wartet in einer Tuer und wird von Slot 0 gefragt: sein Nein lehnt ab
    StepTravelPrompts(st, in, true, out);
    EXPECT_EQ(PromptAction::eDeclined, out[0].mAction);
    EXPECT_FALSE(out[1].mBackOut);
}
TEST(TravelPrompts, AmRandKeinHerauskommen) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelExit edge; edge.mKind = TravelExitKind::eEdge; edge.mPath = 16;
    TravelSlotIn in[2] = {Slot(edge), Slot(TravelExit{})};
    StepTravelPrompts(st, in, true, out);
    in[1].mNo = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_EQ(PromptAction::eDeclined, out[0].mAction); EXPECT_FALSE(out[0].mBackOut);
}
TEST(TravelPrompts, PortalFragtNachPauseErneut) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Portal()), Slot(TravelExit{})};
    StepTravelPrompts(st, in, true, out);
    in[1].mNo = true;
    StepTravelPrompts(st, in, true, out);
    EXPECT_EQ(PromptAction::eDeclined, out[0].mAction); EXPECT_FALSE(out[0].mBackOut);
    in[1].mNo = false;
    u32 asks = 0;
    for (u32 i = 0; i < kReaskFrames; i++) { StepTravelPrompts(st, in, true, out); asks += out[0].mAction == PromptAction::eAsk ? 1u : 0u; }
    EXPECT_EQ(1u, asks);
}
TEST(TravelPrompts, TotOderOhneSitzungReistSofort) {
    TravelSlotState st[2]; TravelSlotOut out[2];
    TravelSlotIn in[2] = {Slot(Door(16, 100)), Slot(TravelExit{})};
    in[1].mAlive = false;
    StepTravelPrompts(st, in, true, out);
    EXPECT_TRUE(out[0].mGrant);
}
TEST(TravelPrompts, BotAntwortetNach60Takten) {
    EXPECT_EQ(0u, BotAnswerBits(59, 1));
    EXPECT_EQ(kCoopYes, BotAnswerBits(60, 1));
    EXPECT_EQ(0u, BotAnswerBits(61, 1)); // eine Flanke, dann loslassen
    EXPECT_EQ(kCoopNo, BotAnswerBits(120, 2));
    EXPECT_EQ(0u, BotAnswerBits(60, 0));
}
TEST(NetplayArgs, BotAnswer) {
    EXPECT_EQ(0, ParseOk("-host=7777").botAnswer);
    EXPECT_EQ(1, ParseOk("-host=7777 -netbot_answer=yes").botAnswer);
    EXPECT_EQ(2, ParseOk("-join=127.0.0.1:7777 -code=ABCDEFGH -netbot_answer=no").botAnswer);
    EXPECT_EQ("netbot_answer erwartet yes oder no.", ParseErr("-host=7777 -netbot_answer=ja"));
    EXPECT_EQ("Netzwerk-Schalter ohne -host= oder -join=.", ParseErr("-netbot_answer=yes"));
}

static std::vector<u8> BeispielSpielstand()
{
    std::vector<u8> data(Netplay::kSaveSize);
    for (size_t i = 0; i < data.size(); ++i)
    {
        data[i] = static_cast<u8>(i * 7 + i / 251);
    }
    return data;
}

TEST(SaveTransfer, TeileErgebenWiederDenSpielstand) {
    const auto data = BeispielSpielstand();
    Netplay::SaveAssembler a;
    for (const auto& chunk : Netplay::SplitSave(data.data(), data.size()))
    {
        EXPECT_FALSE(a.Complete());
        // Ueber die Leitung: passt in ein Paket und kommt unveraendert an.
        const auto bytes = Netplay::Encode(chunk);
        EXPECT_LE(bytes.size(), 256u);
        Netplay::Message m;
        ASSERT_TRUE(Netplay::Decode(bytes.data(), bytes.size(), m));
        ASSERT_TRUE(a.Add(std::get<Netplay::SaveChunk>(m)));
    }
    ASSERT_TRUE(a.Complete());
    EXPECT_EQ(data, a.Data());
}

TEST(SaveTransfer, FalscheReihenfolgeUndUeberzaehligeTeileWerdenAbgelehnt) {
    const auto data = BeispielSpielstand();
    const auto chunks = Netplay::SplitSave(data.data(), data.size());
    Netplay::SaveAssembler a;
    EXPECT_FALSE(a.Add(chunks[1])); // Teil 0 fehlt
    for (const auto& c : chunks)
    {
        ASSERT_TRUE(a.Add(c));
    }
    EXPECT_FALSE(a.Add(chunks.back()));
    a.Clear();
    EXPECT_FALSE(a.Complete());
    EXPECT_TRUE(a.Add(chunks[0]));
}

TEST(SaveTransfer, Teil0BeginntVonVorn) {
    const auto data = BeispielSpielstand();
    const auto chunks = Netplay::SplitSave(data.data(), data.size());
    Netplay::SaveAssembler a;
    ASSERT_TRUE(a.Add(chunks[0]));
    ASSERT_TRUE(a.Add(chunks[1]));
    for (const auto& c : chunks) // neuer Versuch nach abgebrochener Uebertragung
    {
        ASSERT_TRUE(a.Add(c));
    }
    EXPECT_EQ(data, a.Data());
}
