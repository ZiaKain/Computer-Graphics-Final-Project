#version 330 core
// 多重采样的覆盖率和逐样本深度测试由光栅器完成。这里在色调映射之前
// 显式合成线性 HDR 颜色，并写入最近样本的深度。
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
