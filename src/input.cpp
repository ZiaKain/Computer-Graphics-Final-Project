#include "input.hpp"
#include <algorithm>
#include <cmath>

namespace cc {

namespace {
bool isWheel(Kind k) {
    return k==Kind::FilterA || k==Kind::FilterB;
}
}

void Input::cancel(Game& g) {
    dragging = g.dragging = g.orbiting = false;
    g.hover = Kind::None;
    remainder = wheelRemainder = wheelDelta = 0;
    repeatDirection = 0;
    waitRelease = down[GLFW_KEY_Q] || down[GLFW_KEY_E];
}

void Input::drag(Game& g, double dx, bool fine) {
    if (g.paused || g.won || !std::isfinite(dx) || dx==0) return;
    bool wheel=isWheel(g.selected);
    remainder += dx;
    int steps = wheel ? int(std::trunc((remainder+std::copysign(.0001,remainder))/40.))
                      : int(std::round(remainder/5.));
    remainder -= steps*(wheel?40.:5.);
    bool guide = g.tutorial;
    g.adjust(steps,fine);
    if (guide != g.tutorial) cancel(g);
}

void Input::scroll(Game& g,double steps) {
    if(g.paused || g.won || dragging || g.orbiting || !std::isfinite(steps)) return;
    if(g.inspect) {g.zoom(steps);return;}
    wheelRemainder+=steps;
    int ticks=int(std::trunc(wheelRemainder));
    wheelRemainder-=ticks;
    g.adjust(ticks,down[GLFW_KEY_LEFT_SHIFT] || down[GLFW_KEY_RIGHT_SHIFT]);
}

void Input::beginDrag(Game& g,const Camera& camera,Pick selected,float x,float y) {
    bool changingFocus=g.closeup && selected.kind!=g.selected;
    if (g.selected!=selected.kind) cancel(g);
    g.select(selected.kind);
    if (changingFocus) return;
    dragging=g.dragging=true;
    remainder=0;
    grip=selected.point;
    if(isWheel(selected.kind)) {
        mode=DragMode::Horizontal;
    } else if(selected.kind==Kind::Lens) {
        axis=world(g.scene.lensAxis,0);
        V view=g.closeup ? camera.forward : camera.ray(x,y);
        mode=std::abs(glm::dot(view,axis))>.92f ? DragMode::Vertical : DragMode::Rail;
    } else {
        auto c=selected.kind==Kind::Mirror ? g.scene.mirrorCenter : g.scene.prismCenter;
        pivot=world(c,grip.y);
        auto p=camera.screen(world(c));
        bool center=glm::length(p-glm::vec2(x,y))<camera.height*.026f;
        bool edge=glm::length(grip-pivot)>.16f && std::abs(camera.ray(x,y).y)>.13f;
        mode=g.inspect && !g.closeup && edge && !center ? DragMode::Rotation : DragMode::Horizontal;
    }
}

void Input::moveDrag(Game& g,const Camera& c,glm::vec2 a,glm::vec2 b,bool fine) {
    if(a==b) return;
    if(mode==DragMode::Horizontal) { drag(g,b.x-a.x,fine); return; }
    if(mode==DragMode::Vertical) { drag(g,1.6*(a.y-b.y),fine); return; }

    V d0=c.ray(a.x,a.y),d1=c.ray(b.x,b.y);
    if(mode==DragMode::Rail) {
        auto along=[&](V d) {
            V offset=grip-c.eye;
            float k=glm::dot(d,axis);
            return (k*glm::dot(offset,d)-glm::dot(offset,axis))/std::max(1e-4f,1-k*k);
        };
        if(g.closeup) {
            auto tangent=c.screen(world(g.scene.lensCenter)+.01f*axis)-c.screen(world(g.scene.lensCenter));
            float scale=glm::length(tangent);
            if(scale>.01f) drag(g,glm::dot(b-a,tangent)*1.6f/scale,fine);
        } else {
            drag(g,500.*(along(d1)-along(d0)),fine);
        }
        return;
    }
    if(d0.y*d1.y<=0 || std::min(std::abs(d0.y),std::abs(d1.y))<.03f) return;
    auto radial=[&](V d) {
        V v=c.eye+d*((pivot.y-c.eye.y)/d.y)-pivot;
        return Vec{v.x,v.z};
    };
    Vec r=radial(d0),s=radial(d1);
    if(length(r)<.06 || length(s)<.06 || dot(r,s)<0) return;
    double degrees=std::atan2(cross(r,s),dot(r,s))*180/pi;
    drag(g,10*degrees,fine);
}

void Input::turn(Game& g, int direction, bool fine, double dt) {
    if (!direction) { repeatDirection = 0; return; }
    if (direction != repeatDirection) {
        repeatDirection = direction;
        repeatDelay = .28;
        g.adjust(direction, fine);
    } else if (!isWheel(g.selected)) {
        repeatDelay -= dt;
        if (repeatDelay > 0) return;
        constexpr double rate = 18;
        int steps = 1 + int(-repeatDelay * rate);
        repeatDelay += steps / rate;
        g.adjust(steps * direction, fine);
    }
}

void Input::poll(GLFWwindow* w, Game& g, double dt, bool blockMouse) {
    if (!started) {
        glfwSetInputMode(w, GLFW_STICKY_KEYS, GLFW_TRUE);
        glfwSetInputMode(w, GLFW_STICKY_MOUSE_BUTTONS, GLFW_TRUE);
        started = true;
        previousTutorial = g.tutorial;
    }
    const auto before = down;
    for (int k : {GLFW_KEY_ESCAPE, GLFW_KEY_TAB, GLFW_KEY_R, GLFW_KEY_SPACE,
                  GLFW_KEY_1, GLFW_KEY_2, GLFW_KEY_3, GLFW_KEY_4, GLFW_KEY_5,
                  GLFW_KEY_G, GLFW_KEY_M, GLFW_KEY_H,
                  GLFW_KEY_F2, GLFW_KEY_W, GLFW_KEY_A, GLFW_KEY_S,
                  GLFW_KEY_D, GLFW_KEY_Q, GLFW_KEY_E, GLFW_KEY_LEFT_SHIFT,
                  GLFW_KEY_RIGHT_SHIFT, GLFW_KEY_F, GLFW_KEY_V, GLFW_KEY_B})
        down[k] = glfwGetKey(w,k) == GLFW_PRESS;
    auto pressed = [&](int k) { return down[k] && !before[k]; };

    int width,height;
    glfwGetWindowSize(w,&width,&height);
    bool focus = glfwGetWindowAttrib(w,GLFW_FOCUSED) && width>0 && height>0;
    bool left = glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    bool right = glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    bool middle=glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_MIDDLE)==GLFW_PRESS;
    bool middleClicked=middle && !previousMiddle;
    previousMiddle=middle;
    auto start=press,end=release;
    press={};release={};
    bool clicked = start.valid || (left && !previousLeft);
    bool rightClicked = right && !previousRight;
    previousLeft=left; previousRight=right;
    if (focus && !g.won && pressed(GLFW_KEY_ESCAPE)) g.paused = !g.paused;

    bool playing = focus && !g.paused && !g.won;
    bool reset = playing != active || previousTutorial != g.tutorial;
    active = playing;
    if (playing) {
        if (pressed(GLFW_KEY_TAB)) {g.toggleView();reset=true;}
        if (pressed(GLFW_KEY_F2)) g.cycleQuality();
        if (pressed(GLFW_KEY_H)) g.hint = (g.hint+1)%4;
        if (pressed(GLFW_KEY_M)) g.minimap=!g.minimap;
        if (pressed(GLFW_KEY_G)) {
            if (g.params.filtersEnabled) g.reset(false);
            else g.startFilters();
            reset = true;
        } else if (g.tutorial && pressed(GLFW_KEY_SPACE)) {
            g.reset(false);
            reset = true;
        } else if (pressed(GLFW_KEY_R)) {
            g.restart();
            reset = true;
        }
        Kind old = g.selected;
        if (pressed(GLFW_KEY_1)) g.select(Kind::Mirror);
        if (pressed(GLFW_KEY_2)) g.select(Kind::Prism);
        if (pressed(GLFW_KEY_3)) g.select(Kind::Lens);
        if (pressed(GLFW_KEY_4)) g.select(Kind::FilterA);
        if (pressed(GLFW_KEY_5)) g.select(Kind::FilterB);
        if (old != g.selected) cancel(g);
        if (pressed(GLFW_KEY_F)) {g.focus(!g.closeup);reset=true;}
        if (pressed(GLFW_KEY_V) && g.selected==Kind::Lens) {g.flip();reset=true;}
    }
    g.compare=playing && down[GLFW_KEY_B];
    previousTutorial = g.tutorial;
    int cursor = playing && !g.inspect ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL;
    if (glfwGetInputMode(w,GLFW_CURSOR) != cursor) {
        glfwSetInputMode(w,GLFW_CURSOR,cursor);
        reset = true;
    }
    double x, y;
    glfwGetCursorPos(w,&x,&y);
    double dx=x-mouseX, dy=y-mouseY;
    mouseX=x; mouseY=y;
    if (!playing || reset) {cancel(g);return;}

    dt = std::clamp(dt,0.,.1);
    bool fine = down[GLFW_KEY_LEFT_SHIFT] || down[GLFW_KEY_RIGHT_SHIFT];
    if (!down[GLFW_KEY_Q] && !down[GLFW_KEY_E]) waitRelease=false;
    if (!waitRelease) turn(g,down[GLFW_KEY_E]-down[GLFW_KEY_Q],fine,dt);
    if (previousTutorial != g.tutorial) {cancel(g);return;}

    if (!left && !end.valid) g.dragging=dragging=false;
    if (!start.valid) start={true,x,y};
    if (!right) g.orbiting=false;
    if (g.inspect && rightClicked && !blockMouse && !dragging) g.orbiting=true;
    if (g.orbiting) {
        g.hover=Kind::None;
        if(!rightClicked) g.orbit(-dx*.005,dy*.005);
        return;
    }
    Camera camera(g,float(width),float(height));
    float cx=width*.5f, cy=height*.5f;
    if(middleClicked && !blockMouse && !dragging && !left) {
        Kind k=camera.pick(g.scene,g.inspect?float(x):cx,g.inspect?float(y):cy);
        if(g.closeup || k!=Kind::None) {
            if(!g.closeup) g.select(k);
            g.focus(!g.closeup);
            glfwSetInputMode(w,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
            cancel(g);
            return;
        }
    }
    if (clicked && !blockMouse) {
        float px=g.inspect?float(start.x):cx, py=g.inspect?float(start.y):cy;
        Pick picked=camera.intersectScene(g.scene,px,py);
        if (picked.kind!=Kind::None) beginDrag(g,camera,picked,px,py);
    }
    if (dragging) {
        glm::vec2 a(clicked?start.x:x-dx,clicked?start.y:y-dy);
        glm::vec2 b(end.valid?end.x:x,end.valid?end.y:y);
        if(!g.inspect) {b=glm::vec2(cx,cy)+(b-a);a={cx,cy};}
        moveDrag(g,camera,a,b,fine);
        if(end.valid) g.dragging=dragging=false;
        if(previousTutorial!=g.tutorial) return;
    } else if (!g.inspect) {
        g.yaw += dx * .0024;
        g.pitch = std::clamp(g.pitch - dy*.0024,-1.53,1.53);
    }
    if (!g.inspect && !dragging) {
        Vec forward{std::sin(g.yaw),-std::cos(g.yaw)};
        Vec movement = forward*(down[GLFW_KEY_W]-down[GLFW_KEY_S])
                      +perp(forward)*(down[GLFW_KEY_D]-down[GLFW_KEY_A]);
        if (length(movement)>0) g.walk(unit(movement)*(2.8*dt));
        if (g.won) glfwSetInputMode(w,GLFW_CURSOR,GLFW_CURSOR_NORMAL);
    }
    g.hover = dragging ? g.selected : blockMouse ? Kind::None :
        Camera(g,float(width),float(height)).pick(g.scene,g.inspect?float(x):cx,g.inspect?float(y):cy);
}

} // namespace cc