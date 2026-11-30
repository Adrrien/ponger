#pragma once

#include <SFML/Graphics.hpp>

#include "Scoreboard.hpp"

// Draws a Scoreboard on screen (client side only).
class ScoreboardView
{
private:
    sf::Font font;
    bool fontLoaded = false;
    unsigned int characterSize;

public:
    explicit ScoreboardView(unsigned int characterSize = 20);

    bool loadFont(const std::string& path);
    void render(sf::RenderWindow& window, const Scoreboard& scoreboard, sf::Vector2f position) const;
    void renderText(sf::RenderWindow& window, const std::string& label, sf::Vector2f position, sf::Color color) const;
};
