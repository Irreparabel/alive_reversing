#pragma once

// COOP: Kontextwaechter pro Held (Spec 5.3). Schaltet den einwertigen Heldenzeiger
// und den Pad-Index fuer die Dauer eines Gueltigkeitsbereichs um und stellt beim
// Verlassen die Ausgangswerte wieder her. Header-only und engine-frei.
template <class THero, class TIndex>
class ScopedPlayerContext final
{
public:
    ScopedPlayerContext(THero& heroSlot, TIndex& indexSlot, THero hero, TIndex index)
        : mHeroSlot(heroSlot)
        , mIndexSlot(indexSlot)
        , mOldHero(heroSlot)
        , mOldIndex(indexSlot)
    {
        mHeroSlot = hero;
        mIndexSlot = index;
    }

    ~ScopedPlayerContext()
    {
        mHeroSlot = mOldHero;
        mIndexSlot = mOldIndex;
    }

    ScopedPlayerContext(const ScopedPlayerContext&) = delete;
    ScopedPlayerContext(ScopedPlayerContext&&) = delete;
    ScopedPlayerContext& operator=(const ScopedPlayerContext&) = delete;
    ScopedPlayerContext& operator=(ScopedPlayerContext&&) = delete;

private:
    THero& mHeroSlot;
    TIndex& mIndexSlot;
    THero mOldHero;
    TIndex mOldIndex;
};
