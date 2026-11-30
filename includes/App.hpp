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
#include "ScoreboardView.hpp"
#include "entities/Cup.hpp"

class App
{
private:
    static constexpr int RED = 0;
    static constexpr int BLUE = 1;
    static constexpr int PLAYER_COUNT = 2;

    sf::RenderWindow window;
    // RED plays from the bottom, BLUE from the top.
    Player* players[PLAYER_COUNT];
    std::vector<Entity* > entities;
    // Non-owning views on each team's cups stored in `entities`.
    std::vector<Cup*> cups[PLAYER_COUNT];
    int currentPlayer = RED;
    bool gameOver = false;
    Scoreboard scoreboard;
    ScoreboardView scoreboardView;

    static const char* teamName(int team);

    void entitiesDeclaration();
    std::vector<Cup*> createRack(const std::vector<int>& rows, float centerX, float firstRowY, float direction, sf::Color color);
    void removeEntity(Entity* entity);
    void renderEntities();
    void renderPowerGauge();
    void renderTurn();
    void cleanUpEntities();
    void checkThrow(Ball* ball);
    void endTurn(Ball* ball);
    void updateTitle();
public:
    App(std::string title, unsigned int width, unsigned int height);
    ~App();
    void run();
    void addEntity(Entity* entity);
};