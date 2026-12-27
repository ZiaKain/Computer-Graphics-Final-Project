#pragma once
#include <glm/glm.hpp>
#include <array>
#include <vector>
#include "optics.hpp"

namespace cc {
using V = glm::vec3;
constexpr float prismLow=.95f, prismHigh=1.39f;
constexpr float pi = 3.141592654f;
inline V world(Vec v,float y = float(beamY)) { return {float(v.x),y,float(v.z)}; }
enum Material { Stone, Wood, Brass, Steel, Cloth, Tile, Glow, Glass, MirrorMetal, Matte, LensGlass, WindowPane, FilterGlassA, FilterGlassB };
struct Vertex {
    V p, normal, color;
    float material;
};

struct Mesh {
    std::vector<Vertex> solid, glass;
    void vertex(V p,V n,V c,Material mat);
    void tri(V a,V b,V c,V color,Material mat=Matte);
    void quad(V a,V b,V c,V d,V color,Material mat=Matte);
    void box(V center,V fullSize,V color,Material mat=Matte,float yawRadians=0);
    void rod(V from,V to,float radius,V color,Material mat=Matte,int sides=12);
    void ring(V center,V normal,float radius,float tubeRadius,V color,Material mat=Matte,int sides=48);
    void ball(V center,V radii,V color,Material mat=Matte,int sides=12);
};
void buildRoom(Mesh& m);
void buildCeiling(Mesh& m);
void buildDoor(Mesh& m,float open,const std::array<bool,3>& lights,bool tutorial);
} // namespace cc



