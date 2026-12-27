#include "render.hpp"
#include <cmath>

namespace cc {
// 每一段都来自求解器。顶点的 normal 槽在光束着色器中存放局部二维坐标。
// 不按中心线猜测光束外形，透镜前后每条样本各有自己的方向、终点和能量。
void beams(std::vector<Vertex>& vertices,const Camera& camera,const Game& g) {
    auto ribbon=[&](V a,V b,V side,V color,bool dot) {
        float t=dot?1.f:0.f;
        Vertex va{a-side,{-1,-t,0},color,0},vb{a+side,{1,-t,0},color,0};
        Vertex vc{b+side,{1,t,0},color,0},vd{b-side,{-1,t,0},color,0};
        vertices.insert(vertices.end(),{va,vb,vc,va,vc,vd});
    };
    const V spectrum[]={{1,.006f,.003f},{.005f,1,.038f},{.014f,.11f,1}};
    for(const Segment& seg:g.result.segments) {
        V a=world(seg.a),b=world(seg.b);
        V view=glm::normalize(camera.eye-(a+b)*.5f);
        V side=glm::cross(b-a,view);
        if(glm::length(side)<.000001f) continue;
        side=glm::normalize(side);
        V color=spectrum[seg.band]*float(seg.power*75.);
        // 贴着光轴观察时抑制散射炫光，使镜片内的折射像仍然可辨。
        if (g.closeup) color*=.09f+.32f*std::min(1.f,glm::length(glm::cross(view,glm::normalize(b-a)))*1.8f);
        ribbon(a,b,side*(g.closeup?.018f:.027f),color*.205f,false);
        ribbon(a,b,side*.083f,color*.011f,false);
        if(seg.kind==Kind::None || (g.closeup && seg.kind==g.selected)) continue;
        // 光斑略向入射侧偏移，避开面板深度缓冲的舍入误差。
        V p=b+world(seg.normal,0)*.002f;
        for(float scale : {.035f,.135f}) {
            float energy=scale<.04f ? .58f:.054f;
            ribbon(p-camera.up*scale,p+camera.up*scale,camera.right*scale,color*energy,true);
        }
    }
}
} // namespace cc
