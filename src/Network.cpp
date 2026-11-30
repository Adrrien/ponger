#include "Network.hpp"
#include <iostream>

Network::~Network()
{
    socket.disconnect();
}

bool Network::host()
{
    sf::TcpListener listener;
    if (listener.listen(port) != sf::Socket::Status::Done)
    {
        std::cout << "Impossible d'ecouter sur le port " << port << "\n";
        return false;
    }

    std::cout << "En attente d'un joueur sur le port " << port << "...\n";
    if (listener.accept(socket) != sf::Socket::Status::Done)
    {
        std::cout << "Connexion echouee\n";
        return false;
    }

    socket.setBlocking(false); // on ne bloque plus la boucle de jeu
    connected = true;
    std::cout << "Joueur connecte !\n";
    return true;
}

bool Network::join(const std::string& ip)
{
    auto addresses = sf::Dns::resolve(ip);
    if (!addresses || addresses->empty())
    {
        std::cout << "Adresse invalide : " << ip << "\n";
        return false;
    }

    if (socket.connect((*addresses)[0], port) != sf::Socket::Status::Done)
    {
        std::cout << "Impossible de se connecter a " << ip << ":" << port << "\n";
        return false;
    }

    socket.setBlocking(false);
    connected = true;
    std::cout << "Connecte a l'hote !\n";
    return true;
}

bool Network::isConnected() const
{
    return connected;
}

void Network::sendPosition(sf::Vector2f position)
{
    if (!connected)
        return;

    sf::Packet packet;
    packet << position.x << position.y;
    if (socket.send(packet) == sf::Socket::Status::Disconnected)
        connected = false;
}

bool Network::receivePosition(sf::Vector2f& position)
{
    if (!connected)
        return false;

    bool received = false;
    sf::Packet packet;
    sf::Socket::Status status;

    // On lit tous les messages en attente et on garde le dernier.
    while ((status = socket.receive(packet)) == sf::Socket::Status::Done)
    {
        packet >> position.x >> position.y;
        packet.clear();
        received = true;
    }

    if (status == sf::Socket::Status::Disconnected)
        connected = false;

    return received;
}
