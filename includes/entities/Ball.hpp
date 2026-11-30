#if !defined(__SFML_ENTITY_HPP__)
#define __SFML_ENTITY_HPP__
#include <SFML/Graphics.hpp>
#endif

#if !defined(__ENTITY_HPP__)
#define __ENTITY_HPP__
#include "Entity.hpp"
#endif


class Ball : public Entity
{
private:
    sf::Vector2f velocity;
    sf::Vector2f startPosition;
    float slowDownFactor;
    // -1 launches toward the top of the window, +1 toward the bottom.
    float launchDirection;
    bool isLaunched;

public:
    Ball(float x, float y, float radius, float launchDirection = -1.0f);
    ~Ball();

    void move(sf::Window* window);
    void resetXMove();
    void XMove(float speed);
    void launch(float speed);
    void reset();
    // True once a launched ball has (almost) no speed left.
    bool hasStopped() const;
};
