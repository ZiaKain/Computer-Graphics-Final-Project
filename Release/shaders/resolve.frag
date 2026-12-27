#version 330 core
uniform sampler2DMS colorMS, depthMS;
uniform int sampleCount;
out vec4 frag;
void main() {
    ivec2 pixel=ivec2(gl_FragCoord.xy);
    vec3 sum=vec3(0.);
    float closest=1.;
    for(int i=0;i<sampleCount;i++) {
        sum+=texelFetch(colorMS,pixel,i).rgb;
        closest=min(closest,texelFetch(depthMS,pixel,i).r);
    }
    frag=vec4(sum/float(sampleCount),1.);
    gl_FragDepth=closest;
}