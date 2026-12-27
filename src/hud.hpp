#pragma once
#include "camera.hpp"

namespace cc {
void loadFonts();
bool overPanel(const Game& g);
bool hud(Game& g,const Camera& camera,double dt);
}
