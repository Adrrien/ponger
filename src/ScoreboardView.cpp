#include "ScoreboardView.hpp"

#include <algorithm>
#include <filesystem>

namespace
{
const char* const DEFAULT_FONT_PATHS[] = {
    "assets/fonts/font.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Geneva.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "C:/Windows/Fonts/arial.ttf",
};
}

ScoreboardView::ScoreboardView(unsigned int characterSize) : characterSize(characterSize)
{
    for (const char* path : DEFAULT_FONT_PATHS)
    {
        if (loadFont(path))
            break;
    }
}

bool ScoreboardView::loadFont(const std::string& path)
{
    std::error_code error;
    if (!std::filesystem::exists(path, error))
        return false;
    fontLoaded = font.openFromFile(path);
    return fontLoaded;
}

void ScoreboardView::render(sf::RenderWindow& window, const Scoreboard& scoreboard, sf::Vector2f position) const
{
    if (!fontLoaded)
        return;

    const float padding = 10.f;
    const float lineHeight = static_cast<float>(characterSize) * 1.4f;
    const std::vector<ScoreEntry> ranking = scoreboard.getRanking();

    std::vector<sf::Text> lines;
    lines.emplace_back(font, "SCORES", characterSize);
    lines.back().setStyle(sf::Text::Bold);
    for (size_t i = 0; i < ranking.size(); ++i)
    {
        const ScoreEntry& entry = ranking[i];
        std::string label = std::to_string(i + 1) + ". " + entry.name + "  " + std::to_string(entry.score);
        lines.emplace_back(font, label, characterSize);
    }

    float width = 0.f;
    for (const sf::Text& line : lines)
        width = std::max(width, line.getLocalBounds().size.x);

    sf::RectangleShape background({width + 2 * padding, lineHeight * static_cast<float>(lines.size()) + 2 * padding});
    background.setPosition(position);
    background.setFillColor(sf::Color(0, 0, 0, 160));
    background.setOutlineThickness(2.f);
    background.setOutlineColor(sf::Color::White);
    window.draw(background);

    for (size_t i = 0; i < lines.size(); ++i)
    {
        lines[i].setPosition({position.x + padding, position.y + padding + lineHeight * static_cast<float>(i)});
        window.draw(lines[i]);
    }
}

void ScoreboardView::renderText(sf::RenderWindow& window, const std::string& label, sf::Vector2f position, sf::Color color) const
{
    if (!fontLoaded)
        return;

    sf::Text text(font, label, characterSize);
    text.setStyle(sf::Text::Bold);
    text.setFillColor(color);
    text.setPosition(position);
    window.draw(text);
}
