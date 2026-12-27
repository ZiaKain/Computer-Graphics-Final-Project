#pragma once

#include <array>
#include <vector>

namespace cc {

// 实验台截面。距离单位为米，方位角从 +X 指向 +Z 为正。
constexpr double beamY = 1.15;
constexpr int sampleCount = 25;
constexpr double threshold = 0.75;
constexpr double epsilon = 1e-5;
constexpr int maxDepth = 12;

struct Vec {
    double x = 0, z = 0;
    Vec operator+(Vec b) const { return {x + b.x, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, z - b.z}; }
    Vec operator-() const { return {-x, -z}; }
    Vec operator*(double k) const { return {x * k, z * k}; }
    Vec operator/(double k) const { return {x / k, z / k}; }
};
inline double dot(Vec a, Vec b) { return a.x * b.x + a.z * b.z; }
inline double cross(Vec a, Vec b) { return a.x * b.z - a.z * b.x; }
inline Vec perp(Vec v) { return {-v.z, v.x}; }
double length(Vec v);
Vec unit(Vec v);
Vec u(double degrees);
double angle(Vec v);

enum class Kind { Mirror, Prism, Lens, FilterA, FilterB, Panel, Wall, Blocker, None };
struct Params {
    double mirror = -51, prism = 4, lens = -0.55; // 法线角、相对旋转角、轴向位移
    double focal = 1;
    std::array<double, 3> indices{1.50, 1.53, 1.57}; // 教学参数，增强色散
    bool lensEnabled = true;
    bool filtersEnabled = false;
    std::array<int,2> filters{}; // 透明、青、品红、黄
};
struct Face {
    Vec a, b;
    Kind kind = Kind::Blocker;
};
struct Hole {
    Vec center;
    double radius = 0;
    int band = -1; // 引导白光孔接受所有波段
};
struct Scene {
    Params params;
    bool tutorial = false;
    Vec source{-2,-2}, sourceDir{0,1};
    Vec mirrorCenter{-2,0}, mirrorNormal;
    double mirrorHalf = 0.30;
    std::array<Vec,3> prism;
    Vec prismCenter;
    Vec lensCenter, lensAxis;
    double lensRadius = 0.06;
    std::array<Vec,2> wheels{{{-2.156,-1.34}, {-1.844,-.66}}};
    double filterRadius = .068;
    Vec filterCenter(int i) const { return {-2.0, wheels[i].z}; }
    Face panel;
    std::array<Hole,3> holes{};
    int holeCount = 3;
    std::vector<Face> faces;
};
struct Ray {
    Vec origin, dir;
    int band = 0, sample = 0; // R/G/B 为 0/1/2，采样编号 -12 至 +12
    double power = 1.0 / (3 * sampleCount), medium = 1;
    int depth = 0;
};
enum class Stop { Continue, Absorbed, Received, Escaped, Depth, Distance, Weak };
struct Segment {
    Vec a, b, normal, inDir, outDir; // normal 指向入射介质
    Kind kind = Kind::None; // b 所在的表面
    int band = 0, sample = 0, depth = 0, hole = -1;
    double power = 0, nIn = 1, nOut = 1;
    bool tir = false;
    Stop stop = Stop::Continue;
};
struct Result {
    std::vector<Segment> segments;
    // 按孔编号。主关依次为 R/G/B，引导为 I/II（第三项为零）。
    std::array<int,3> hits{};
    std::array<double,3> power{}, rate{};
    std::array<double,3> through{}; // 各波段正向穿过第二片玻璃的功率占各自入射功率的比例
    bool lit(int i) const { return rate[i] >= threshold; }
};

Scene makeScene(const Params& params, bool tutorial = false);
double transmission(int filter, int band);
Result solveOptics(const Scene& scene);
void trace(const Scene& scene, Ray ray, Result& result);
bool intersect(const Ray& ray, const Face& face, double& t);
Vec reflect(Vec d, Vec n);
Vec refract(Vec d, Vec n, double nIn, double nOut, bool& tir);
Vec thinLens(Vec d, Vec axis, Vec h, double focal);

} // namespace cc
