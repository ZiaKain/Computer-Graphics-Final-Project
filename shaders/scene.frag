#version 330 core
in vec3 P, N, C;
flat in int mat;
out vec4 frag;
#include "lighting.glsl"
uniform bool tablePass;
uniform vec2 viewport;
uniform sampler2D reflected;

// 按一个像素的世界宽度积分，倾斜视角下的细线不会在深度缓冲里闪烁。
float gridLine(vec2 p,vec2 footprint,float period,float thickness) {
    vec2 d=abs(fract(p/period+.5)-.5)*period;
    vec2 width=max(footprint,vec2(.0001));
    vec2 coverage=clamp((.5*(width+thickness)-d)/width,vec2(0.),min(vec2(1.),thickness/width));
    return max(coverage.x,coverage.y);
}
void main(){
    vec2 footprint=fwidth(P.xz);
    if(tablePass && P.y<.882) discard;
    vec3 v=normalize(eye-P);
    vec3 color=shade(P,normalize(N),v,C,mat);
    if(mat==4 && !tablePass && N.y!=0. && P.y>.879){
        // 同一间房在台面下方的镜像相机，掠射角的反射强于正视。
        vec2 uv=gl_FragCoord.xy/viewport;
        float grazing=pow(1.-clamp(v.y,0.,1.),4.);
        vec3 blurred=textureLod(reflected,uv,2.2+.8*valueNoise(P*4.)).rgb;
        color+=blurred*(.047+.205*grazing);
        float minor=gridLine(P.xz,footprint,.25,.002);
        float major=gridLine(P.xz,footprint,1.,.0035);
        color+=vec3(.029,.033,.026)*max(minor,.95*major);
    }
    float fog=1.-exp(-.006*length(P-eye));
    frag=vec4(mix(color,vec3(.058,.093,.141),fog),1.);
}


