#include "Player.hpp"
#include <algorithm>

namespace
{
// With the ball's 0.97 slow-down factor, full power travels ~650 px: never past the table.
constexpr float maxLaunchSpeed = 20.0f;
constexpr float ballRadius = 15.0f;

Ball* createBall(const sf::Window* window, bool fromTop)
{
    const sf::Vector2u size = window->getSize();
    const float y = fromTop ? 10.0f : size.y - 2.0f * ballRadius - 10.0f;
    return new Ball(size.x / 2.0f - ballRadius, y, ballRadius, fromTop ? 1.0f : -1.0f);
}
}

Player::Player(sf::Window* window, bool fromTop) : fromTop(fromTop)
{
    this->ball = createBall(window, this->fromTop);
    this->movingSpeed = 2.0f;
    this->launchForce = 0.25f;
    this->lauchSpeed = 0.0f;
}

Ball* Player::getBall()
{
    return this->ball;
}

float Player::getLaunchProgress() const
{
    return this->lauchSpeed / maxLaunchSpeed;
}

void Player::left()
{
    this->ball->XMove(this->movingSpeed);
}

void Player::right()
{
    this->ball->XMove(-this->movingSpeed);
}

void Player::launch()
{
    if (this->lauchSpeed > 0.0f)
    {
        this->ball->launch(this->lauchSpeed);
        this->lauchSpeed = 0.0f;
    }
}

void Player::resetBall(sf::Window* window)
{
    delete this->ball;
    this->lauchSpeed = 0.0f;
    this->ball = createBall(window, this->fromTop);
}


void Player::playerEvent(const std::optional<sf::Event>* event, sf::Window* window)
{
    if (!event)
        return;

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))
    {
        this->left();
    }
    else if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
    {
        this->right();
    }
    else if (!sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left) && !sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
    {
        this->ball->resetXMove();

    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::R))
    {
        this->resetBall(window);
    }

    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space))
    {
        this->lauchSpeed = std::min(this->lauchSpeed + this->launchForce, maxLaunchSpeed);
    }
    else if (!sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space))
    {
        this->launch();
    }
    
}

Player::~Player()
{
    delete this->ball;
}