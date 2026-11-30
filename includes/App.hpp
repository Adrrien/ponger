#if !defined(__SFML_GRAPHICS_HPP__)
#define __SFML_GRAPHICS_HPP__
#include <SFML/Graphics.hpp>
#endif

#if !defined(__ENTITY_HPP__)
#define __ENTITY_HPP__
#include "Entity.hpp"
#endif

#if !defined(__VECTOR_HPP__)
#define __VECTOR_HPP__
#include <vector>
#endif

#if !defined(__STRING_HPP__)
#define __STRING_HPP__
#include <string>
#endif

#include "Player.hpp"
#include "Scoreboard.hpp"
#include "entities/Cup.hpp"
#include "Network.hpp"

class App
{
private:
    sf::RenderWindow window;
    std::vector<Entity* > entities;

    Player* players[2];         // 0 = Rouge (plays from the bottom), 1 = Bleu (from the top)
    std::vector<Cup*> cups[2];  // cups of each team
    int currentPlayer = 0;      // Rouge starts
    bool gameOver = false;
    Scoreboard scoreboard;

    // Multijoueur (optionnel : nullptr en solo)
    Network* network = nullptr;
    sf::Vector2f remotePosition;
    bool hasRemotePosition = false;

    std::vector<Cup*> createCups(float firstRowY, float direction, sf::Color color);
    void checkThrow(Ball* ball);
    void renderEntities();
    void renderPowerGauge();
    void cleanUpEntities();
    void syncNetwork(Ball* ball);
    void renderRemoteBall(Ball* ball);
public:
    App(std::string title, unsigned int width, unsigned int height);
    ~App();
    void run();
    void addEntity(Entity* entity);
    void setNetwork(Network* network);
};