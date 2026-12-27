#pragma once
#include "game.hpp"
#include "mesh.hpp"
#include "transform.hpp"
#include <algorithm>
#include <cmath>

namespace cc {

struct Pick {
    Kind kind=Kind::None;
    V point{};
    float distance=36;
};

struct Camera {
    glm::mat4 vp;
    V eye, forward, right, up;
    float width, height, halfHeight;

    Camera(const Game& g,float w,float h) : width(w),height(h) {
        float aspect=w/h;
        float fov=66, framing=1;
        if (g.inspect) {
            V target(.57f,1.07f,.68f);
            fov=60;
            auto pose=g.closeup ? g.detail : g.overview;
            if (g.closeup) {
                if (g.selected==Kind::Mirror) {target=world(g.scene.mirrorCenter);fov=41;}
                if (g.selected==Kind::Prism) {target=world(g.scene.prismCenter);fov=43;}
                if (g.selected==Kind::Lens) {target=world(g.scene.lensCenter);fov=25;}
                if (g.selected==Kind::FilterA || g.selected==Kind::FilterB) {
                    target=world(g.scene.wheels[g.selected==Kind::FilterA ? 0 : 1]);
                    fov=39;
                }
            }
            V out(std::sin(pose.yaw)*std::cos(pose.elevation), std::sin(pose.elevation), std::cos(pose.yaw)*std::cos(pose.elevation)); // 从目标指向相机眼睛
            float d=float(pose.distance);
            if (out.x>0) d=std::min(d,(5.70f-target.x)/out.x);
            if (out.x<0) d=std::min(d,(-5.70f-target.x)/out.x);
            if (out.z>0) d=std::min(d,(5.20f-target.z)/out.z);
            if (out.z<0) d=std::min(d,(-4.70f-target.z)/out.z);
            if (out.y>0) d=std::min(d,(3.21f-target.y)/out.y);
            if (g.closeup && g.selected==Kind::Lens && out.x>0)
                d=std::min(d,(float(g.scene.panel.a.x)-.073f-target.x)/out.x);
            if (g.closeup && g.params.filtersEnabled &&
                (g.selected==Kind::FilterA || g.selected==Kind::FilterB || g.selected==Kind::Mirror)) {
                float limit=cast(g.scene,target,out,g.selected).distance-.055f;
                d=std::min(d,std::max(.12f,limit));
                framing=float(pose.distance)/d;
            }
            if (!g.closeup) framing=float(pose.distance)/d;
            eye=target+d*out;
            forward=-out;
        } else {
            eye=world(g.player,1.86f);
            forward=V(std::sin(g.yaw)*std::cos(g.pitch),std::sin(g.pitch),-std::cos(g.yaw)*std::cos(g.pitch));
        }
        const auto view=viewMatrix(eye,eye+forward,V(0,1,0));
        right={view[0][0],view[1][0],view[2][0]};
        up={view[0][1],view[1][1],view[2][1]};
        forward={-view[0][2],-view[1][2],-view[2][2]};
        halfHeight=std::tan(fov*(pi/360.f));
        if (g.inspect && !g.closeup) halfHeight*=std::max(1.f,1.72f/aspect);
        halfHeight*=framing;
        const auto projection=perspectiveMatrix(2*std::atan(halfHeight),aspect,.022f,36.f);
        vp=projection*view;
    }

    glm::vec2 screen(V p) const {
        auto v=vp*glm::vec4(p,1);
        if(v.w<.001f || v.z < -v.w) return {-5000,-5000};
        return {(.5f+.5f*v.x/v.w)*width,(.5f-.5f*v.y/v.w)*height};
    }

    V ray(float x,float y) const {
        float k=halfHeight/height;
        return glm::normalize(forward+right*((2*x-width)*k)+up*((height-2*y)*k));
    }

    Pick intersectScene(const Scene& s,float x,float y) const {
        return cast(s,eye,ray(x,y),Kind::Wall);
    }
    Kind pick(const Scene& s,float x,float y) const { return intersectScene(s,x,y).kind; }

private:
    static Pick cast(const Scene& s,V eye,V d,Kind ignore) {
        Pick result;
        auto hit=[&](float t,Kind k) {
            if (k==ignore || t<.022f || t>=result.distance) return;
            result={k,eye+t*d,t};
        };
        float lo=0,hi=36;
        auto clip=[&](V origin,V n,float extent) {
            float h=extent-glm::dot(eye-origin,n), v=glm::dot(d,n);
            if(std::abs(v)<1e-7f) {if(h<0) hi=-1;}
            else if(v<0) lo=std::max(lo,h/v);
            else hi=std::min(hi,h/v);
        };
        auto slab=[&](V c,V axis,float r){clip(c,axis,r);clip(c,-axis,r);};
        auto finish=[&](Kind k) {
            if (lo<=hi) hit(lo,k);
            lo=0;hi=36;
        };
        V upAxis(0,1,0),X(1,0,0),Z(0,0,1);
        auto box=[&](V c,V axis,V half,Kind k){
            slab(c,axis,half.x);
            slab(c,upAxis,half.y);
            slab(c,glm::cross(axis,upAxis),half.z);
            finish(k);
        };
        auto cylinder=[&](V c,V axis,float half,float r,Kind k){
            V o=eye-c;
            o-=glm::dot(o,axis)*axis;
            V v=d-glm::dot(d,axis)*axis;
            float a=glm::dot(v,v), b=glm::dot(o,v), q=glm::dot(o,o)-r*r;
            float delta=b*b-a*q;
            if ((a>1e-10f && delta<0) || (a<=1e-10f && q>0)) return;
            if (a>1e-10f) {
                float root=std::sqrt(delta);
                lo=std::max(0.f,(-b-root)/a);
                hi=(-b+root)/a;
            }
            slab(c,axis,half);
            finish(k);
        };
        box(world((s.panel.a+s.panel.b)*.5)+X*.045f,X,
            {.064f,.237f,float(length(s.panel.b-s.panel.a)*.5+.024)},Kind::None);
        box(world(s.source)-Z*.215f,X,{.19f,.16f,.218f},Kind::None);
        box(world(s.mirrorCenter),world(perp(s.mirrorNormal),0),
            {float(s.mirrorHalf)+.047f,.235f,.043f},Kind::Mirror);
        cylinder(world(s.mirrorCenter,.912f),upAxis,.032f,.47f,Kind::Mirror);

        if(!s.tutorial) {
            V center=world(s.prismCenter,(prismLow+prismHigh)*.5f);
            slab(center,upAxis,(prismHigh-prismLow)*.5f);
            for(int i=0;i<3;++i) {
                Vec p=s.prism[i], n=unit(perp(s.prism[(i+1)%3]-p));
                if(dot(n,s.prismCenter-p)>0) n=-n;
                clip(world(p),world(n,0),.01f);
            }
            finish(Kind::Prism);
            cylinder(world(s.prismCenter,.912f),upAxis,.032f,.75f,Kind::Prism);
            if (s.params.filtersEnabled) {
                for(int i=0;i<2;++i) {
                    Kind wheel=i==0 ? Kind::FilterA : Kind::FilterB;
                    V hub=world(s.wheels[i]);
                    cylinder(hub,Z,.013f,.246f,wheel);
                    cylinder(hub-.012f*Z,Z,.063f,.045f,wheel);
                    cylinder(hub-.045f*Z-.1255f*upAxis,upAxis,.1255f,.024f,wheel);
                    box(world(s.wheels[i],.899f),X,{.14f,.019f,.08f},wheel);
                }
            }
            if (s.params.lensEnabled) {
                V a=world(s.lensAxis,0), c=world(s.lensCenter);
                cylinder(c,a,.025f,float(s.lensRadius)+.041f,Kind::Lens);
                box(c,a,{.034f,.143f,.033f},Kind::Lens);
                box(c-.15f*upAxis,a,{.087f,.043f,.224f},Kind::Lens);
                V rail=world(s.lensCenter-s.lensAxis*(s.params.lens+.15),.932f);
                box(rail,a,{.575f,.05f,.18f},Kind::Lens);
            }
        }
        return result;
    }
};
} // namespace cc