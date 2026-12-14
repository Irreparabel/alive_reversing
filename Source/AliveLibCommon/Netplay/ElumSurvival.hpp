#pragma once

// COOP: Ueberlebt der Elum den Tod eines Helden? Header-only und engine-frei.
// Upstream loescht den Elum in der Todessequenz bzw. setzt ihn ueber kEventDeathReset zurueck, weil danach der
// Spielstand neu geladen wird. Lebt im Coop noch ein Held, faellt dieses Neuladen aus (RespawnPlan::eJoinPartner):
// der Elum muss stehen bleiben, sonst sitzt der Partner auf einem geloeschten Objekt (Absturz 12.12., 01:58).
// activeMask: Bit s = Held in Slot s lebt. riderSlot: Slot des Reiters, -1 wenn niemand reitet.
// Stirbt der Reiter selbst, gilt Upstream: einen reiterlos gewordenen Elum behandelt hier noch nichts.
constexpr bool ElumSurvivesHeroDeath(unsigned int activeMask, int riderSlot)
{
    if (activeMask == 0)
    {
        return false;
    }
    return riderSlot < 0 || (activeMask & (1u << riderSlot)) != 0;
}
