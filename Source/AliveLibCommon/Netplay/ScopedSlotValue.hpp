#pragma once

// COOP: Kontextwaechter mit Rueckschreiben fuer einen einwertigen Zustand, den der Held in seinem
// eigenen Update nicht nur liest, sondern auch setzt - im AO-Fall sControlledCharacter_50767C.
//
// Unterschied zu ScopedPlayerContext: der stellt beim Verlassen den Ausgangswert wieder her und
// verwirft damit jede Zuweisung aus dem Gueltigkeitsbereich. Fuer den Heldenzeiger ist das richtig
// (niemand setzt sActiveHero_507678 in einem Motion-Handler), fuer den gesteuerten Charakter nicht:
// Motion_150_Chant_42FD50 (Possession) und Motion_136_ElumMountEnd_42E110 (Aufsteigen) schreiben ihn
// mitten im Update des Helden. Ein reiner Wiederherstellungs-Waechter wuerde beides zurueckdrehen.
//
// Deshalb: beim Betreten global = Slotwert, beim Verlassen Slotwert = global (Rueckschreiben) und
// danach der aeussere Wert zurueck. Jeder Slot behaelt so seinen eigenen gesteuerten Charakter,
// und das Global bleibt fuer die ungewaechterten Leser unveraendert.
template <class T>
class ScopedSlotValue final
{
public:
    ScopedSlotValue(T& global, T& slot)
        : mGlobal(global)
        , mSlot(slot)
        , mOld(global)
    {
        mGlobal = mSlot;
    }

    ~ScopedSlotValue()
    {
        mSlot = mGlobal;
        mGlobal = mOld;
    }

    ScopedSlotValue(const ScopedSlotValue&) = delete;
    ScopedSlotValue(ScopedSlotValue&&) = delete;
    ScopedSlotValue& operator=(const ScopedSlotValue&) = delete;
    ScopedSlotValue& operator=(ScopedSlotValue&&) = delete;

private:
    T& mGlobal;
    T& mSlot;
    T mOld;
};
