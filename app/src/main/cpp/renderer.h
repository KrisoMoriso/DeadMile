#pragma once
#include "game.h"
namespace mile {
struct Metrics {
    float fps = 0, frame = 0, simulation = 0, submission = 0;
};
void initGraphics();
void draw(Game &g, int width, int height, const Metrics &metrics, float fraction);
} // namespace mile
