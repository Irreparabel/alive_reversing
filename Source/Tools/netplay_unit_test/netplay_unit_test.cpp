#include <gmock/gmock.h>

#include "Netplay/CoopPlayers.hpp"
#include "Netplay/ScopedPlayerContext.hpp"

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
