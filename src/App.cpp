#include "App.hpp"
#include <algorithm>

namespace
{
constexpr float CUP_RADIUS = 30.0f;
}

App::App(std::string title, unsigned int width, unsigned int height) : window(sf::VideoMode({width, height}), title)
{
    // Movement is computed per frame: a fixed frame rate keeps the same speed on every computer.
    this->window.setFramerateLimit(60);

    this->players[0] = new Player(&window, false);
    this->players[1] = new Player(&window, true);

    // Each team's first row faces its player; the triangles point at each other.
    this->cups[0] = this->createCups(height - 120.0f, -1.0f, sf::Color::Red);
    this->cups[1] = this->createCups(120.0f, 1.0f, sf::Color::Blue);
}

// Builds a 4-3-2-1 triangle of 10 cups.
// direction = -1: the next rows go up, +1: they go down (toward the opponent).
std::vector<Cup*> App::createCups(float firstRowY, float direction, sf::Color color)
{
    std::vector<Cup*> teamCups;
    const float spacing = 70.0f;
    const float centerX = this->window.getSize().x / 2.0f;

    for (int row = 0; row < 4; row++)
    {
        int count = 4 - row;
        float y = firstRowY + direction * row * 60.0f;
        for (int i = 0; i < count; i++)
        {
            float x = centerX + (i - (count - 1) / 2.0f) * spacing;
            teamCups.push_back(new Cup(x - CUP_RADIUS, y - CUP_RADIUS, CUP_RADIUS, color));
        }
    }
    return teamCups;
}

void App::run()
{
    while (this->window.isOpen())
    {
        while (const std::optional event = this->window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                this->window.close();

            if (!this->gameOver && this->isMyTurn())
                this->players[this->currentPlayer]->playerEvent(&event, &this->window);
        }

        Ball* ball = this->players[this->currentPlayer]->getBall();
        if (!this->gameOver)
        {
            if (this->isMyTurn())
                this->playLocalBall(ball);
            else
                this->receiveRemoteBall(ball);
        }

        this->window.clear();
        this->renderEntities();
        for (std::vector<Cup*>& teamCups : this->cups)
            for (Cup* cup : teamCups)
                cup->render(this->window);
        if (!this->gameOver)
            ball->render(this->window);
        this->renderPowerGauge();
        this->scoreboard.render(this->window, this->currentPlayer, this->gameOver);
        this->window.display();
    }
}

// Solo: one computer plays both teams. Online: only our own team.
bool App::isMyTurn() const
{
    return this->network == nullptr || this->currentPlayer == this->localTeam;
}

// Our turn: we move the ball and send its position to the opponent.
// When it stops, we decide which cup was hit and send it too:
// the thrower is the only one to decide, so both computers stay in sync.
void App::playLocalBall(Ball* ball)
{
    ball->move(&this->window);
    bool stopped = ball->hasStopped();
    int hitCup = stopped ? this->findHitCup(ball) : -1;
    if (this->network)
        this->network->sendBall(ball->getPosition(), stopped, hitCup);
    if (stopped)
        this->endThrow(ball, hitCup);
}

// Opponent's turn: we just copy what we receive from the network.
void App::receiveRemoteBall(Ball* ball)
{
    sf::Vector2f position;
    bool stopped;
    int hitCup;
    if (!this->network->receiveBall(position, stopped, hitCup))
        return;

    ball->setPosition(position.x, position.y);
    if (stopped)
        this->endThrow(ball, hitCup);
}

// Index of the opponent's cup the ball stopped in, or -1.
int App::findHitCup(Ball* ball)
{
    std::vector<Cup*>& targets = this->cups[1 - this->currentPlayer];
    for (size_t i = 0; i < targets.size(); i++)
        if (targets[i]->contains(ball))
            return static_cast<int>(i);
    return -1;
}

// End of a throw: remove the hit cup and score, then it's the other player's turn.
// The thrower wins when the opponent has no cup left.
void App::endThrow(Ball* ball, int hitCup)
{
    int opponent = 1 - this->currentPlayer;
    std::vector<Cup*>& targets = this->cups[opponent];
    if (hitCup >= 0 && hitCup < static_cast<int>(targets.size()))
    {
        delete targets[hitCup];
        targets.erase(targets.begin() + hitCup);
        this->scoreboard.addPoint(this->currentPlayer);
    }

    ball->reset();
    if (targets.empty())
        this->gameOver = true;
    else
        this->currentPlayer = opponent;
}

void App::cleanUpEntities()
{
    for (Entity* entity : entities)
    {
        if (entity != nullptr)
            delete entity;
    }
    entities.clear();
}


void App::renderEntities()
{
    for (Entity* entity : entities)
    {
        entity->render(window);
    }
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

void App::setNetwork(Network* network, int localTeam)
{
    this->network = network;
    this->localTeam = localTeam;
    this->window.setTitle(localTeam == 0 ? "Ponger - Rouge" : "Ponger - Bleu");
}

App::~App() {
    this->cleanUpEntities();
    for (std::vector<Cup*>& teamCups : this->cups)
        for (Cup* cup : teamCups)
            delete cup;
    for (Player* player : this->players)
        delete player;
}