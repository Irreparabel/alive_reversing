#include <gmock/gmock.h>

#include <cstring>
#include <type_traits>

#include "Netplay/CameraOwner.hpp"
#include "Netplay/CellLeash.hpp"
#include "Netplay/CoopPlayers.hpp"
#include "Netplay/ElumSurvival.hpp"
#include "Netplay/EventSlots.hpp"
#include "Netplay/ExclusiveLock.hpp"
#include "Netplay/FirstMatchingHero.hpp"
#include "Netplay/HeroAlive.hpp"
#include "Netplay/HeroSnapshot.hpp"
#include "Netplay/InputSourceCache.hpp"
#include "Netplay/MudokonOwner.hpp"
#include "Netplay/NearestHero.hpp"
#include "Netplay/PullAlong.hpp"
#include "Netplay/RespawnPlan.hpp"
#include "Netplay/ScopedPlayerContext.hpp"
#include "Netplay/ScopedSlotValue.hpp"
#include "Netplay/ScreenChangeFollow.hpp"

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
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(false, false, false, false));
}

TEST(RespawnPlan, LebenderPartnerHeisstNebenIhmWiederKommen) {
    // Genau der Fehler: der Neustart lud die Karte neu und liess den lebenden Abe ausserhalb des Bildes zurueck.
    EXPECT_EQ(RespawnPlan::eJoinPartner, DecideRespawn(true, false, false, true));
}

TEST(RespawnPlan, ToterPartnerNeustart) {
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, false, false, false));
}

TEST(RespawnPlan, BeideTotErsterLaedtDerZweiteWartetAufIhn) {
    // Partner steht noch im Respawn, hat aber den Neustart noch nicht ausgefuehrt: dieser Held ist der erste.
    EXPECT_EQ(RespawnPlan::eReload, DecideRespawn(true, true, false, false));
    // Partner hat den Neustart ausgefuehrt und ist mitten im Respawn: nicht ein zweites Mal laden, warten.
    EXPECT_EQ(RespawnPlan::eWait, DecideRespawn(true, true, true, true));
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
