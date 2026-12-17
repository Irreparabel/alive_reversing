#pragma once

#include <memory>
#include <string>

#include "../../Types.hpp"
#include "../Protocol.hpp"

// COOP: Verbindung zum Mitspieler ueber ENet. Ein eigener Thread bedient das
// Netz, damit die Verbindung auch dann offen bleibt, wenn das Spiel lange
// nicht pollt (FMV, Ladeschleife, verschobenes Fenster).
//
// Alles, was von der Gegenstelle kommt, gilt als nicht vertrauenswuerdig:
// Nachrichten, die nicht dekodieren, die im Zustand nicht erlaubt sind oder
// unerlaubte Feldwerte tragen, beenden die Verbindung mit
// "Ungueltige Daten vom Mitspieler.".
namespace Netplay {

enum class NetState
{
    Connecting,
    Connected,
    Closed
};

class NetSession final
{
public:
    // Bindet an bindAddr (numerische IPv4, nullptr: alle Adressen) und wartet auf einen Gast.
    // Port 0 waehlt einen freien Port, siehe BoundPort(). Liefert nie nullptr;
    // schlaegt das Binden fehl, ist die Sitzung sofort Closed.
    //
    // Handshake: Hello pruefen, Challenge mit Nonce, Auth = HMAC-SHA256(Code, Nonce)
    // pruefen (Konstantzeit), erst dann Welcome. Falscher Code: Reject Code; nach
    // 5 Fehlversuchen Reject Locked, und die Sitzung ist Closed, falls noch kein
    // Gast verbunden ist. Wer den Handshake nicht in 3 s abschliesst, fliegt.
    // Je Absenderadresse nimmt ENet hoechstens 2 Peers an.
    static std::unique_ptr<NetSession> Host(u16 port, const Hello& local, const char* bindAddr = nullptr);

    // Verbindet zum Host und beweist den Sitzungscode (Gross-/Kleinschreibung,
    // Leerraum und Bindestriche egal). Hat der Code die falsche Form oder ist er
    // leer, ist die Sitzung sofort Closed, ohne den Host zu kontaktieren.
    // Ohne Welcome oder Reject nach connectTimeoutMs ist die Sitzung Closed mit "Keine Verbindung zu <host>:<port>.".
    // Liefert nie nullptr.
    static std::unique_ptr<NetSession> Join(const std::string& host, u16 port, const Hello& local, const std::string& code, u32 connectTimeoutMs = 5000);

    // Ohne vorheriges Close wird die Verbindung stumm abgebrochen (enet_peer_reset);
    // die Gegenstelle erkennt das erst am Zeitlimit. Nach Close stellt der
    // Destruktor ausstehende Nachrichten und das Bye noch zu (hoechstens 1 s).
    ~NetSession();

    NetSession(const NetSession&) = delete;
    NetSession& operator=(const NetSession&) = delete;

    NetState State() const;

    // Deutscher Klartext (UTF-8), sobald Closed; leer nach eigenem Close.
    std::string CloseReason() const;

    // Der tatsaechlich gebundene Port des Hosts; 0 beim Gast oder wenn das Binden fehlschlug.
    u16 BoundPort() const;

    // Host: der Sitzungscode dieses Laufs (8 Zeichen aus kSessionCodeAlphabet), fuer
    // Fenstertitel und Log. Leer beim Gast oder wenn der Zufall fehlte.
    const std::string& SessionCode() const;

    // IPv4 der Gegenstelle als Text, fuer die Lobby. Leer, solange kein
    // Mitspieler verbunden war; bleibt nach Closed erhalten.
    std::string PeerAddress() const;

    // Nur im Zustand Connected; sonst verworfen. InputMsg, ChecksumMsg und
    // DesyncMsg bekommen hier die aktuelle Sitzungsnummer; der Host beginnt mit
    // jedem gesendeten StartSession eine neue Sitzung.
    void Send(const Message& m);

    // Nicht blockierend. Liefert Nachrichten auch nach Closed noch aus, bis die
    // Warteschlange leer ist. Hello, Challenge, Auth, Welcome und Reject erledigt der Thread selbst.
    // InputMsg, ChecksumMsg und DesyncMsg einer anderen Sitzung werden verworfen; der Gast beginnt die neue
    // Sitzung mit dem Abholen des StartSession.
    bool Poll(Message& out);

    // Sendet Bye{byeReason} (falls verbunden) und beendet die Sitzung; State() ist danach Closed.
    void Close(u8 byeReason);

    struct Impl;

private:
    explicit NetSession(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> mImpl;
};

} // namespace Netplay
