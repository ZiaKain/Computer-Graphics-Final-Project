#pragma once

#include "optics.hpp"

namespace cc {

// 相机绕观察点旋转，角度单位为弧度。yaw=0 时从 +Z 一侧看向中心。
struct Orbit {
    double yaw = -0.456, elevation = .401, distance = 5.38;
};

// 目标位从低到高依次为 R、G、B。黄为 R+G，蓝为 B。
inline constexpr std::array<int,2> filterSequence{3,4};
enum class Quality { Performance, Showcase, Ultra };

struct Game {
    Params params;
    Scene scene;
    Result result;
    bool tutorial = true, won = false, paused = false;
    bool inspect = false, closeup = false, reverse = false, compare = false;
    bool dragging = false, orbiting = false;
    Orbit overview, detail;
    Quality quality = Quality::Showcase;
    bool ultraAvailable = true, minimap = true;
    int stage = 0; // 滤色密码中当前待验证的一步
    int hint = 0;
    Kind selected = Kind::Mirror, hover = Kind::None;
    Vec player{0,4.84};
    double yaw = 0, pitch = -0.19; // 弧度。yaw=0 时向 -Z
    std::array<bool,2> targets{};
    bool unlocked = false;
    double hold = 0, open = 0; // 达标秒数与门的展开比例

    Game();
    void cycleQuality() {
        if(quality==Quality::Performance) quality=Quality::Showcase;
        else if(quality==Quality::Showcase && ultraAvailable) quality=Quality::Ultra;
        else quality=Quality::Performance;
    }
    void reset(bool guide);
    void startFilters();
    void restart();
    int goal() const;
    bool matchesGoal() const;
    void select(Kind k);
    void toggleView();
    void focus(bool enabled);
    void flip();
    void zoom(double steps);
    void orbit(double yawDelta, double elevationDelta);
    void adjust(int steps, bool fine);
    void update(double dt);
    void walk(Vec delta);
    void solve();
};

} // namespace cc
