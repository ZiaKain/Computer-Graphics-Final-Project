#include "hud.hpp"
#include "glyphs.hpp"
#include <imgui.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace cc {
namespace {
using Color=ImU32;
const Color gold=IM_COL32(247,204,131,255),white=IM_COL32(246,245,230,255);
const Color grey=IM_COL32(179,201,201,255),teal=IM_COL32(121,237,201,255);
const Color bg=IM_COL32(10,21,26,235),line=IM_COL32(205,192,157,93);
const Color rgb[]={IM_COL32(255,110,94,255),IM_COL32(106,243,157,255),IM_COL32(107,183,255,255)};
const char* bands[]={"R","G","B"};
constexpr char brand[]="CHROMATIC CIPHER · 色谱密钥";
ImFont* body=nullptr;
ImFont* title=nullptr;

template<class... T> std::string fmt(const char* format,T... args) {
    char buf[256]; std::snprintf(buf,sizeof(buf),format,args...); return buf;
}
// 所有面板用逻辑坐标绘制，让准星、标签和三维拾取共用窗口的像素比例。
struct Canvas {
    ImDrawList* draw=ImGui::GetForegroundDrawList();
    ImVec2 size=ImGui::GetIO().DisplaySize;
    // 小窗口优先保留可读字号，同时保证两行键位说明有足够的逻辑宽度。
    float s=std::min({size.x/1120.f,size.y/700.f,std::max(1.f,std::min(size.x/1240.f,size.y/820.f))});
    float w=size.x/s,h=size.y/s;
    ImVec2 p(float x,float y) const {return {x*s,y*s};}
    void box(float x,float y,float width,float ht,Color c,float radius=5){
        draw->AddRectFilled(p(x,y),p(x+width,y+ht),c,radius*s);
    }
    void stroke(float x,float y,float u,float v,Color color,float width=1) {
        draw->AddLine(p(x,y),p(u,v),color,std::max(1.f,width*s));
    }
    void circle(float x,float y,float r,Color c) {draw->AddCircleFilled(p(x,y),r*s,c,24);}
    void panel(float x,float y,float width,float ht,Color border=line) {
        box(x,y+4,width,ht,IM_COL32(1,6,9,65),10);
        box(x,y,width,ht,bg,9);
        draw->AddRect(p(x,y),p(x+width,y+ht),border,s*9);
    }
    void text(float x,float y,const std::string& str,float px=17,Color c=white,float align=0,bool bold=false) {
        ImFont* f=bold?title:body;
        ImVec2 dim=f->CalcTextSizeA(px*s,1e5f,0,str.c_str());
        auto at=p(x,y);
        at.x-=align*dim.x;
        draw->AddText(f,px*s,at,c,str.c_str());
    }
    bool hover(float x,float y,float width,float ht) const {
        return ImGui::IsMouseHoveringRect(p(x,y),p(x+width,y+ht),false);
    }
    void meter(float x,float y,float width,double fraction,Color color) {
        box(x,y,width,6,IM_COL32(80,105,107,140),3);
        if(fraction>0) box(x,y,width*float(fraction),6,color,3);
    }
    void emblem(float x,float y) {
        stroke(x,y+25,x+15,y,gold,2);
        stroke(x+15,y,x+30,y+25,gold,2);
        stroke(x,y+25,x+30,y+25,gold,2);
        stroke(x-6,y+11,x+15,y+15,white,2);
        for(int i=0;i<3;++i) stroke(x+15,y+15,x+40,y+8+i*8,rgb[i],1.8f);
    }
};
const char* names[]={"平面镜","三棱镜","凸透镜","滤轮 A","滤轮 B"};
const char* glassName[]={"透明","青色","品红","黄色"};
const char* lightName[]={"无光","红光","绿光","黄光","蓝光","品红光","青光","白光"};
// 光谱按 R=1、G=2、B=4 合并。玻璃色、任务色与小图共用一套配色。
const Color lightColor[]={grey,rgb[0],rgb[1],IM_COL32(255,221,82,255),rgb[2],
                          IM_COL32(255,132,217,255),IM_COL32(93,240,251,255),white};
bool wheel(Kind k) {return k==Kind::FilterA || k==Kind::FilterB;}
int filterIndex(Kind k) {return k==Kind::FilterA?0:1;}
int spectrum(const Game& g) {
    int mask=0;
    for(int i=0;i<3;++i) if(g.result.through[i]>=threshold) mask|=1<<i;
    return mask;
}
Color glassColor(int index) {
    int mask=0;
    for(int i=0;i<3;++i) if(transmission(index,i)>=threshold) mask|=1<<i;
    return lightColor[mask];
}

std::string readout(const Game& g,Kind k) {
    if(wheel(k)) return glassName[g.params.filters[filterIndex(k)]];
    if(k==Kind::Lens) return fmt("%+.0f mm",g.params.lens*1000);
    return fmt("%+.2f°",k==Kind::Mirror?g.params.mirror:g.params.prism);
}

const char* hintText(const Game& g) {
    const char* guide[]={"白光需要先后扫过两个孔。","按住 E 转动镜面，用 Q 回转。","按 F 近看，按住 B 对比镜面反射。"};
    const char* puzzle[]={"转动镜面，让白光射入三棱镜。","调整棱镜，对准绿孔和蓝孔。","按 3 选中透镜，向接收板移动。"};
    if(g.params.filtersEnabled) {
        if(g.unlocked) return g.inspect?"按 Tab 回到房间，走向出口。":"绕过实验台，穿过出口。";
        if(g.hint==1) return "按 4 或 5 选滤轮，Q / E 换色。";
        if(g.hint==2) return "青滤红，品红滤绿，黄滤蓝。";
        if(spectrum(g)!=g.goal()) return "两块玻璃都能通过的光才能留下。";
        if(g.matchesGoal()) return "光谱与接收率都正确，保持不动。";
        if((g.goal()&1) && !g.result.lit(0)) return "光色正确，按 3 调透镜聚焦红光。";
        return "光色正确，检查镜面与棱镜方向。";
    }
    return g.tutorial?guide[g.hint-1]:puzzle[g.hint-1];
}

float extraHeight(const Game& g) {return g.params.filtersEnabled?39.f:0.f;}

void status(Canvas& c,const Game& g) {
    const bool challenge=g.params.filtersEnabled;
    int target=challenge?g.goal():7;
    c.panel(22,22,400,84+extraHeight(g));
    c.emblem(46,35);
    c.text(98,35,brand,19,white,0,true);
    std::string stage=challenge?fmt("滤色挑战   %d / %d",g.stage+1,int(filterSequence.size())):
                                   g.tutorial?"镜面引导":"三色门锁";
    c.text(41,72,stage,16,gold,0,true);
    float divider=challenge?167.f:124.f;
    c.stroke(divider,73,divider,91,line);
    std::string goal;
    if(g.tutorial) goal=g.targets[0]?"继续转动镜面，照亮目标 II":"转动镜面，让白光照亮目标 I";
    else if(g.unlocked) goal=g.inspect?"门已解锁，按 Tab 返回房间":"绕过实验台，穿过出口";
    else if(challenge) {
        int actual=spectrum(g);
        c.text(181,72,"目标",16,grey);
        c.circle(223,82,5,lightColor[target]);
        c.text(235,71,lightName[target],17,lightColor[target],0,true);
        c.text(293,72,"透过",16,grey);
        c.circle(337,82,5,lightColor[actual]);
        c.text(349,71,lightName[actual],17,lightColor[actual],0,true);
    }
    else if(g.hold>0) goal="保持三色达标，等待门锁开启";
    else if(g.result.lit(1)&&g.result.lit(2)) goal="移动凸透镜，让红光聚入小孔";
    else goal="让三色接收率同时达到 75%";
    if(!goal.empty()) c.text(divider+14,72,goal,16.5f);
    if(challenge) {
        c.stroke(41,99,403,99,line);
        for(int i=0;i<2;i++) {
            float base=75+188.f*i;
            int glass=g.params.filters[i];
            bool selected=g.selected==(i?Kind::FilterB:Kind::FilterA);
            c.text(base,111,i?"5   B 轮":"4   A 轮",16,selected?gold:grey,0,selected);
            c.circle(base+62,121,4,glassColor(glass));
            c.text(base+74,111,glassName[glass],16,glassColor(glass));
        }
    }

    // 接收率与锁定计时始终使用求解结果。短竖线表示真实阈值。
    float limits=challenge?55.f:0.f;
    float width=272+limits;
    float x=c.w-22-width;
    c.panel(x,22,width,g.tutorial?100:131);
    c.text(x+17,35,g.tutorial?"白光校准":"接收率",17,white,0,true);
    std::string progress;
    if(g.tutorial) progress="依次点亮";
    else if(g.unlocked) progress=g.open>=.9?"门已开启":"已解锁";
    else progress=fmt("保持  %.2f / 0.80 s",g.hold);
    float rateEnd=x+width-17;
    c.text(rateEnd,36,progress,15,g.unlocked?teal:grey,1);
    for(int i=0;i<g.scene.holeCount;++i) {
        float y=65+28.f*i;
        Color color=g.tutorial?gold:rgb[i];
        c.text(x+18,y,g.tutorial?(i?"II":"I"):bands[i],16,color,0,true);
        bool done=g.tutorial && g.targets[i];
        double rate=g.result.rate[i];
        bool required=(target&(1<<i))!=0;
        bool passed=required?g.result.lit(i):rate<=.05;
        if(challenge) {
            c.text(x+39,y,required?"≥75%":"≤5%",15,passed?teal:grey);
            if(passed) c.circle(x+88,y+10,2.4f,teal);
        }
        constexpr float bar=141;
        c.meter(x+46+limits,y+7,bar,done?1:rate,color);
        float tick=x+46+limits+bar*float(required?threshold:.05);
        c.stroke(tick,y+3,tick,y+17,white,1.15f);
        c.text(rateEnd,y,done?"已点亮":fmt("%.0f%%",100*rate),16,done||passed?color:white,1,true);
    }
}

void tools(Canvas& c,const Game& g,const Camera& cam) {
    // 只显示选中元件的读数和当前情境的键位，不在屏幕上放可点击的元件栏。
    float mid=.5f*c.w,y=c.h-79;
    Color transparent=IM_COL32(6,13,16,0),shade=IM_COL32(6,13,16,235);
    c.draw->AddRectFilledMultiColor(c.p(0,y-42),c.p(c.w,y+36),transparent,transparent,shade,shade);
    c.box(0,y+36,c.w,43,shade,0);
    c.stroke(22,y+36,c.w-22,y+36,line);

    std::string mode=g.inspect?(g.closeup?"元件近景":"三维操作"):"第一人称";
    c.text(24,y+4,mode,17,gold,0,true);
    c.text(112,y+5,g.inspect?(g.closeup?"右键环绕   滚轮缩放   中键返回":"右键环绕   滚轮缩放   中键近看"):
        wheel(g.selected)?"WASD 行走   滚轮换色   中键近看":"WASD 行走   鼠标转向   中键近看",16,white);
    Color selected=g.dragging?teal:gold;
    c.text(mid-98,y+3,names[int(g.selected)],18,selected,0,true);
    c.stroke(mid-25,y+5,mid-25,y+23,line);
    Color value=wheel(g.selected)?glassColor(g.params.filters[filterIndex(g.selected)]):white;
    c.text(mid-7,y+3,readout(g,g.selected),18,value,0,true);

    std::string detail;
    V axis=world(g.scene.lensAxis,0);
    V view=cam.forward;
    if(g.inspect && !g.closeup && g.hover==Kind::Lens) {
        auto p=ImGui::GetMousePos();
        if(ImGui::IsMousePosValid(&p)) view=cam.ray(p.x,p.y);
    }
    // 与三维拾取使用同一切换角。正对导轨时它的投影很短，改用上下推拉。
    float side=glm::dot(view,axis);
    bool endOn=std::abs(side)>.92f;
    if(g.closeup) {
        if(g.selected==Kind::Lens) {
            detail=std::string(std::abs(side)<.3f?"透镜侧面":side>0?"朝向接收板":"朝向房间")+"    V  换向";
        }
        else if(wheel(g.selected)) detail="4 / 5  切换滤轮";
        else detail=g.selected==Kind::Mirror?"观察镜面反射":"观察棱镜折射";
    } else if(g.tutorial) detail="空格   跳过引导";
    else if(g.dragging) detail=wheel(g.selected)?"水平拖动换色":g.selected==Kind::Lens?"沿导轨移动":"绕转轴旋转";
    else if(g.params.filtersEnabled) detail="1 镜面   2 棱镜   3 透镜   4 / 5 滤轮";
    else detail="1  平面镜     2  三棱镜     3  凸透镜";
    if(!g.minimap) detail+="     M  光路图";
    c.text(c.w-128,y+5,detail,16,white,1);
    detail=g.params.filtersEnabled?"G  回主关":"G  滤色挑战";
    c.text(c.w-24,y+5,detail,16,gold,1,true);

    y+=48;
    std::string views=g.inspect?"Tab  返回房间":"Tab  三维操作";
    const char* optical[]={"近看反射","近看折射","近看成像","近看滤轮","近看滤轮"};
    views+=g.closeup?"      F  返回全景":fmt("      F  %s",optical[int(g.selected)]);
    views+="      按住 B 对照";
    c.text(24,y,views,16,gold);
    std::string controls;
    Kind subject=g.hover!=Kind::None?g.hover:g.selected;
    if(!g.inspect && g.hover==Kind::None) controls="瞄准元件   左键选取";
    else if(g.closeup && subject!=g.selected) controls=fmt("左键近看%s",names[int(subject)]);
    else if(wheel(subject)) controls="左键横拖换色";
    else if(subject==Kind::Lens) controls=endOn?"左键上下拖动":"左键沿导轨拖动";
    else controls=g.inspect&&!g.closeup?"左键拖动旋转":"左键水平拖动";
    controls+=wheel(g.selected)?"      Q / E  换一档":"      Q / E  调整      Shift  精调";
    controls+="      R  重置      H  提示";
    c.text(mid,y,controls,16,white,.5f);
    const char* quality=g.quality==Quality::Ultra?"2K + MSAA 8×":
                        g.quality==Quality::Showcase?"展示画质":"性能画质";
    c.text(c.w-24,y,fmt("F2  %s%s     Esc  暂停",quality,g.ultraAvailable?"":" · 2K 不可用"),16,grey,1);

    // 直视对照只切换观察者的成像路径，机关和光束不随按键改变。
    if(g.compare) {
        c.panel(mid-111,22,222,39,teal);
        c.text(mid,32,fmt("已隐藏%s    松开 B 恢复",names[int(g.selected)]),16,teal,.5f,true);
    }
}
void hints(Canvas& c,const Game& g) {
    if(!g.hint) return;
    float x=22,y=116+extraHeight(g);
    c.panel(x,y,305,70);
    c.text(x+18,y+10,fmt("提示   %d / 3",g.hint),15,gold);
    c.text(x+18,y+36,hintText(g),16);
}

void focusPlot(Canvas& c,const Game& g) {
    if(g.tutorial || g.selected!=Kind::Lens) return;
    // 只在右上角画接收孔的一维实测分布，避免覆盖镜片中的房间影像。
    float x=c.w-294,y=163,cx=x+136,mid=y+61;
    c.panel(x,y,272,101);
    c.text(x+17,y+12,"红孔落点",16,white,0,true);
    c.text(x+255,y+13,fmt("命中  %d / %d",g.result.hits[0],sampleCount),15,rgb[0],1);
    const Hole& hole=g.scene.holes[0];
    constexpr float scale=1800.f;
    c.stroke(cx-108,mid,cx+108,mid,line);
    for(int i=-6;i<=6;i++) c.stroke(cx+i*18,mid-4,cx+i*18,mid+4,line);
    c.draw->AddCircle(c.p(cx,mid),float(hole.radius)*scale*c.s,gold,48,1.4f);
    for(const auto& seg:g.result.segments) if(seg.kind==Kind::Panel && seg.band==0) {
        float dx=float(seg.b.z-hole.center.z)*scale;
        if(std::abs(dx)<=108) c.circle(cx+dx,mid,2.8f,seg.hole==0?white:rgb[0]);
    }
    c.text(cx-108,y+77,"-60",13,grey,.5f);
    c.text(cx,y+77,"0",13,grey,.5f);
    c.text(cx+108,y+77,"+60 mm",13,grey,.5f);
}

// 小图单独合成三个波段。共享入射段显示白光，棱镜后同一像素内的光也能正确混色。
// 每个波段取中心线的最大覆盖率，防止同一条线在折点处重复叠亮。
void mapBeams(Canvas& c,const Game& g,float left,float top,float scale) {
    const int k=std::clamp(int(std::round(c.s*scale)),14,32); // 每米栅格数
    const int width=12*k,height=21*k/2;
    using Light=std::array<unsigned char,3>;
    std::vector<Light> cells(width*height);
    float pixel=scale/k;
    for(const auto& seg:g.result.segments) {
        if(seg.sample!=0) continue;
        Vec a=(seg.a+Vec{6,5})*k, delta=(seg.b-seg.a)*k;
        int steps=std::max(1,int(std::ceil(length(delta)*1.5)));
        double strength=std::clamp(seg.power*3*sampleCount,0.,1.);
        for(int i=0;i<=steps;i++) {
            Vec p=a+delta*(double(i)/steps);
            int x=int(std::floor(p.x)),y=int(std::floor(p.z));
            for(int v=std::max(0,y-2);v<=std::min(height-1,y+2);v++)
                for(int u=std::max(0,x-2);u<=std::min(width-1,x+2);u++) {
                    double coverage=std::clamp(.6+.8/pixel-length(p-Vec{u+.5,v+.5}),0.,1.);
                    auto& value=cells[v*width+u][seg.band];
                    value=std::max(value,static_cast<unsigned char>(255*coverage*strength));
                }
        }
    }
    for(int v=0;v<height;v++) for(int u=0;u<width;u++) {
        auto [r,gc,b]=cells[v*width+u];
        int alpha=std::max({r,gc,b});
        if(!alpha) continue;
        // 暗底上略微抬高纯色的明度，低功率漏光仍按求解器的实际比例显示。
        Color color=IM_COL32(88+167*r/alpha,94+(161*gc+67*std::max(0,b-gc))/alpha,94+161*b/alpha,alpha);
        c.box(left+u*pixel,top+v*pixel,pixel,pixel,color,0);
    }
}

void minimap(Canvas& c,const Game& g,const Camera& cam) {
    if(!g.minimap) return;
    const Scene& s=g.scene;
    float k=std::min(18.f,c.h*.0215f),w=12*k,h=10.5f*k;
    // 按关卡固定方位，给滤轮所在的左侧和主关接收板所在的右侧分别留空。
    float left=g.params.filtersEnabled?c.w-34-w:34,top=c.h-109-h;
    auto point=[&](Vec p){return c.p(left+float(p.x+6)*k,top+float(p.z+5)*k);};
    auto line2=[&](Vec a,Vec b,Color col,float t=1){
        c.draw->AddLine(point(a),point(b),col,std::max(1.f,t*c.s));
    };
    auto dot2=[&](Vec center,float radius,Color color){
        c.draw->AddCircleFilled(point(center),radius*c.s,color,16);
    };
    auto ring=[&](Vec center,float radius,Color color){
        c.draw->AddCircle(point(center),radius*c.s,color,24,1.3f*c.s);
    };
    int first=c.draw->VtxBuffer.Size;
    c.panel(left-12,top-36,w+24,h+48);
    c.text(left+1,top-28,"实时光路",15.5f,white,0,true);
    float mark=left+w/2-14;
    c.draw->AddTriangleFilled(c.p(mark+5,top-24),c.p(mark+1,top-14),c.p(mark-5,top-20),teal);
    c.text(left+w/2+8,top-27,"视角",14,teal,.5f);
    c.text(left+w-1,top-27,"M  隐藏",14,grey,1);
    c.draw->PushClipRect(c.p(left,top),c.p(left+w,top+h),true);
    c.box(left,top,w,h,IM_COL32(6,14,19,225),0);
    const Color grid=IM_COL32(102,145,158,32);
    for(int i=-5;i<=5;++i) line2({double(i),-5},{double(i),5.5},grid);
    for(int j=-4;j<=5;++j) line2({-6,double(j)},{6,double(j)},grid);
    c.draw->AddRectFilled(point({-2.85,-2.55}),point({3.72,3.65}),IM_COL32(53,72,77,135),3*c.s);
    c.draw->AddRect(point({-6,-5}),point({6,5.5}),line);
    line2({1.3,-4.95},{3.7,-4.95},g.unlocked?teal:gold,2.6f);

    // 取真正的相机眼点和画面左右两侧的射线，近景、翻面和环绕时仍然跟随观察方向。
    Vec eye{cam.eye.x,cam.eye.z},dir=unit({cam.forward.x,cam.forward.z});
    auto boundary=[&](float x){
        auto d=cam.ray(x,.5f*cam.height);
        return eye+unit({d.x,d.z})*2.3;
    };
    Vec a=boundary(0),b=boundary(cam.width);
    c.draw->AddTriangleFilled(point(eye),point(a),point(b),IM_COL32(95,242,199,39));
    for(Vec edge:{a,b}) line2(eye,edge,IM_COL32(110,255,209,110));
    const Color rim=IM_COL32(149,200,219,255);
    if(!g.tutorial) {
        c.draw->AddTriangleFilled(point(s.prism[0]),point(s.prism[1]),point(s.prism[2]),IM_COL32(93,170,220,87));
        if(g.params.lensEnabled) {
            Vec zero=s.lensCenter-s.lensAxis*g.params.lens;
            line2(zero-s.lensAxis*.65,zero+s.lensAxis*.35,grey,2);
        }
    }
    mapBeams(c,g,left,top,k);
    // 元件按真实位置和朝向投影，放大过小的标记，避免孔和滤片在小窗口中消失。
    dot2(s.source,3.2f,white);
    Vec edge=perp(s.mirrorNormal)*s.mirrorHalf;
    line2(s.mirrorCenter-edge,s.mirrorCenter+edge,rim,3.1f);
    if(!g.tutorial) {
        for(int i=0;i<3;i++) line2(s.prism[i],s.prism[(i+1)%3],rim,1.25f);
        if(g.params.lensEnabled) {
            Vec r=perp(s.lensAxis)*.24;
            line2(s.lensCenter-r,s.lensCenter+r,rim,2.5f);
        }
        if(g.params.filtersEnabled) for(int i=0;i<2;i++) {
            Vec center=s.wheels[i];
            Color col=glassColor(g.params.filters[i]);
            line2(center-Vec{.24,0},center+Vec{.24,0},col,3.f);
            dot2(s.filterCenter(i),1.7f,col);
            auto p=point(center);
            c.text(p.x/c.s+(i?11:-11),p.y/c.s-7,i?"B":"A",12.5f,col,.5f,true);
        }
    }
    line2(s.panel.a,s.panel.b,rim,1.6f);
    for(int i=0;i<s.holeCount;i++) {
        Vec center=s.holes[i].center;
        Color col=g.tutorial?gold:rgb[i];
        float radius=g.tutorial?3.1f:1.8f;
        if(g.tutorial?g.targets[i]:g.result.lit(i)) dot2(center,radius,col);
        else {dot2(center,radius,bg);ring(center,radius,col);}
    }
    for(const auto& seg:g.result.segments)
        if(seg.sample==0 && seg.kind==Kind::Panel && seg.hole<0 && seg.power*3*sampleCount>.05)
            dot2(seg.b,1.5f,g.tutorial?white:rgb[seg.band]);
    Vec centers[]={s.mirrorCenter,s.prismCenter,s.lensCenter,s.wheels[0],s.wheels[1]};
    float radii[]={.56f*k,.84f*k,6.f,6.f,6.f};
    ring(centers[int(g.selected)],radii[int(g.selected)],gold);
    // 箭头中心为相机位置。它最后绘制，避免靠近镜片时被选中光圈遮住。
    Vec d=dir*(5.8/k),side=perp(d)*.71;
    dot2(eye,5.5f,bg);
    c.draw->AddTriangleFilled(point(eye+d),point(eye-d*.66+side),point(eye-d*.66-side),teal);
    c.draw->PopClipRect();
    // 指针经过面板下方的三维物体时淡出，其拾取与拖动始终由场景处理。
    if(g.inspect && (g.hover!=Kind::None || g.dragging) && c.hover(left-12,top-36,w+24,h+48))
        for(int i=first;i<c.draw->VtxBuffer.Size;i++) {
            auto& col=c.draw->VtxBuffer[i].col;
            col=(col&~IM_COL32_A_MASK)|(((col&IM_COL32_A_MASK)>>2)&IM_COL32_A_MASK);
        }
}

void annotations(Canvas& c,const Game& g,const Camera& cam) {
    bool hot=g.hover!=Kind::None;
    if(!g.inspect) {
        Color aim=hot?gold:IM_COL32(245,245,234,188);
        c.draw->AddCircle(c.p(c.w/2,c.h/2),7*c.s,aim,24,1.4f);
        c.circle(c.w/2,c.h/2,1.55f,aim);
    } else if(!g.orbiting && (hot || g.dragging)) {
        ImGui::SetMouseCursor(g.dragging?ImGuiMouseCursor_ResizeAll:ImGuiMouseCursor_Hand);
    }
    if(g.closeup || g.orbiting) return;
    auto project=[&](Vec v,float height=float(beamY)){return cam.screen(world(v,height))/c.s;};
    auto visible=[&](glm::vec2 p){
        return p.x>55 && p.x<c.w-55 && p.y>50 && p.y<c.h-104;
    };
    // 标注跟随世界坐标，悬停只反馈实际三维拾取命中。近景留出完整的光学表面。
    Kind current=g.dragging?g.selected:g.hover;
    if(current==Kind::None && g.inspect && !g.unlocked) current=g.selected;
    if(current==Kind::Mirror || current==Kind::Prism || current==Kind::Lens || wheel(current)) {
        Vec center[]={g.scene.mirrorCenter,g.scene.prismCenter,g.scene.lensCenter,g.scene.wheels[0],g.scene.wheels[1]};
        float height[]={1.41f,1.42f,1.33f,1.44f,1.44f};
        int i=int(current);
        auto p=project(center[i],height[i]);
        // 斜看时最远的顶角可能高于中心投影。标签贴近外缘上方，避免盖住棱镜尖端。
        if(current==Kind::Prism)
            for(Vec v:g.scene.prism) p.y=std::min(p.y,project(v,1.42f).y);
        if(current==Kind::Mirror)
            for(double side:{-1.,1.}) {
                Vec edge=center[i]+perp(g.scene.mirrorNormal)*(side*(g.scene.mirrorHalf+.02));
                p.y=std::min(p.y,project(edge,1.42f).y);
            }
        if(visible(p)) {
            Color color=(g.dragging||current!=g.selected)?teal:gold;
            c.stroke(p.x,p.y-17,p.x,p.y-3,color,1.2f);
            c.circle(p.x,p.y-3,2.3f,color);
            c.box(p.x-49,p.y-44,98,27,bg);
            c.text(p.x,p.y-40,fmt("%d   %s",i+1,names[i]),15,color,.5f,true);
        }
    }
    if(g.tutorial) {
        auto a=project(g.scene.holes[0].center,1.48f),b=project(g.scene.holes[1].center,1.48f);
        if(glm::length(a-b)>31) for(int i=0;i<2;++i) {
            auto p=i?b:a;
            if(!visible(p)) continue;
            c.box(p.x-13,p.y-21,26,23,bg);
            c.text(p.x,p.y-19,i?"II":"I",15,g.targets[i]?teal:gold,.5f,true);
        }
    }
}

bool menu(Canvas& c,Game& g) {
    c.box(0,0,c.w,c.h,IM_COL32(2,8,12,165),0);
    bool filters=g.params.filtersEnabled;
    float mid=c.w*.5f,x=mid-214,y=c.h*.5f-257;
    c.panel(x,y,428,514,gold);
    c.stroke(x+52,y+39,mid-42,y+39,line);
    c.emblem(mid-17,y+25);
    c.stroke(mid+42,y+39,x+376,y+39,line);
    c.text(mid,y+64,brand,22,white,.5f,true);
    c.text(mid,y+100,"Decode the light. Unlock the unknown.",16,gold,.5f);
    c.text(mid,y+140,g.won?"实验完成":"实验暂停",26,white,.5f,true);
    c.text(mid,y+179,g.won?(filters?"黄光与蓝光均已达标，你已穿过出口。":"三路光束达标，你已穿过出口。"):"光学元件与门锁计时已冻结。",17,grey,.5f);
    auto button=[&](int index,const char* label){
        float yy=y+219+index*55;
        bool hot=c.hover(x+52,yy,324,43);
        if(hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        c.box(x+52,yy,324,43,hot?white:index==0?gold:IM_COL32(35,55,59,255),6);
        c.text(mid,yy+10,label,18,(hot||index==0)?bg:white,.5f,true);
        return hot && ImGui::IsMouseClicked(0);
    };
    if(button(0,g.won?(filters?"再挑战一次":"继续挑战滤色轮"):"继续实验")) {
        if(g.won) g.startFilters(); else g.paused=false;
    } else if(button(1,g.won?(filters?"返回三色门锁":"重玩三色门锁"):"重置当前关卡")) {
        if(g.won) g.reset(false); else g.restart();
    } else if(button(2,g.won?"从三维实验台开始":filters?"返回三色门锁":"进入滤色挑战")) {
        if(g.won){g.reset(false); if(!g.inspect) g.toggleView();}
        else if(filters) g.reset(false); else g.startFilters();
    } else if(button(3,"返回引导")) {g.reset(true); if(g.inspect) g.toggleView();}
    return button(4,"退出游戏");
}
} // namespace

void loadFonts() {
    namespace fs=std::filesystem;
    auto& io=ImGui::GetIO();
    io.IniFilename=nullptr;
    // CMake 将界面源码作为字形清单嵌入，按实际需要装载汉字。
    static ImVector<ImWchar> ranges;
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
    builder.AddText(hudGlyphs);
    builder.BuildRanges(&ranges);
    std::string dir;
    if(auto w=std::getenv("WINDIR")) dir=std::string(w)+"/Fonts/";
    auto open=[&](const char* preferred,float size) {
        for(const auto& f:{dir+preferred,dir+"msyh.ttc",dir+"simhei.ttf",dir+"simsun.ttc",
                std::string("font.ttf"),std::string("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc")}) {
            if(!fs::exists(f)) continue;
            ImFontConfig config;
            config.OversampleH=2; config.OversampleV=2;
            if(auto font=io.Fonts->AddFontFromFileTTF(f.c_str(),size,&config,ranges.Data)) return font;
        }
        throw std::runtime_error("Missing CJK font. Provide font.ttf in the game folder.");
    };
    body=open("msyh.ttc",25);
    title=open("msyhbd.ttc",32);
    if(!io.Fonts->Build()) throw std::runtime_error("Font atlas build failed");
}
bool overPanel(const Game& g) {
    // HUD 仅读取场景状态。只有暂停和通关菜单接收屏幕按钮点击。
    return g.paused || g.won;
}
bool hud(Game& g,const Camera& camera,double) {
    Canvas c;
    if(g.paused || g.won) return menu(c,g);
    annotations(c,g,camera);
    minimap(c,g,camera);
    status(c,g); hints(c,g); focusPlot(c,g);
    tools(c,g,camera);
    return false;
}
} // namespace cc


