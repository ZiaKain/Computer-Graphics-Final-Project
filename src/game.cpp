#include "game.hpp"

#include <algorithm>
#include <cmath>

namespace cc {

namespace {
constexpr double requiredTime = 0.8;
constexpr double slideTime = 1.2;
constexpr double radius = 0.30;
constexpr double doorX = 2.5, doorHalf = 1.2;
constexpr double rad = 3.141592653589793 / 180.0;

constexpr double maxLeak=.05;

// 每次以整数格为基准。普通步长相当于 10 格，精调每步一格。
double advance(double value, int steps, bool fine, int scale, double low, double high) {
    double ticks = std::round(value * scale) + steps * (fine ? 1.0 : 10.0);
    return std::clamp(ticks / scale,low,high);
}

// 玩家水平截面为圆。离桌面矩形最近的点到圆心距离小于半径时，阻止移动。
bool touchesBench(Vec p) {
    Vec closest{std::clamp(p.x,-2.85,3.72), std::clamp(p.z,-2.55,3.65)};
    return dot(p - closest,p - closest) < radius * radius;
}
} // namespace

Game::Game() {
    reset(true);
}

void Game::reset(bool guide) {
    tutorial = guide;
    stage = 0;
    paused = won = unlocked = false;
    closeup = reverse = compare = dragging = orbiting = false;
    overview = detail = {};
    hover = Kind::None;
    open = hold = 0;
    targets = {};
    selected = Kind::Mirror;
    params = {};
    player = guide ? Vec{0,4.84} : Vec{1.92,5.08};
    yaw = 0;
    pitch = -0.19;
    hint = 0;
    solve();
}

void Game::startFilters() {
    reset(false);
    inspect=true;
    // 从出光方向的斜侧方观察，两只滤轮与镜架在屏幕上分开。
    overview={-.825,.42,5.47};
    params.filtersEnabled=true;
    params.mirror=-45; params.prism=0;
    selected=Kind::FilterA;
    solve();
}
void Game::restart() {
    if(params.filtersEnabled) startFilters();
    else reset(tutorial);
}
int Game::goal() const {
    return params.filtersEnabled ? filterSequence[stage] : 7;
}

bool Game::matchesGoal() const {
    if(tutorial) return false;
    for(int i=0;i<3;i++) {
        // 先检查滤轮透射谱，再检查实际入孔功率。故意将杂色偏离接收孔无法代替滤色。
        bool wanted=(goal() & (1<<i))!=0;
        auto ok=[wanted](double level){return wanted ? level>=threshold : level<=maxLeak;};
        if(params.filtersEnabled && !ok(result.through[i])) return false;
        if(!ok(result.rate[i])) return false;
    }
    return true;
}

void Game::solve() {
    scene = makeScene(params,tutorial);
    result = solveOptics(scene);
    if (tutorial) {
        if (result.lit(0)) targets[0] = true;
        if (targets[0] && result.lit(1)) targets[1] = true;
        if (targets[1]) reset(false);
    } else if (!unlocked && !matchesGoal()) {
        // 同一帧内调离又调回也算中断，不能等到下一次 update 才清零。
        hold = 0;
    }
}

void Game::select(Kind k) {
    if (paused || won || selected==k) return;
    bool wheel=(k==Kind::FilterA || k==Kind::FilterB) && params.filtersEnabled;
    if (wheel || k == Kind::Mirror || (!tutorial && (k == Kind::Prism || (k == Kind::Lens && params.lensEnabled)))) {
        selected = k;
        if (closeup) focus(true);
    }
}

void Game::toggleView() {
    inspect = !inspect;
    closeup = reverse = dragging = orbiting = false;
    hover = Kind::None;
}

void Game::focus(bool enabled) {
    inspect = true;
    closeup = enabled;
    reverse = dragging = orbiting = false;
    hover = Kind::None;
    if (!enabled) return;
    // 镜架角度只在进入近景时读取一次，转镜时视点不跟着转。
    if (selected == Kind::Mirror) detail = {(90-params.mirror-16)*rad, -.034, 1.0};
    if (selected==Kind::FilterA || selected==Kind::FilterB)
        detail = {selected==Kind::FilterA ? -.67 : .67, .18, .85};
    if (selected == Kind::Prism) detail = {-.56, .21, 1.49};
    if (selected == Kind::Lens) detail = {(90-angle(scene.lensAxis))*rad+.237, -.154, .46};
}

void Game::flip() {
    if (tutorial || selected != Kind::Lens) return;
    bool otherSide = !closeup || !reverse;
    double distance = closeup ? detail.distance : .46;
    focus(true);
    reverse = otherSide;
    detail.distance = distance;
    // 从另一侧沿轴看向红孔，用接收环作为倍率参照。
    if (reverse) {
        detail.yaw=(270-angle(scene.lensAxis))*rad;
        detail.elevation=0;
    }
}

void Game::orbit(double yawDelta, double elevationDelta) {
    auto& pose = closeup ? detail : overview;
    pose.yaw = std::remainder(pose.yaw+yawDelta,360*rad);
    double low = !closeup ? .17 : (selected==Kind::Lens ? -.22 : -.095);
    pose.elevation = std::clamp(pose.elevation+elevationDelta,low,1.05);
}

void Game::zoom(double steps) {
    auto& pose = closeup ? detail : overview;
    double d = pose.distance * std::exp(-steps*.105);
    if (!closeup) pose.distance = std::clamp(d,2.8,6.1);
    else if (selected==Kind::Lens) pose.distance = std::clamp(d,.31,.62);
    else if (selected==Kind::FilterA || selected==Kind::FilterB) pose.distance=std::clamp(d,.59,1.23);
    else if (selected==Kind::Mirror) pose.distance = std::clamp(d,.69,1.37);
    else pose.distance = std::clamp(d,1.11,1.57);
}

void Game::adjust(int steps, bool fine) {
    if (paused || won || !steps) return;
    if (tutorial) {
        // 快速拖动也逐格检查两个引导孔。过关后立即停止，剩余位移不带入主关。
        int dir = steps > 0 ? 1 : -1;
        while (tutorial && steps) {
            double next = advance(params.mirror,dir,fine,20,-70,-20);
            if (next == params.mirror) break;
            params.mirror = next;
            solve();
            steps -= dir;
        }
        return;
    }
    switch (selected) {
    case Kind::Mirror:
        params.mirror = advance(params.mirror,steps,fine,20,-70,-20);
        break;
    case Kind::Prism:
        params.prism = advance(params.prism,steps,fine,20,-35,35);
        break;
    case Kind::Lens:
        params.lens = advance(params.lens,steps,fine,1000,-0.65,0.35);
        break;
    case Kind::FilterA:
    case Kind::FilterB: {
        if(!params.filtersEnabled) return;
        int& slot=params.filters[selected==Kind::FilterA ? 0 : 1];
        slot=(slot+4+steps%4)%4;
        break;
    }
    default: return;
    }
    solve();
}

void Game::update(double dt) {
    if (paused || won || tutorial || dt <= 0) return;
    if (!unlocked) {
        if (!matchesGoal()) {
            hold = 0;
            return;
        }
        hold += dt;
        if (hold + 1e-10 < requiredTime) return;
        if(params.filtersEnabled && stage+1<int(filterSequence.size())) {
            ++stage;
            hold=0; // 下一个目标必须重新配色，长帧不预支下一次计时。
            return;
        }
        // 达标当帧只把越过 0.8 秒的部分计入移门动画，与帧率无关。
        dt = std::max(0.0,hold-requiredTime);
        hold = requiredTime;
        unlocked = true;
    }
    open = std::min(1.0,open + dt / slideTime);
}

void Game::walk(Vec delta) {
    if (inspect || paused || won) return;
    // 每次尝试不超过 5 厘米，分轴移动以沿桌边滑行，避免掉帧时穿过障碍物。
    int count = std::max(1,int(std::ceil(length(delta)/0.05)));
    Vec step = delta / count;
    for (int i = 0; i < count; ++i) {
        double halfGap = doorHalf * open - radius;
        double x = std::clamp(player.x+step.x,-6+radius,6-radius);
        if (player.z < -5+radius) x = std::clamp(x,doorX-halfGap,doorX+halfGap);
        if (!touchesBench({x,player.z})) player.x = x;

        bool canPass = unlocked && open >= 0.9 && std::abs(player.x-doorX) <= halfGap;
        double z = std::clamp(player.z+step.z,canPass ? -5-radius : -5+radius,5.5-radius);
        if (!touchesBench({player.x,z})) player.z = z;
        if (canPass && player.z <= -5-radius) {
            won = true;
            break;
        }
    }
}

} // namespace cc
