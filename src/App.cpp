#include "App.hpp"
#include <algorithm>

namespace
{
constexpr float CUP_RADIUS = 30.0f;
// Horizontal distance between two cup centers of the same row.
constexpr float CUP_SPACING = 2.0f * CUP_RADIUS + 10.0f;
// Vertical distance between rows (equilateral triangle packing).
constexpr float ROW_SPACING = CUP_SPACING * 0.866f;
}

App::App(std::string title, unsigned int width, unsigned int height) : window(sf::VideoMode({width, height}), title)
{
    this->players[RED] = new Player(&window, false);
    this->players[BLUE] = new Player(&window, true);
    this->scoreboard.addPlayer(RED, teamName(RED));
    this->scoreboard.addPlayer(BLUE, teamName(BLUE));
}

const char* App::teamName(int team)
{
    return team == RED ? "Rouge" : "Bleu";
}

std::vector<Cup*> App::createRack(const std::vector<int>& rows, float centerX, float firstRowY, float direction, sf::Color color)
{
    std::vector<Cup*> rack;
    for (size_t row = 0; row < rows.size(); ++row)
    {
        const int count = rows[row];
        const float y = firstRowY + direction * ROW_SPACING * static_cast<float>(row);
        const float firstX = centerX - CUP_SPACING * static_cast<float>(count - 1) / 2.0f;
        for (int i = 0; i < count; ++i)
        {
            const float x = firstX + CUP_SPACING * static_cast<float>(i);
            Cup* cup = new Cup(x - CUP_RADIUS, y - CUP_RADIUS, CUP_RADIUS, color);
            this->addEntity(cup);
            rack.push_back(cup);
        }
    }
    return rack;
}

void App::entitiesDeclaration()
{
    this->cleanUpEntities();

    const sf::Vector2u size = this->window.getSize();
    const float centerX = static_cast<float>(size.x) / 2.0f;
    const float edgeOffset = 120.0f;

    // Two 4-3-2-1 triangles of 10 cups facing each other.
    this->cups[RED] = this->createRack({4, 3, 2, 1}, centerX, static_cast<float>(size.y) - edgeOffset, -1.0f, sf::Color::Red);
    this->cups[BLUE] = this->createRack({4, 3, 2, 1}, centerX, edgeOffset, 1.0f, sf::Color::Blue);
}

void App::run()
{
    this->entitiesDeclaration();
    this->updateTitle();

    while (this->window.isOpen())
    {
        while (const std::optional event = this->window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                this->window.close();

            if (!this->gameOver)
                this->players[this->currentPlayer]->playerEvent(&event, &this->window);
        }

        // Fetched every frame: the player may recreate its ball (R key).
        Ball* ball = this->players[this->currentPlayer]->getBall();

        this->window.clear();
        if (!this->gameOver)
        {
            ball->move(&this->window);
            this->checkThrow(ball);
        }
        this->renderEntities();
        if (!this->gameOver)
            ball->render(this->window);
        this->renderPowerGauge();
        this->scoreboardView.render(this->window, this->scoreboard, {30.f, 70.f});
        this->renderTurn();
        this->window.display();
    }
}

void App::cleanUpEntities()
{
    for (Entity* entity : entities)
    {
        if (entity != nullptr)
            delete entity;
    }
    entities.clear();
    for (std::vector<Cup*>& teamCups : this->cups)
        teamCups.clear();
}

void App::removeEntity(Entity* entity)
{
    auto it = std::find(entities.begin(), entities.end(), entity);
    if (it == entities.end())
        return;
    entities.erase(it);
    delete entity;
}


void App::renderEntities()
{
    for (Entity* entity : entities)
    {
        entity->render(window);
    }
}

void App::checkThrow(Ball* ball)
{
    if (!ball)
        return;

    // Only the opponent's cups count: the ball flies over the thrower's own cups.
    std::vector<Cup*>& targets = this->cups[1 - this->currentPlayer];
    auto hit = std::find_if(targets.begin(), targets.end(),
        [ball](const Cup* cup) { return cup->contains(ball); });

    if (hit != targets.end())
    {
        Cup* cup = *hit;
        targets.erase(hit);
        this->removeEntity(cup);
        this->scoreboard.addPoints(static_cast<uint8_t>(this->currentPlayer), 1);
        this->endTurn(ball);
    }
    else if (ball->hasStopped())
    {
        this->endTurn(ball);
    }
}

void App::endTurn(Ball* ball)
{
    ball->reset();

    const int opponent = 1 - this->currentPlayer;
    if (this->cups[opponent].empty())
        this->gameOver = true;
    else
        this->currentPlayer = opponent;
    this->updateTitle();
}

void App::updateTitle()
{
    const std::string team = teamName(this->currentPlayer);
    this->window.setTitle(this->gameOver ? "Ponger - " + team + " gagne !" : "Ponger - Tour : " + team);
}

void App::renderTurn()
{
    const std::string team = teamName(this->currentPlayer);
    const sf::Color color = this->currentPlayer == RED ? sf::Color::Red : sf::Color(80, 140, 255);
    const std::string label = this->gameOver ? team + " gagne !" : "Tour : " + team;
    const float y = static_cast<float>(this->window.getSize().y) - 50.0f;
    this->scoreboardView.renderText(this->window, label, {30.f, y}, color);
}

void App::renderPowerGauge()
{
    const float progress = std::clamp(this->players[this->currentPlayer]->getLaunchProgress(), 0.0f, 1.0f);
    const sf::Vector2f gaugeSize(300.0f, 24.0f);

    sf::RectangleShape background(gaugeSize);
    background.setPosition(sf::Vector2f(30.0f, 30.0f));
    background.setFillColor(sf::Color(50, 50, 50));
    background.setOutlineThickness(2.0f);
    background.setOutlineColor(sf::Color::White);

    sf::RectangleShape power(sf::Vector2f(gaugeSize.x * progress, gaugeSize.y));
    power.setPosition(background.getPosition());
    power.setFillColor(sf::Color::Green);

    this->window.draw(background);
    this->window.draw(power);
}

void App::addEntity(Entity* entity)
{
    entities.push_back(entity);
}


App::~App() {
    this->cleanUpEntities();
    for (Player* player : this->players)
        delete player;
}