#include "render.hpp"
#include <cmath>

namespace cc {
namespace {
const V brass(.86f,.64f,.32f),bronze(.47f,.29f,.14f),steel(.18f,.22f,.24f),black(.04f,.05f,.06f);
const V warm(1,.74f,.32f),ice(.39f,.8f,.96f),white(1,.97f,.86f),up(0,1,0),X(1,0,0),Z(0,0,1);
const V rgb[]={{1,.16f,.12f},{.13f,1,.50f},{.18f,.56f,1}};
void dial(Mesh& m,Vec center,float r,double angle,bool selected) {
    V p=world(center,.881f);
    m.rod(p,p+.042f*up,r,steel,Steel,64);
    m.rod(p+.042f*up,p+.059f*up,r-.07f,bronze,Brass,64);
    m.ring(p+.043f*up,up,r-.01f,.008f,brass,Brass);
    m.ring(p+.060f*up,up,r-.114f,.006f,brass,Brass);
    for(int i=0;i<120;++i) {
        V dir=world(u(3*i),0);
        V a=p+dir*(r-.022f)+.043f*up;
        m.rod(a,a-dir*(i%5 ? .017f:.043f),i%5 ? .0015f:.003f,brass,Brass,4);
    }
    V n=world(u(angle),0);
    m.rod(p+.064f*up+n*(r-.16f),p+.064f*up+n*(r-.016f),.009f,warm,Glow);
    if (!selected) return;
    for (int i=-26;i<26;++i) {
        auto point=[&](int j){return p+up*.01f+world(u(angle+3*j),0)*(r+.055f);};
        m.rod(point(i),point(i+1),.006f,warm,Glow,6);
        if(i==-26||i==25) m.ball(point(i),V(.019f),warm,Glow);
    }
}
void mirror(Mesh& m,const Game& g) {
    const Scene& s=g.scene;
    dial(m,s.mirrorCenter,.46f,s.params.mirror,g.selected==Kind::Mirror);
    V c=world(s.mirrorCenter), n=world(s.mirrorNormal,0),t=world(perp(s.mirrorNormal),0);
    float yaw=float(angle(perp(s.mirrorNormal))*pi/180);
    float w=float(s.mirrorHalf);
    m.quad(c-t*w-up*.19f,c+t*w-up*.19f,c+t*w+up*.19f,c-t*w+up*.19f,V(.91f,.97f,.99f),MirrorMetal);
    for(float side:{-1.f,1.f}) {
        m.box(c+up*side*.20f,{2*w+.05f,.024f,.048f},brass,Brass,yaw);
        V a=c+side*(w+.017f)*t;
        m.rod(a-.207f*up,a+.217f*up,.024f,brass,Brass);
        m.rod(a-.19f*up,a-.074f*up,.036f,steel,Steel);
        m.ball(a+.222f*up,V(.032f),brass,Brass);
        m.rod(a-n*.048f,a+n*.048f,.036f,bronze,Brass);
    }
    m.box(c+up*.215f,{2*w-.03f,.003f,.012f},ice*.72f,Glow,yaw);
}
void prism(Mesh& m,const Game& g) {
    const auto& s=g.scene;
    dial(m,s.prismCenter,.746f,s.params.prism,g.selected==Kind::Prism);
    for(int i=0;i<3;++i) {
        Vec a=s.prism[i],b=s.prism[(i+1)%3];
        V p=world(a,prismLow),q=world(b,prismLow),r=world(b,prismHigh),t=world(a,prismHigh);
        m.quad(p,q,r,t,ice,Glass);
        m.rod(p,q,.012f,brass,Brass);
        // 棱线用着色器的窄倒角拾取真实反射，去掉自发光描边。
        m.rod(p,p+.064f*up,.026f,brass,Brass);
    }
    auto v=s.prism;
    for (float h:{prismLow,prismHigh})
        m.tri(world(v[0],h),world(v[1],h),world(v[2],h),ice,Glass);
}
void lens(Mesh& m,const Game& g) {
    const Scene& s=g.scene;
    V a=world(s.lensAxis,0),c=world(s.lensCenter),t=world(perp(s.lensAxis),0);
    V base=world(s.lensCenter-s.lensAxis*s.params.lens,.92f);
    float yaw=float(angle(s.lensAxis)*pi/180);
    m.box(base-a*.15f,{1.14f,.074f,.33f},steel,Steel,yaw);
    for(float side:{-1.f,1.f}) {
        V p=base+t*(.116f*side)+.045f*up;
        m.rod(p-a*.695f,p+a*.395f,.017f,brass,Brass);
        if (g.selected==Kind::Lens)
            m.rod(p-a*.695f+.062f*side*t,p+a*.395f+.062f*side*t,.005f,warm,Glow);
    }
    for(int i=-65;i<=35;i++) {
        V p=base+.01f*i*a+.04f*up;
        m.rod(p-t*.09f,p-t*(i%5?.065f:.033f),.002f,brass,Brass,4);
    }
    m.box(c-.159f*up,{.138f,.045f,.285f},brass,Brass,yaw);
    m.rod(c-.14f*up,c-.071f*up,.032f,bronze,Brass);
    float r=float(s.lensRadius);
    m.ring(c,a,r+.012f,.012f,brass,Brass);
    m.ring(c,a,r+.032f,.006f,bronze,Brass);
    // 单层薄透镜的光学平面。给曲面外观单独计算法线，避免进出两次折光。
    auto rim=[&](int i){
        float theta=2*pi*i/80;
        return c+r*(t*std::cos(theta)+up*std::sin(theta));
    };
    for(int i=0;i<80;++i) m.tri(c,rim(i),rim(i+1),ice,LensGlass);
    for(float side:{-1.f,1.f})
        m.ring(c+.009f*side*a,a,r+.008f,.0013f,ice*.75f,Glow,80);
    m.rod(c+.083f*up,c+.126f*up,.017f,brass,Brass);
    m.rod(c+.126f*up,c+.142f*up,.03f,steel,Steel);
    // 滑块两侧的游标指向同一镜心，便于在三维视图中找准可拖动位置。
    for (float sign : {-1.f,1.f}) {
        V mark=c+t*sign*.185f-.139f*up;
        m.rod(mark-t*sign*.088f,mark,.019f,steel,Steel);
        m.rod(mark,mark+.026f*up,.039f,brass,Brass);
        m.rod(mark+.026f*up,mark+.029f*up,.023f,ice,Glow);
    }
}
// 滤轮轴平行 Z。四个圆形玻璃孔围绕轮毂分布，转到指针下的孔与发射光轴重合。
void wheel(Mesh& m,const Game& g,int index) {
    const auto& s=g.scene;
    const auto mat=index?FilterGlassB:FilterGlassA;
    const bool active=g.selected==(index?Kind::FilterB:Kind::FilterA);
    const V hub=world(s.wheels[index]);
    const V base=world(s.wheels[index],.899f);
    const V toBeam=world(s.filterCenter(index))-hub;
    const float radius=float(s.filterRadius);
    m.box(base,{.28f,.038f,.16f},steel,Steel);
    m.box(base+.021f*up,{.252f,.006f,.14f},brass,Brass);
    m.rod(base-.045f*Z,hub-.045f*Z,.024f,bronze,Brass,20);
    m.rod(hub-.075f*Z,hub+.037f*Z,.045f,steel,Steel,32);
    m.rod(hub+.037f*Z,hub+.045f*Z,.035f,brass,Brass,32);
    m.rod(hub+.045f*Z,hub+.051f*Z,.018f,bronze,Brass,8);
    m.ring(hub,Z,.237f,.009f,brass,Brass,72);
    m.ring(hub,Z,.226f,.006f,steel,Steel,72);
    if(active) m.ring(hub+.008f*Z,Z,.238f,.0028f,warm*.83f,Glow,72);
    for(int slot=0;slot<4;slot++) {
        float angle=(slot-s.params.filters[index])*.5f*pi;
        V dir=glm::normalize(toBeam)*std::cos(angle)+glm::cross(Z,glm::normalize(toBeam))*std::sin(angle);
        V center=hub+dir*glm::length(toBeam);
        V tint(float(transmission(slot,0)),float(transmission(slot,1)),float(transmission(slot,2)));
        m.rod(hub+.041f*dir,center-dir*(radius+.002f),.009f,brass,Brass);
        m.ring(center,Z,radius+.006f,.0065f,brass,Brass,40);
        m.ring(center+.003f*Z,Z,radius+.0015f,.0017f,steel,Steel,40);
        // 玻璃顶点保存线性透过率，反射和透射着色使用相同的波段数据。
        auto rim=[&](int i){float t=i*pi/20;return center+(radius+.001f)*(std::cos(t)*X+std::sin(t)*up);};
        for(int j=0;j<40;j++) m.tri(center,rim(j),rim(j+1),tint,mat);
        m.ball(hub+dir*.069f+.011f*Z,V(.009f),glm::sqrt(tint)*.78f,Glow,10);
        V diagonal=glm::normalize(dir+glm::cross(Z,dir));
        m.rod(hub+diagonal*.042f,hub+diagonal*.228f,.0065f,bronze,Brass);
        m.ball(hub+diagonal*.229f+.008f*Z,V(.008f),brass,Brass,8);
    }
    // 固定的指针标出当前光轴入口，颜色顺序总以经过此孔的玻璃为准。
    V q=hub+toBeam;
    for(float sign:{-1.f,1.f}) {
        V a=q+sign*.089f*up+.013f*Z;
        m.tri(a+.011f*X,a-.011f*X,a-sign*.016f*up,active?warm:brass,active?Glow:Brass);
    }
}
void emitter(Mesh& m,const Scene& s) {
    V c=world(s.source);
    m.box(c-.16f*up-.185f*Z,{.39f,.21f,.47f},steel,Steel);
    m.rod(c-.43f*Z,c-.01f*Z,.14f,steel,Steel,32);
    for(float d:{.03f,.08f,.29f,.34f,.39f})
        m.rod(c-(d+.025f)*Z,c-d*Z,.157f,brass,Brass,32);
    m.rod(c-.014f*Z,c,.109f,black,Matte,32);
    m.rod(c,c+.003f*Z,.063f,white,Glow,32);
    m.ring(c,Z,.13f,.005f,warm,Glow);
    for(int i=0;i<6;++i) m.box(c+up*.14f-Z*(.11f+i*.029f),{.105f,.012f,.012f},brass,Brass);
}
void receiver(Mesh& m,const Game& g) {
    const Scene& s=g.scene;
    V a=world(s.panel.a),b=world(s.panel.b),c=(a+b)*.5f;
    float width=glm::length(b-a);
    m.box(c+X*.048f,{.096f,.44f,width},steel,Steel);
    for(float sign:{-1.f,1.f}) {
        m.box(c+sign*up*.22f+X*.052f,{.121f,.026f,width+.04f},brass,Brass);
        m.box(c+sign*Z*(width*.5f)+X*.056f,{.137f,.54f,.05f},brass,Brass);
    }
    for(int i=0;i<=int(width*50);++i) {
        V q=a+up*.22f+.053f*X+Z*(i*.02f);
        m.rod(q+up*.014f,q+up*.014f-X*(i%5?.02f:.05f),.002f,steel,Steel,4);
    }
    for(int i=0;i<s.holeCount;++i) {
        auto h=s.holes[i];
        V p=world(h.center),color=g.tutorial?warm:rgb[i];
        float r=float(h.radius);
        bool lit=g.tutorial ? g.targets[i] : g.result.lit(i);
        m.rod(p,p-.001f*X,r,black,Matte,36);
        m.ring(p-.002f*X,X,r+.002f,.002f,color,Glow);
        m.ring(p-.004f*X,X,g.tutorial?.151f:.092f,.007f,brass,Brass);
        V q=p+up*.232f+X*.048f;
        m.rod(q,q+.016f*up,.049f,brass,Brass,20);
        m.ball(q+up*.019f,{.037f,.028f,.037f},lit?color:color*.50f,lit?Glow:Matte);
        // 顶端标尺把孔心引到水平截面，便于从上方定位。
        m.rod(q-X*.049f,q-X*.103f,.006f,color,Glow);
    }
}

} // namespace
void instruments(Mesh& m,const Game& g) {
    emitter(m,g.scene); mirror(m,g); receiver(m,g);
    if(!g.tutorial && g.params.filtersEnabled) {wheel(m,g,0);wheel(m,g,1);}
    if (!g.tutorial) { prism(m,g); if(g.params.lensEnabled) lens(m,g); }
}
} // namespace cc




