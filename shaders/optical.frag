#version 330 core
in vec3 P,N,C;
flat in int mat;
out vec4 frag;
#include "lighting.glsl"
#include "bvh.glsl"
uniform vec3 lensCenter, lensAxis;
// 房间使用单一的透明玻璃近似。三条教学光束仍取 CPU 送入的各自折射光路。
const float environmentIOR=1.517;
uniform float focal, aperture;

// 以与 CPU 实验台相同的薄透镜关系，反向追踪从观察点穿过镜片的视线。
// h 包含竖直分量；在镜片边缘视线偏折更大。观察距离变化会改变像的大小。
vec3 throughLens(vec3 p,vec3 d) {
    vec3 axis=dot(d,lensAxis)>0.?lensAxis:-lensAxis;
    vec3 h=p-lensCenter;
    h-=dot(h,axis)*axis;
    float f=abs(focal)<.00001 ? .00001 : focal;
    return normalize(d/max(.00001,dot(d,axis))-h/f);
}

const int PRISM=7,MIRROR=8,LENS=10,FILTER_A=12,FILTER_B=13;
bool filterPane(int kind) {return kind==FILTER_A || kind==FILTER_B;}

// 距相邻面仅数毫米的区域平滑改变高光方向，模拟抛光倒角。
vec3 bevel(vec3 p,vec3 n,out float edge) {
    float nearest=.006;
    vec3 other=n;
    for(int j=0;j<5;j++) {
        vec3 m=boundary[j].xyz;
        if(abs(dot(m,n))>.999)continue;
        float dist=boundary[j].w-dot(p,m);
        if(dist<nearest) {nearest=dist;other=m;}
    }
    edge=1.-smoothstep(0.,.006,nearest);
    return normalize(n+other*edge*.90);
}
// 对每次反射、折射均从命中面继续，在静态建筑与动态元件的树中找最近的三角形。
vec3 follow(vec3 p,vec3 d,vec3 n,int kind,vec3 tint){
    bool inside=false;
    vec3 gain=vec3(1.);
    for(int depth=0;depth<7;depth++) {
        if(kind==MIRROR) {
            d=reflectedRay(d,n);
            gain*=vec3(.91,.945,.97);
        } else if(kind==LENS) {
            d=throughLens(p,d);
            gain*=vec3(.968,.989,1.);
        } else if(filterPane(kind)) {
            // 平行薄片仅衰减光谱，方向不变。多片串联时透过率逐片相乘。
            gain*=tint;
        } else if(kind==PRISM) {
            float eta=inside ? environmentIOR : 1./environmentIOR;
            bool totalReflection;
            d=dielectricRay(d,n,eta,totalReflection);
            if(!totalReflection) {
                // 由玻璃进入空气时，越接近临界角越多光被反射。
                if(inside) gain*=.958*(1.-pow(1.-clamp(dot(d,-n),0.,1.),5.));
                inside=!inside;
            }
        }
        vec3 origin=p+d*.00018;
        SurfaceHit h;
        h.t=36.;h.mat=-1;
        if(inside) {
            // 从凸棱镜内部出发，取所有朝外平面的最小正出界距离。全反射也适用。
            for(int j=0;j<5;j++) {
                vec3 outNormal=boundary[j].xyz;
                float cosine=dot(outNormal,d);
                if(cosine<=.000001) continue;
                float t=(boundary[j].w-dot(outNormal,origin))/cosine;
                if(t<h.t) {h.t=max(t,.0);h.n=-outNormal;h.mat=PRISM;}
            }
        } else traceScene(origin,d,h);
        if(h.mat<0) break;
        if(inside) {
            gain*=exp(-vec3(.145,.054,.042)*h.t);
        }
        p=origin+d*h.t;
        n=h.n;kind=h.mat;
        if(filterPane(kind)) tint=h.color;
        else if(kind!=MIRROR && kind!=LENS && kind!=PRISM)
            return gain*shade(p,n,-d,h.color,h.mat);
    }
    return gain*vec3(.018,.036,.052);
}
void main(){
    vec3 d=normalize(P-eye),n=normalize(N);
    if(dot(d,n)>0.) n=-n;
    vec3 color=follow(P,d,n,mat,C);
    if(mat!=MIRROR){
        vec3 curved=n;
        float edge=0.;
        if(mat==LENS) {
            vec3 h=(P-lensCenter)/aperture;
            edge=smoothstep(.91,1.,length(h));
            // 透射采用薄透镜，反射高光采用双凸表面的小曲率近似。
            curved=normalize(n+h*aperture/max(abs(focal),.03));
        }
        if(mat==PRISM) curved=bevel(P,n,edge);
        float F=.041+.959*pow(clamp(1.+dot(curved,d),0.,1.),5.);
        if(quality) {
            vec3 r=reflectedRay(d,curved);
            SurfaceHit reflection;
            reflection.t=36.;reflection.mat=-1;
            vec3 o=P+.00015*r;
            traceScene(o,r,reflection);
            if(reflection.mat>=0)
                color=mix(color,shade(o+r*reflection.t,reflection.n,-r,reflection.color,reflection.mat),F);
        } else color=mix(color,vec3(.21,.34,.42),F);
        if(mat==LENS) color+=vec3(.055,.16,.21)*edge;
        if(mat==PRISM) {
            vec3 reflectedDir=reflectedRay(d,curved);
            float glint=pow(max(0.,dot(reflectedDir,normalize(emitA-P))),85.)+
                        pow(max(0.,dot(reflectedDir,normalize(emitB-P))),85.);
            color+=edge*(vec3(.15,.18,.175)+vec3(1.,.82,.58)*glint*1.6);
        }
    }
    frag=vec4(min(color,vec3(30)),1.);
}


