#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D hdr;

void main(){
    vec3 c=textureLod(hdr,uv,0.).rgb;
    vec2 q=uv*2.-1.;
    c*=1.-.145*dot(q,q); // 离屏幕中心越远越暗
    c=max(c,vec3(0.));
    c=c*(2.51*c+.03)/(c*(2.43*c+.59)+.14); // ACES
    frag=vec4(pow(clamp(c,0.,1.),vec3(1./2.2)),1.); // gamma
}