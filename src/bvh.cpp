#include "bvh.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace cc {
namespace {

struct Bounds {
    V lo{std::numeric_limits<float>::max()}, hi{-std::numeric_limits<float>::max()};
    void expand(V p) { lo=glm::min(lo,p); hi=glm::max(hi,p); }
    void merge(const Bounds& b) { expand(b.lo); expand(b.hi); }
};

Bounds triangle(const Vertex* v) {
    Bounds box;
    for(int j=0;j<3;++j) box.expand(v[j].p);
    return box;
}

struct Builder {
    const std::vector<Vertex>& vertices;
    std::vector<int>& order;
    const std::vector<V>& centers;
    std::vector<glm::vec4>& dst;
    int cursor=0;

    Bounds emit(int begin,int end,int depth) {
        const int head=cursor;
        cursor+=2;
        const int count=end-begin;
        Bounds box;
        if(count<=4) {
            for(int i=begin;i<end;++i) {
                const Vertex* v=&vertices[3*order[i]];
                box.merge(triangle(v));
                const V color=v[0].color;
                dst[cursor++]={v[0].p,color.r};
                dst[cursor++]={v[1].p-v[0].p,color.g};
                dst[cursor++]={v[2].p-v[0].p,color.b};
                dst[cursor++]={v[0].normal,v[0].material};
                dst[cursor++]={v[1].normal,0.f};
                dst[cursor++]={v[2].normal,0.f};
            }
            dst[head]={box.lo-V(1e-5f),float(cursor)};
            dst[head+1]={box.hi+V(1e-5f),float(count)};
            return box;
        }
        int mid=(begin+end)/2;
        if(depth<24) {
            Bounds range;
            for(int i=begin;i<end;++i) range.expand(centers[order[i]]);
            int axis=0;
            for(int a=1;a<3;++a)
                if(range.hi[a]-range.lo[a]>range.hi[axis]-range.lo[axis]) axis=a;
            if(range.hi[axis]-range.lo[axis]>1e-7f) {
                const float split=(range.lo[axis]+range.hi[axis])*.5f;
                int l=begin,r=end;
                while(l<r) {
                    if(centers[order[l]][axis]<split) {++l;continue;}
                    --r;
                    std::swap(order[l],order[r]);
                }
                if(l>begin && l<end) mid=l;
            }
        }
        box=emit(begin,mid,depth+1);
        box.merge(emit(mid,end,depth+1));
        dst[head]={box.lo-V(1e-5f),float(cursor)};
        dst[head+1]={box.hi+V(1e-5f),-1.f};
        return box;
    }
};

} // namespace

void Bvh::build(const std::vector<Vertex>& vertices) {
    if(vertices.size()%3) throw std::invalid_argument("BVH requires complete triangles");
    if(vertices.empty()) {
        data={{0,0,0,2},{0,0,0,0}};
        return;
    }
    if(vertices.size()/3>(1u<<24)/10) throw std::length_error("BVH too large");
    const int count=int(vertices.size()/3);
    std::vector<int> order(count);
    std::vector<V> centers(count);
    for(int i=0;i<count;++i) {
        order[i]=i;
        const Bounds b=triangle(&vertices[3*i]);
        centers[i]=(b.lo+b.hi)*.5f;
    }
    Builder builder{vertices,order,centers,data};
    data.resize(10*count);
    builder.emit(0,count,0);
    data.resize(builder.cursor);
}

} // namespace cc