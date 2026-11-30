#pragma once
#include <SFML/Network.hpp>
#include <SFML/System/Vector2.hpp>
#include <string>

// Connexion simple entre deux joueurs (TCP).
// - Un joueur fait "host" : il attend la connexion.
// - L'autre fait "join <ip>" : il se connecte à l'hôte.
// Ensuite, le joueur dont c'est le tour envoie la position de sa balle à chaque image.
class Network
{
public:
    static constexpr unsigned short port = 5000;

    ~Network();

    bool host();                        // attend un joueur (bloquant)
    bool join(const std::string& ip);   // se connecte à l'hôte
    bool isConnected() const;

    // stopped = true quand la balle lancée s'est arrêtée (fin du lancer).
    // hitCup = numéro du verre touché, ou -1 si aucun.
    void sendBall(sf::Vector2f position, bool stopped, int hitCup);
    // Renvoie true si une nouvelle position de la balle adverse est arrivée.
    bool receiveBall(sf::Vector2f& position, bool& stopped, int& hitCup);

private:
    sf::TcpSocket socket;
    bool connected = false;
};
