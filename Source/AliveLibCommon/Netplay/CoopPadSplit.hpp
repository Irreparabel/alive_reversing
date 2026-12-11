#pragma once

// COOP: false, solange kein Held registriert ist (Menue, Ladebildschirme): dann liest Pad 0 Tastatur UND
// Gamepad, sonst waere das Menue mit dem Gamepad nicht bedienbar. Sonst ist Pad 0 die Tastatur und
// Pad 1 das Gamepad. Schreiber: AliveLibAO/Game.cpp (einmal pro Bild), Leser: AliveLibAE/Input.cpp.
// inline, damit beide Bibliotheken dieselbe Variable teilen, ohne dass eine die andere linken muss.
inline bool gCoopSplitPads = false;
