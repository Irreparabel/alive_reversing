#include <gmock/gmock.h>

#include "Netplay/CoopPlayers.hpp"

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
