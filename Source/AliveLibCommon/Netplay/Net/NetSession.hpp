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
    static std::unique_ptr<NetSession> Host(u16 port, const Hello& local, const char* bindAddr = nullptr);

    // Verbindet zum Host. Ohne Welcome oder Reject nach connectTimeoutMs ist die
    // Sitzung Closed mit "Keine Verbindung zu <host>:<port>.". Liefert nie nullptr.
    static std::unique_ptr<NetSession> Join(const std::string& host, u16 port, const Hello& local, u32 connectTimeoutMs = 5000);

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

    // Nur im Zustand Connected; sonst verworfen. Ein InputMsg bekommt hier die
    // aktuelle Sitzungsnummer; der Host beginnt mit jedem gesendeten
    // StartSession eine neue Sitzung.
    void Send(const Message& m);

    // Nicht blockierend. Liefert Nachrichten auch nach Closed noch aus, bis die
    // Warteschlange leer ist. Hello, Welcome und Reject erledigt der Thread selbst.
    // Ein InputMsg einer anderen Sitzung wird verworfen; der Gast beginnt die neue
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
