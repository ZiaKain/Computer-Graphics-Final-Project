#include "optics.hpp"

#include <algorithm>
#include <cmath>

namespace cc {

constexpr double rad = 3.14159265358979323846 / 180;
constexpr double maxDistance = 40; // 单条射线累计路程，米
constexpr double minPower = 1e-8;

double length(Vec v) { return std::sqrt(dot(v,v)); }
Vec unit(Vec v) {
    double n = length(v);
    return n > 1e-12 ? v / n : Vec{};
}
Vec u(double degrees) { return {std::cos(degrees * rad), std::sin(degrees * rad)}; }
double angle(Vec v) { return std::atan2(v.z,v.x) / rad; }

double transmission(int filter, int band) {
    // 青、品红、黄依次抑制 R、G、B。透明档不引入额外损耗。
    if (filter < 1 || filter > 3) return 1;
    return band == filter - 1 ? .018 : .92;
}

// 用三条直线 n·P = d 的交点建模。绕重心作刚体旋转，供求交与绘制共享。
static void buildPrism(Scene& scene) {
    Vec entry = u(50), exit = u(-10);
    double d = exit.x * 0.4;
    Vec tip = perp(entry) * (d / dot(exit, perp(entry)));
    Vec right = {(d - 0.55 * exit.z) / exit.x, 0.55};
    Vec left = {-0.55 * entry.z / entry.x, 0.55};
    Vec center = (tip + right + left) / 3;
    scene.prismCenter = center;
    scene.prism = {tip,right,left};
    Vec xAxis = u(scene.params.prism);
    for (Vec& v : scene.prism) {
        Vec offset = v - center;
        v = center + xAxis * offset.x + perp(xAxis) * offset.z;
    }
}

Scene makeScene(const Params& p, bool tutorial) {
    Scene s;
    s.params = p;
    s.tutorial = tutorial;
    s.mirrorNormal = u(p.mirror);
    Vec edge = perp(s.mirrorNormal) * s.mirrorHalf;
    s.faces.push_back({s.mirrorCenter - edge, s.mirrorCenter + edge, Kind::Mirror});
    buildPrism(s);
    s.lensAxis = u(37.209315);
    s.lensCenter = Vec{2.603568,1.802394} + s.lensAxis * p.lens;
    if (tutorial) {
        s.holeCount = 2;
        s.panel = {{1.8,-1.55},{1.8,1.55},Kind::Panel};
        s.holes[0] = {{1.8,-0.399396},0.10,-1};
        s.holes[1] = {{1.8, 0.534055},0.10,-1};
    } else {
        if (p.filtersEnabled) {
            Vec rim{s.filterRadius,0};
            for (int i = 0; i < 2; ++i) {
                Vec center = s.filterCenter(i);
                s.faces.push_back({center - rim, center + rim, i == 0 ? Kind::FilterA : Kind::FilterB});
            }
        }
        for (int i = 0; i < 3; ++i)
            s.faces.push_back({s.prism[i],s.prism[(i+1)%3],Kind::Prism});
        if (p.lensEnabled) {
            Vec rim = perp(s.lensAxis) * s.lensRadius;
            s.faces.push_back({s.lensCenter - rim,s.lensCenter + rim,Kind::Lens});
        }
        s.panel = {{3.4,1.8},{3.4,3.5},Kind::Panel};
        s.holes[0] = {{3.4,2.407122},0.0075,0};
        s.holes[1] = {{3.4,2.633117},0.06,1};
        s.holes[2] = {{3.4,2.981964},0.06,2};
    }
    s.faces.push_back(s.panel);
    Vec corners[] = {{-6,-5},{6,-5},{6,5.5},{-6,5.5}};
    for (int i = 0; i < 4; ++i)
        s.faces.push_back({corners[i], corners[(i+1)%4],Kind::Wall});
    return s;
}

bool intersect(const Ray& ray, const Face& face, double& t) {
    // O + tD = a + s(b-a)。两边分别叉乘 (b-a) 和 D 消元。
    Vec edge = face.b - face.a, q = face.a - ray.origin;
    double det = cross(ray.dir, edge);
    if (std::abs(det) < 1e-12) return false; // 平行或共线
    double s = cross(q, ray.dir) / det;
    if (s < 0 || s > 1) return false; // 闭线段，越过边缘无效
    t = cross(q, edge) / det;
    return t > 1e-9;
}

static const Face* nearest(const Scene& scene, const Ray& ray, double& distance) {
    const Face* best = nullptr;
    for (const Face& face : scene.faces) {
        double t;
        // 相同距离的共顶点按建模顺序取首个命中。
        if (intersect(ray,face,t) && t < distance) {
            distance = t;
            best = &face;
        }
    }
    return best;
}

Vec reflect(Vec d, Vec n) {
    return unit(d - n * (2 * dot(d,n)));
}

Vec refract(Vec d, Vec n, double nIn, double nOut, bool& tir) {
    // Snell 定律。n 指向入射侧。全反射时调用者保留原介质。
    double eta = nIn / nOut, c = -dot(d,n);
    double k = 1 - eta * eta * (1 - c * c);
    tir = k < 0;
    if (tir) return reflect(d,n);
    return unit(d * eta + n * (eta * c - std::sqrt(k)));
}

Vec thinLens(Vec d, Vec axis, Vec h, double focal) {
    if (dot(d,axis) < 0) axis = -axis;
    double axial = dot(d,axis);
    if (axial < 1e-9 || std::abs(focal) < 1e-9) return d;
    // 近轴薄透镜。光轴分量归一为 1，再减去横向偏移 h / 焦距 f。
    return unit(d / axial - h / focal);
}

static void receive(const Scene& scene, Segment& seg, Result& result) {
    seg.stop = Stop::Absorbed; // 整块面板不透光，只有正面孔径内的匹配波段计入功率
    if (seg.inDir.x <= 0) return;
    for (int i = 0; i < scene.holeCount; ++i) {
        const Hole& hole = scene.holes[i];
        if (hole.band >= 0 && hole.band != seg.band) continue;
        if (length(seg.b - hole.center) > hole.radius) continue;
        ++result.hits[i];
        result.power[i] += seg.power;
        double input = hole.band < 0 ? 1 : 1.0 / 3;
        result.rate[i] = std::min(1.0, result.power[i] / input);
        seg.hole = i;
        seg.stop = Stop::Received;
        break;
    }
}

void trace(const Scene& scene, Ray ray, Result& result) {
    ray.dir = unit(ray.dir);
    double remaining = maxDistance;
    bool countedThrough = false;
    while (ray.depth < maxDepth) {
        double distance = remaining;
        const Face* face = nearest(scene,ray,distance);
        Segment seg;
        seg.a = ray.origin;
        seg.b = ray.origin + ray.dir * distance;
        seg.inDir = ray.dir;
        seg.power = ray.power;
        seg.band = ray.band;
        seg.sample = ray.sample;
        seg.depth = ray.depth;
        seg.nIn = seg.nOut = ray.medium;
        if (face) {
            seg.kind = face->kind;
            seg.normal = unit(perp(face->b - face->a));
            if (dot(seg.normal, ray.dir) > 0) seg.normal = -seg.normal;
        }
        if (ray.power < minPower) {
            seg.stop = Stop::Weak;
        } else {
            switch (seg.kind) {
            case Kind::Mirror: // 理想双面镜
                seg.outDir = reflect(ray.dir,seg.normal);
                break;
            case Kind::Prism: {
                // 仅有一块均匀棱镜；在空气中为入射，在玻璃中为出射。
                double target = ray.medium == 1 ? scene.params.indices[ray.band] : 1;
                seg.outDir = refract(ray.dir,seg.normal,ray.medium,target,seg.tir);
                if (!seg.tir) seg.nOut = target;
                break;
            }
            case Kind::Lens:
                seg.outDir = thinLens(ray.dir,scene.lensAxis,seg.b-scene.lensCenter,scene.params.focal);
                break;
            case Kind::FilterA:
            case Kind::FilterB: {
                // 入射段保留原功率。薄滤片只衰减出射光，不改变方向和外部介质。
                int i = seg.kind == Kind::FilterA ? 0 : 1;
                seg.outDir = ray.dir;
                ray.power *= transmission(scene.params.filters[i],ray.band);
                if (i == 1 && ray.dir.z > 0 && !countedThrough) {
                    double& ratio = result.through[ray.band];
                    ratio = std::min(1.0, ratio + ray.power / (1.0 / 3));
                    countedThrough = true; // 后续反射回到滤轮时不重复计量
                }
                break;
            }
            case Kind::Panel:
                receive(scene,seg,result);
                break;
            case Kind::None:
                seg.stop = Stop::Distance;
                break;
            default:
                seg.stop = Stop::Absorbed;
                break;
            }
        }
        remaining -= distance + epsilon;
        ++ray.depth;
        if (seg.stop == Stop::Continue && ray.depth >= maxDepth) seg.stop = Stop::Depth;
        if (seg.stop == Stop::Continue && remaining <= 0) seg.stop = Stop::Distance;
        result.segments.push_back(seg);
        if (seg.stop != Stop::Continue) break;
        ray.dir = seg.outDir;
        ray.origin = seg.b + ray.dir * epsilon; // 沿出射方向前移 10 微米，避免再次命中原面
        ray.medium = seg.nOut;
    }
}

Result solveOptics(const Scene& scene) {
    Result result; // 每次返回新结果，不沿用上一帧的能量或光路
    result.segments.reserve(3 * sampleCount * (scene.params.filtersEnabled && !scene.tutorial ? 8 : 6));
    constexpr int half = sampleCount / 2;
    for (int band = 0; band < 3; ++band) {
        for (int i = -half; i <= half; ++i) {
            Ray ray;
            ray.dir = unit(scene.sourceDir);
            ray.origin = scene.source - perp(ray.dir) * (0.035 * i / half);
            ray.band = band;
            ray.sample = i;
            trace(scene,ray,result);
        }
    }
    return result;
}

} // namespace cc
