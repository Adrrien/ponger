#pragma once

#include <SFML/Graphics.hpp>
#include <string>

// Score of the two teams (0 = Rouge, 1 = Bleu) and whose turn it is.
class Scoreboard
{
private:
    sf::Font font;
    bool fontLoaded = false;
    int scores[2] = {0, 0};

public:
    Scoreboard();

    void addPoint(int team);
    void render(sf::RenderWindow& window, int currentTeam, bool gameOver);

    static std::string teamName(int team);
    static sf::Color teamColor(int team);
};
