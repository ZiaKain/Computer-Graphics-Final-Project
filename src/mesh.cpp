#include "mesh.hpp"
#include <cmath>

namespace cc {
void Mesh::vertex(V p,V n,V c,Material mat) {
    ((mat == Glass || mat == MirrorMetal || mat == LensGlass || mat == FilterGlassA || mat == FilterGlassB) ? glass : solid).push_back({p,n,c,float(mat)});
}
void Mesh::tri(V a,V b,V c,V color,Material mat) {
    V n = glm::cross(b-a,c-a);
    if (glm::dot(n,n)<1e-18f) return;
    n=glm::normalize(n);
    for (V p : {a,b,c}) vertex(p,n,color,mat);
}
void Mesh::quad(V a,V b,V c,V d,V color,Material mat) {
    tri(a,b,c,color,mat);
    tri(a,c,d,color,mat);
}
void Mesh::box(V p,V size,V color,Material mat,float yaw) {
    V axis(std::cos(yaw),0,std::sin(yaw));
    V x=axis*(size.x*.5f), y(0,size.y*.5f,0), z=V(-axis.z,0,axis.x)*(size.z*.5f);
    for (float t : {-1.f,1.f}) {
        V a=p+x*t,b=p+y*t,c=p+z*t;
        quad(a-y-z,a+y-z,a+y+z,a-y+z,color,mat);
        quad(b-x-z,b+x-z,b+x+z,b-x+z,color,mat);
        quad(c-x-y,c+x-y,c+x+y,c-x+y,color,mat);
    }
}
static V basis(V n) {
    return glm::normalize(glm::cross(n,std::abs(n.y)<.9f ? V(0,1,0) : V(1,0,0)));
}
static V radial(V x,V y,int i,int count) {
    float a = 2*pi*i/count;
    return x*std::cos(a)+y*std::sin(a);
}
void Mesh::rod(V a,V b,float r,V c,Material mat,int sides) {
    if (glm::length(b-a)<1e-7f) return;
    V n=glm::normalize(b-a),x=basis(n),y=glm::cross(n,x);
    V prev=x;
    for (int i=1;i<=sides;++i) {
        V next=radial(x,y,i,sides),p=prev*r,q=next*r;
        vertex(a+p,prev,c,mat); vertex(a+q,next,c,mat); vertex(b+p,prev,c,mat);
        vertex(b+p,prev,c,mat); vertex(a+q,next,c,mat); vertex(b+q,next,c,mat);
        tri(a,a+q,a+p,c,mat); tri(b,b+p,b+q,c,mat);
        prev=next;
    }
}
// 以相邻两圈顶点组成曲面，用解析法线实现平滑镜面高光。
template<class F> static void surface(Mesh& m,int cols,int rows,V c,Material mat,F point) {
    std::vector<std::pair<V,V>> strip(cols+1);
    for (int j=0;j<=rows;++j) {
        std::pair<V,V> last{};
        for (int i=0;i<=cols;++i) {
            auto p=point(i,j);
            if (i && j)
                for (auto v : {last,strip[i-1],strip[i], last,strip[i],p})
                    m.vertex(v.first,v.second,c,mat);
            if (i) strip[i-1]=last;
            last=p;
        }
        strip[cols]=last;
    }
}
void Mesh::ring(V center,V normal,float radius,float width,V color,Material mat,int sides) {
    V n=glm::normalize(normal),x=basis(n),y=glm::cross(n,x);
    surface(*this,sides,6,color,mat,[&](int i,int j) {
        V r=radial(x,y,i,sides),s=radial(r,n,j,6);
        return std::make_pair(center+radius*r+width*s,s);
    });
}
void Mesh::ball(V center,V radii,V color,Material mat,int sides) {
    int rows=sides/2;
    surface(*this,sides,rows,color,mat,[&](int i,int j) {
        float a=pi*(float(j)/rows-.5f);
        V r=radial({1,0,0},{0,0,1},i,sides)*std::cos(a)+V(0,std::sin(a),0);
        return std::make_pair(center+r*radii,glm::normalize(r/radii));
    });
}
} // namespace cc



