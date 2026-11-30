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

    // Online: network != nullptr and localTeam is the team played on this computer.
    Network* network = nullptr;
    int localTeam = 0;

    std::vector<Cup*> createCups(float firstRowY, float direction, sf::Color color);
    bool isMyTurn() const;
    void playLocalBall(Ball* ball);
    void receiveRemoteBall(Ball* ball);
    int findHitCup(Ball* ball);
    void endThrow(Ball* ball, int hitCup);
    void renderEntities();
    void renderPowerGauge();
    void cleanUpEntities();
public:
    App(std::string title, unsigned int width, unsigned int height);
    ~App();
    void run();
    void addEntity(Entity* entity);
    void setNetwork(Network* network, int localTeam);
};