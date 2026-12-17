#pragma once

#include <array>
#include <cstddef>
#include <string>

#include "../../Types.hpp"
#include "../Protocol.hpp"

// COOP: Sitzungscode des Netzwerk-Coops. Der Host erzeugt je Lauf einen Code,
// der Gast beweist mit HMAC-SHA256(Code, Nonce), dass er ihn kennt; der Code
// selbst geht nie ueber die Leitung.
//
// Kryptografie und Zufall kommen auf Windows aus BCrypt (BCryptGenRandom,
// HMAC-SHA256 ueber BCryptCreateHash). Auf anderen Systemen liest OsRandom
// /dev/urandom, und HMAC-SHA256 rechnet Sha256Portable.hpp.
namespace Netplay {

using Mac = std::array<u8, kMacSize>;

constexpr size_t kSessionCodeLength = 8;

// Ohne verwechselbare Zeichen (0/O, 1/I): 32 Zeichen, also 5 Bit je Stelle, 40 Bit je Code.
constexpr const char* kSessionCodeAlphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";

// Kryptografisch starker Zufall vom Betriebssystem. false, wenn keiner zu haben war.
bool OsRandom(u8* out, size_t len);

// Neuer Code aus kSessionCodeAlphabet; leer, wenn OsRandom scheitert.
std::string MakeSessionCode();

// Fuer die Eingabe des Gastes: Grossbuchstaben; Bindestriche und Leerraum (auch
// Zeilenumbrueche aus kopiertem Text) entfallen.
std::string NormalizeSessionCode(const std::string& code);

// Ob der normalisierte Code die Form eines Sitzungscodes hat (Laenge und Alphabet).
bool IsValidSessionCode(const std::string& code);

// false nur, wenn die Kryptografie des Betriebssystems versagt.
bool HmacSha256(const u8* key, size_t keyLen, const u8* data, size_t dataLen, Mac& out);

// Laufzeit haengt nur von len ab, nicht davon, wo sich a und b unterscheiden.
bool ConstantTimeEqual(const u8* a, const u8* b, size_t len);

} // namespace Netplay
