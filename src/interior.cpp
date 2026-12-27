#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace cc {
namespace {

constexpr float tau = 6.283185307f;
const V gold{.79f, .56f, .28f}, bronze{.48f, .31f, .17f}, ivory{.89f, .77f, .52f};
const V iron{.19f, .23f, .24f}, ink{.074f, .093f, .113f}, oak{.33f, .18f, .112f};
const V jade{.084f, .204f, .205f}, lamp{1.0f, .79f, .48f};
const std::array<V,3> channel{{{1,.16f,.10f}, {.14f,1,.42f}, {.16f,.51f,1}}};

// 用固定序列给石材和书脊配色，重置时陈设不变。
struct Sequence {
    std::uint32_t seed = 703;
    float next() {
        seed = 1664525u * seed + 1013904223u;
        return float(seed >> 8) / 16777216.f;
    }
};

// 墙面局部坐标 (水平, 高度, 向房间内的进深)，四面墙共用一组造型函数。
struct Wall {
    Mesh& m;
    V origin, right, inward;

    V world(V p) const { return origin + right*p.x + V(0,p.y,0) + inward*p.z; }
    void block(V center, V size, V color, Material mat) const {
        if (right.z != 0) std::swap(size.x, size.z);
        m.box(world(center), size, color, mat);
    }
    void tube(V a, V b, float radius, V color, Material mat=Brass, int sides=10) const {
        m.rod(world(a), world(b), radius, color, mat, sides);
    }
    void surround(V p, float width, float height, float strip, float depth,
                  V color, Material mat=Brass) const {
        for (float s : {-1.f, 1.f}) {
            block(p + V(0,s*(height-strip)/2,0), {width,strip,depth}, color, mat);
            block(p + V(s*(width-strip)/2,0,0), {strip,height-2*strip,depth}, color, mat);
        }
    }
    // 墙面刻线都在局部 XY 平面，用四边形描线，避免细刻度生成大量圆柱。
    void stroke(V a, V b, float width, V color, Material mat=Brass) const {
        V n = glm::normalize(V(a.y-b.y,b.x-a.x,0)) * (width*.5f);
        m.quad(world(a-n), world(b-n), world(b+n), world(a+n), color, mat);
    }
    void arc(V p, float radius, float width, V color, float first=0, float last=tau,
             int steps=64) const {
        auto point = [&](float a, float dr) {
            return world(p + V(std::cos(a),std::sin(a),0) * (radius+dr*width*.5f));
        };
        for (int i=0; i<steps; ++i) {
            float a = first + (last-first)*i/steps;
            float b = first + (last-first)*(i+1)/steps;
            m.quad(point(a,-1),point(a,1),point(b,1),point(b,-1),color,Brass);
        }
    }
};

// 石砌墙身、深色木护墙、通长铜管与挂灯壁柱。墙面与光路的边界共面。
void masonry(const Wall& w, float left, float right, float bottom=0) {
    float mid = (left+right)*.5f, span = right-left;
    float start = std::max(bottom,1.04f);
    Sequence seq;
    w.block({mid,(4.8f+start)*.5f,-.035f},{span,4.8f-start,.022f},ink,Stone);
    for (int row=0; row<10; ++row) {
        float y0=std::max(start,1.04f + row*.376f), y1=1.04f+(row+1)*.376f;
        if (y1-y0 < .03f) continue;
        float x = left;
        while (x < right-.001f) {
            float step = (x==left && row%2) ? .47f : .88f + .19f*seq.next();
            float end = (x+step > right-.22f) ? right : x+step;
            V shade = V(.314f,.337f,.35f)*(.78f+.32f*seq.next());
            w.block({(x+end)*.5f,(y0+y1)*.5f,-.015f},
                    {end-x-.012f,y1-y0-.012f,.03f},shade,Stone);
            x=end;
        }
    }
    if (bottom==0) {
        w.block({mid,.52f,.012f},{span,1.04f,.065f},oak*.55f,Wood);
        int panels = std::max(1,int(span/.8f+.5f));
        for (int i=0; i<panels; ++i) {
            float x = left+(i+.5f)*(span/panels);
            w.surround({x,.55f,.052f},span/panels-.06f,.68f,.039f,.026f,oak,Wood);
        }
        w.block({mid,.08f,.056f},{span,.16f,.095f},iron,Steel);
        w.block({mid,1.f,.065f},{span,.095f,.115f},oak,Wood);
        w.block({mid,.944f,.095f},{span,.016f,.057f},gold,Brass);
    }
    w.block({mid,4.66f,.067f},{span,.28f,.15f},iron,Steel);
    w.block({mid,4.53f,.115f},{span,.04f,.088f},gold,Brass);
    for (float y : {4.24f,4.38f}) {
        w.tube({left,y,.052f},{right,y,.052f},.044f,bronze);
        for (float x=left+.46f; x<right-.07f; x+=1.26f)
            w.tube({x,y,.052f},{x+.057f,y,.052f},.056f,gold);
    }
}

void pilaster(const Wall& w, float x) {
    w.block({x,2.4f,.077f},{.33f,4.8f,.15f},iron,Steel);
    for (float d : {-.123f,.123f})
        w.block({x+d,2.3f,.153f},{.019f,3.96f,.018f},bronze,Brass);
    for (float y : {.23f,4.39f}) {
        w.block({x,y,.112f},{.43f,.46f,.204f},iron,Steel);
        w.block({x,y+.143f,.13f},{.41f,.04f,.18f},gold,Brass);
        w.block({x,y-.143f,.13f},{.41f,.04f,.18f},bronze,Brass);
    }
    w.block({x,2.55f,.162f},{.206f,.842f,.03f},bronze,Brass);
    w.block({x,2.55f,.185f},{.146f,.642f,.052f},lamp,Glow);
    for (float y : {2.20f,2.90f})
        w.block({x,y,.185f},{.235f,.069f,.07f},gold,Brass);
    for (float dx : {-.058f,.058f})
        w.block({x+dx,2.55f,.212f},{.009f,.643f,.008f},bronze,Brass);
    w.block({x,2.55f,.212f},{.177f,.017f,.011f},bronze,Brass);
}

void library(const Wall& w, float x, float width, int rows) {
    const V spines[] = {{.21f,.27f,.25f},{.46f,.19f,.115f},{.39f,.26f,.18f},
                       {.21f,.26f,.35f},{.3f,.16f,.14f},{.62f,.41f,.21f}};
    Sequence seq{std::uint32_t(1000+59*x)};
    constexpr float base=1.13f, spacing=.467f;
    float y=base+spacing*rows*.5f;
    w.block({x,y,.017f},{width,spacing*rows,.043f},ink,Wood);
    w.surround({x,y,.107f},width,spacing*rows+.105f,.075f,.21f,oak,Wood);
    for (int r=0; r<rows; ++r) {
        float h=base+spacing*r;
        if (r>0) w.block({x,h,.1f},{width-.15f,.038f,.20f},oak,Wood);
        float l=x-width*.5f+.093f;
        while (l < x+width*.5f-.202f) {
            float a=.048f+.056f*seq.next(), b=.254f+.146f*seq.next();
            float d=.111f+.023f*seq.next();
            V color=spines[int(seq.next()*6)];
            w.block({l+a*.5f,h+.02f+b*.5f,d},{a,b,.119f},color,Wood);
            w.block({l+a*.5f,h+b-.044f,d+.061f},{a*.8f,.015f,.004f},gold,Brass);
            l += a+.006f;
            if (seq.next()<.066f) l+=.116f;
        }
    }
}

// 黄铜嵌线星盘。表盘和星轨只是墙面雕饰，无自发光材质。
void astrolabe(const Wall& w) {
    const float x=-2.075f, y=2.62f;
    const V c{x,y,.091f};
    w.block({x,y,.031f},{4.63f,2.76f,.071f},jade*.72f,Steel);
    w.surround({x,y,.077f},4.76f,2.86f,.095f,.094f,oak,Wood);
    w.surround({x,y,.109f},4.61f,2.71f,.024f,.04f,gold);
    w.surround({x,y,.078f},4.39f,2.49f,.012f,.012f,bronze);
    w.arc(c,1.11f,.019f,gold);
    w.arc(c,.965f,.013f,gold);
    w.arc(c,.734f,.008f,bronze);
    for (int i=0; i<96; ++i) {
        float a=i*tau/96;
        V dir{std::cos(a),std::sin(a),0};
        w.stroke(c+dir*(i%4 ? 1.048f : .99f),c+dir*1.09f,.011f,gold);
    }
    for (float s : {-1.f,1.f}) {
        // 旋转椭圆的长轴，两枚偏心铆钉代表行星。
        auto orbit = [&](float a) {
            float u=.939f*std::cos(a), v=.319f*std::sin(a);
            return c + V(.87f*u-.5f*s*v,.5f*s*u+.87f*v,.018f*s);
        };
        for (int i=0; i<72; ++i)
            w.stroke(orbit(i*tau/72),orbit((i+1)*tau/72),.017f,gold);
        w.m.ball(w.world(orbit(1.16f+s*1.2f)),{.059f,.059f,.059f},ivory,Brass);
        V pin = c+V(1.61f*s,0,0);
        w.arc(pin,.231f,.017f,gold);
        w.arc(pin,.300f,.007f,bronze);
        for (int i=0; i<8; ++i) {
            V t(std::cos(i*tau/8),std::sin(i*tau/8),0);
            w.stroke(pin-t*.045f,pin+t*(i%2 ? .12f : .185f),.027f,gold);
        }
        for (float side : {-1.f,1.f}) {
            V knee=pin+V(0,.78f*side,0);
            w.stroke(pin+V(0,.34f*side,0),knee,.014f,bronze);
            w.stroke(knee,knee+V(-.38f*s,.32f*side,0),.014f,bronze);
            w.stroke(knee,knee+V( .38f*s,.32f*side,0),.014f,bronze);
        }
    }
    w.tube(c,c+V(0,0,.093f),.127f,gold,Brass,24);
    w.arc(c,.189f,.018f,gold);
}

void gauges(const Wall& w, float x) {
    w.block({x,2.51f,.044f},{.91f,2.41f,.11f},jade,Steel);
    w.surround({x,2.51f,.109f},.94f,2.45f,.045f,.048f,bronze);
    for (int i=0; i<3; ++i) {
        V p{x,1.76f+.75f*i,.171f};
        w.tube(p-V(0,0,.084f),p,.301f,bronze,Brass,32);
        w.tube(p,p+V(0,0,.009f),.268f,ivory,Matte,32);
        p.z=.184f;
        for (int t=0;t<=20;++t) {
            float a=tau*(.625f-.75f*t/20);
            V d{std::cos(a),std::sin(a),0};
            w.stroke(p+.227f*d,p+(t%5?.193f:.163f)*d,.014f,ink,Matte);
        }
        float a=.61f+i*.93f;
        V d{std::cos(a),std::sin(a),0};
        p.z=.189f;
        w.stroke(p-.067f*d,p+.201f*d,.019f,{.37f,.054f,.05f},Matte);
        w.tube(p,p+V(0,0,.021f),.033f,ink,Steel);
    }
}

// 带圆拱与窗棂的磨砂窗。冷色调的窗格与室内暖光区分。
void window(const Wall& w,float x) {
    const V p{x,3.20f,.045f};
    const V blue{.18f,.29f,.362f};
    w.block({x,2.21f,.027f},{1.54f,1.98f,.048f},blue,WindowPane);
    w.tube({x,3.20f,.004f},p,.77f,blue,WindowPane,48);
    for (float side : {-1.f,1.f}) {
        w.block({x+.79f*side,2.21f,.075f},{.11f,1.98f,.102f},iron,Steel);
        w.block({x+.694f*side,2.21f,.076f},{.024f,1.98f,.06f},bronze,Brass);
        w.block({x+.239f*side,2.21f,.059f},{.046f,1.98f,.039f},ink,Steel);
    }
    for(int i=0;i<7;++i) {
        float a=i*tau/12;
        V dir{std::cos(a),std::sin(a),0};
        w.stroke({x,3.2f,.064f},V(x,3.2f,.064f)+dir*.722f,.031f,ink,Steel);
    }
    w.arc({x,3.20f,.108f},.79f,.11f,iron,0,tau/2,36);
    w.arc({x,3.20f,.106f},.694f,.024f,bronze,0,tau/2,36);
    for(int i=1;i<=4;++i)
        w.block({x,1.22f+i*.495f,.081f},{1.55f,.047f,.035f},iron,Steel);
    w.block({x,1.21f,.082f},{1.80f,.112f,.165f},bronze,Brass);
}

void floorTiles(Mesh& m) {
    m.box({0,-.09f,.25f},{12,.14f,10.5f},ink,Tile);
    Sequence seq;
    for (int i=0;i<16;++i) for(int j=0;j<14;++j){
        float x=-5.625f+i*.75f, z=-4.625f+j*.75f;
        float tone=((i+j)%2 ? .96f:.81f)+.08f*seq.next();
        m.box({x,-.018f,z},{.742f,.036f,.742f},V(.27f,.292f,.31f)*tone,Tile);
    }
    for (float gap : {.35f,.41f}) {
        for (float side : {-1.f,1.f}) {
            m.box({.435f+side*(3.285f+gap),.0004f,.55f},{.018f,.001f,6.2f+2*gap},bronze,Brass);
            m.box({.435f,.0004f,.55f+side*(3.1f+gap)},{6.57f+2*gap-.018f,.001f,.018f},bronze,Brass);
        }
    }
}

// 实验台边缘与碰撞体重合，台面高 0.88 m；网格与世界坐标对齐。
void bench(Mesh& m) {
    constexpr float cx=.435f,cz=.55f;
    m.box({cx,.777f,cz},{6.57f,.193f,6.2f},oak,Wood);
    m.box({cx,.827f,cz},{6.575f,.017f,6.205f},gold,Brass);
    m.box({cx,.695f,cz},{6.577f,.026f,6.207f},bronze,Brass);
    m.box({cx,.865f,cz},{6.383f,.03f,6.016f},{.107f,.176f,.188f},Cloth);
    m.box({cx,.514f,cz},{6.27f,.334f,5.91f},oak*.7f,Wood);
    m.box({cx,.351f,cz},{6.31f,.031f,5.94f},bronze,Brass);
    for (float sx : {-1.f,1.f}) for (float sz : {-1.f,1.f}) {
        float x=cx+sx*2.978f, z=cz+sz*2.793f;
        m.box({x,.339f,z},{.398f,.678f,.398f},oak,Wood);
        m.box({x,.067f,z},{.445f,.134f,.445f},iron,Steel);
        m.box({x,.125f,z},{.456f,.029f,.456f},gold,Brass);
        m.box({x,.596f,z},{.438f,.068f,.438f},bronze,Brass);
        m.box({cx+sx*3.167f,.875f,cz+sz*3.049f},{.22f,.012f,.078f},gold,Brass);
        m.box({cx+sx*3.234f,.875f,cz+sz*2.933f},{.079f,.012f,.154f},gold,Brass);
        for (float d : {.055f,.172f}) {
            V screw{cx+sx*(3.285f-d),.881f,cz+sz*3.049f};
            m.rod(screw,screw+V(0,.004f,0),.012f,iron,Steel);
        }
    }
    for(float s : {-1.f,1.f}) {
        m.box({cx+s*3.185f,.877f,cz},{.022f,.009f,6.028f},gold,Brass);
        m.box({cx,.877f,cz+s*3.004f},{6.35f,.009f,.022f},gold,Brass);
    }
    for (int i=-53; i<=70; ++i) {
        float len = i%10==0 ? .085f : (i%5==0 ? .059f : .032f);
        m.box({i*.05f,.8806f,3.54f-len*.5f},{.005f,.001f,len},gold,Brass);
        if (i>=-47 && i<=69)
            m.box({-2.735f+len*.5f,.8806f,i*.05f},{len,.001f,.005f},gold,Brass);
    }
}

// 门楣三枚指示灯使用独立的字母铭牌，颜色之外也能认出各路。
void legend(const Wall& w, int band, V p) {
    auto line=[&](float x0,float y0,float x1,float y1) {
        w.stroke(p+V(x0,y0,0)*.042f,p+V(x1,y1,0)*.042f,.017f,ivory,Glow);
    };
    line(-1,1.5f,-1,-1.5f);
    line(-1,1.5f,.9f,1.5f);
    line(1,0,band==1 ? 0.f:-1.f,0);
    if (band!=1) line(.94f,1.5f,.94f,0);
    if (band!=0) {
        line(.94f,0,.94f,-1.5f);
        line(-1,-1.5f,1,-1.5f);
    } else line(0,0,1,-1.5f);
}

void doorway(const Wall& w) {
    // 门扇藏入墙中，门外只有一段背光的门洞，通行判定在 Game::walk。
    w.block({2.5f,1.42f,-2.86f},{2.47f,2.92f,.11f},{1,.88f,.67f},Glow);
    w.block({2.5f,-.054f,-1.4f},{2.44f,.108f,2.84f},bronze,Brass);
    w.block({2.5f,2.92f,-1.4f},{2.44f,.18f,2.84f},iron,Steel);
    for (float s : {-1.f,1.f}) {
        w.block({2.5f+1.27f*s,1.42f,-1.54f},{.14f,2.84f,2.54f},oak,Wood);
        w.block({2.5f+1.35f*s,1.48f,.052f},{.30f,2.96f,.248f},iron,Steel);
        w.block({2.5f+1.245f*s,1.44f,.146f},{.086f,2.88f,.11f},gold,Brass);
        w.block({2.5f+1.426f*s,1.44f,.168f},{.026f,2.88f,.045f},bronze,Brass);
        for (float y : {.16f,2.67f,3.24f})
            w.block({2.5f+1.35f*s,y,.098f},{.36f,.218f,.228f},bronze,Brass);
        for(float z : {-.49f,-1.06f,-1.63f,-2.2f}) {
            w.block({2.5f+1.17f*s,1.4f,z},{.083f,2.8f,.125f},gold,Brass);
            w.block({2.5f+1.127f*s,1.4f,z},{.015f,2.66f,.068f},lamp,Glow);
        }
    }
    w.block({2.5f,3.154f,.062f},{3.02f,.706f,.184f},jade*.73f,Steel);
    w.surround({2.5f,3.15f,.144f},3.02f,.715f,.063f,.096f,gold);
    w.block({2.5f,3.551f,.106f},{3.14f,.082f,.214f},bronze,Brass);
    for(int i=0; i<3; ++i) {
        float x=2.f+.5f*i;
        w.tube({x,3.21f,.128f},{x,3.21f,.181f},.197f,gold,Brass,32);
        w.tube({x,3.21f,.181f},{x,3.21f,.195f},.154f,ink,Steel,32);
        legend(w,i,{x,2.977f,.168f});
    }
    for (float s : {-1.f,1.f}) {
        for (int i=0;i<3;++i) {
            float x=2.5f+s*(.865f+i*.147f);
            w.stroke({x,3.21f,.168f},{x+s*.156f,3.363f,.168f},.033f,bronze);
            w.stroke({x,3.21f,.168f},{x+s*.156f,3.057f,.168f},.033f,bronze);
        }
    }
}

void doorLeaf(const Wall& w, float sign, float opening) {
    float seam = 2.5f+sign*1.238f*opening;
    float x=seam+sign*.61f;
    w.block({x,1.412f,-.193f},{1.22f,2.824f,.116f},jade,Steel);
    w.surround({x,1.41f,-.123f},1.139f,2.674f,.053f,.037f,bronze);
    w.surround({x,1.41f,-.111f},.923f,2.46f,.023f,.038f,gold);
    for (float dy : {-.931f,.931f}) {
        w.block({x,1.41f+dy,-.111f},{.793f,.475f,.051f},iron,Steel);
        for (int i=-2;i<=2;++i)
            w.block({x+i*.142f,1.41f+dy,-.083f},{.036f,.452f,.022f},bronze,Brass);
    }
    w.block({seam+.041f*sign,1.412f,-.106f},{.077f,2.823f,.064f},gold,Brass);
    // 两个半徽章与门扇一起平移，闭合时拼成完整的棱镜纹章。
    float start=sign<0 ? tau/4:-tau/4;
    V c{seam,1.41f,-.065f};
    w.arc(c,.619f,.056f,bronze,start,start+tau/2,36);
    w.arc(c,.495f,.018f,gold,start,start+tau/2,36);
    for(int i=-7;i<=7;++i) {
        V d{sign*std::cos(i*tau/32),std::sin(i*tau/32),0};
        w.stroke(c+d*.52f,c+d*.579f,.022f,gold);
    }
    w.stroke(c+V(0,.353f,0),c+V(sign*.322f,-.19f,0),.041f,gold);
    w.stroke(c+V(0,-.19f,0),c+V(sign*.337f,-.19f,0),.041f,gold);
}

// 从接收板沿实验台侧面进入地槽，再沿墙角接到门楣。关闭时保留暗色铜线。
void conduit(Mesh& m, int band, bool on) {
    constexpr float receiverZ[]={2.407122f,2.633117f,2.981964f};
    float z=receiverZ[band], x=4.58f+.076f*band;
    float rear=-4.844f+band*.024f, top=3.97f-.105f*band, bulb=2+.5f*band;
    const V path[]={{3.50f,.896f,z},{3.729f,.896f,z},{3.729f,.017f,z},
                    {x,.017f,z},{x,.017f,rear},{x,top,rear},
                    {bulb,top,rear},{bulb,3.565f,rear}};
    for(int j=0; j<7; ++j)
        m.rod(path[j],path[j+1],.014f,on ? channel[band]:bronze,on ? Glow:Brass,8);
}

} // namespace

void buildRoom(Mesh& m) {
    floorTiles(m);
    bench(m);
    const Wall front{m,{0,0,-5},{1,0,0},{0,0,1}};
    masonry(front,-6,1.3f);
    masonry(front,3.7f,6);
    masonry(front,1.3f,3.7f,2.80f);
    for(float x : {-4.9f,.75f,4.25f}) pilaster(front,x);
    astrolabe(front);
    gauges(front,5.312f);
    doorway(front);
    for(float s : {-1.f,1.f}) {
        const Wall flank{m,{6*s,0,.25f},{0,0,s},{-s,0,0}};
        masonry(flank,-5.25f,5.25f);
        for (float t : {-4.f,0.f,4.f}) pilaster(flank,t);
        window(flank,-2.f);
        library(flank,2.f,2.94f,6);
    }
    const Wall back{m,{0,0,5.5f},{-1,0,0},{0,0,-1}};
    masonry(back,-6,6);
    for(float x : {-4.9f,0.f,4.9f}) pilaster(back,x);
    for(float x : {-2.45f,2.45f}) {
        window(back,x);
        gauges(back,x+1.53f);
        gauges(back,x-1.53f);
    }
}

void buildCeiling(Mesh& m) {
    m.box({0,4.879f,.25f},{12,.16f,10.5f},ink,Stone);
    for(int i=-2; i<=2; ++i) {
        m.box({2.f*i,4.727f,.25f},{.187f,.146f,10.5f},oak,Wood);
        m.box({2.f*i,4.65f,.25f},{.048f,.026f,10.5f},bronze,Brass);
        m.box({0,4.705f,2.f*i+.25f},{12,.202f,.224f},oak,Wood);
    }
    for(V p : {V(-1.60f,3.43f,-1.28f),V(1.85f,3.43f,1.45f)}) {
        m.box(p+V(0,.127f,0),{1.93f,.188f,.369f},bronze,Brass);
        m.box(p+V(0,.226f,0),{1.76f,.086f,.247f},iron,Steel);
        m.box(p,{1.81f,.103f,.307f},lamp,Glow);
        for(float d : {-.66f,.66f}) {
            m.rod(p+V(d,.193f,0),p+V(d,1.37f,0),.022f,gold,Brass);
            m.box(p+V(d,.068f,0),{.036f,.26f,.40f},gold,Brass);
        }
    }
}

void buildDoor(Mesh& m, float open, const std::array<bool,3>& lights, bool tutorial) {
    const Wall wall{m,{0,0,-5},{1,0,0},{0,0,1}};
    doorLeaf(wall,1,open);
    doorLeaf(wall,-1,open);
    for(int i=0;i<3;++i) {
        bool on = !tutorial && lights[i];
        V color = on ? channel[i] : .37f*channel[i];
        wall.tube({2+.5f*i,3.21f,.188f},{2+.5f*i,3.21f,.216f},.127f,color,Glow,32);
        if (!tutorial) conduit(m,i,on);
    }
}

} // namespace cc


