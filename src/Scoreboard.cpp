#include "Scoreboard.hpp"
#include <filesystem>

Scoreboard::Scoreboard()
{
    // Arial on macOS, then Windows.
    for (std::string path : {"/System/Library/Fonts/Supplemental/Arial.ttf", "C:/Windows/Fonts/arial.ttf"})
    {
        if (std::filesystem::exists(path) && font.openFromFile(path))
        {
            fontLoaded = true;
            break;
        }
    }
}

void Scoreboard::addPoint(int team)
{
    scores[team]++;
}

std::string Scoreboard::teamName(int team)
{
    return team == 0 ? "Rouge" : "Bleu";
}

sf::Color Scoreboard::teamColor(int team)
{
    return team == 0 ? sf::Color::Red : sf::Color(80, 140, 255);
}

void Scoreboard::render(sf::RenderWindow& window, int currentTeam, bool gameOver)
{
    if (!fontLoaded)
        return;

    std::string lines[3] = {
        teamName(0) + " : " + std::to_string(scores[0]),
        teamName(1) + " : " + std::to_string(scores[1]),
        gameOver ? teamName(currentTeam) + " gagne !" : "Tour : " + teamName(currentTeam),
    };
    sf::Color colors[3] = {teamColor(0), teamColor(1), teamColor(currentTeam)};

    for (int i = 0; i < 3; i++)
    {
        sf::Text text(font, lines[i], 24);
        text.setFillColor(colors[i]);
        text.setPosition({30.f, 70.f + 35.f * i});
        window.draw(text);
    }
}
