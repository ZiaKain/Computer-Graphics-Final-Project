#pragma once

#include "camera.hpp"
#include <GLFW/glfw3.h>
#include <array>

namespace cc {

struct Input {
    bool dragging = false;
    struct PointerEvent { bool valid=false; double x=0,y=0; };
    PointerEvent press,release;
    double wheelDelta=0;
    void poll(GLFWwindow* w, Game& g, double dt, bool blockMouse);
    void drag(Game& g, double dx, bool fine);
    void scroll(Game& g,double steps);

private:
    std::array<bool,GLFW_KEY_LAST+1> down{};
    bool started = false, previousLeft = false, previousRight = false, previousMiddle = false, previousTutorial = true;
    bool active = false, waitRelease = false;
    double mouseX = 0, mouseY = 0, remainder = 0, wheelRemainder = 0;
    int repeatDirection = 0;
    double repeatDelay = 0;
    enum class DragMode { Horizontal, Rotation, Rail, Vertical };
    DragMode mode = DragMode::Horizontal;
    V grip{},pivot{},axis{};
    void beginDrag(Game& g,const Camera& camera,Pick selected,float x,float y);
    void moveDrag(Game& g,const Camera& camera,glm::vec2 start,glm::vec2 end,bool fine);
    void cancel(Game& g);
    void turn(Game& g, int direction, bool fine, double dt);
};

} // namespace cc