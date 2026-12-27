#version 330 core
in vec3 N, C;
flat in int mat;
out vec4 frag;
void main() {
    float r=dot(N.xy,N.xy);
    float glow=exp(-5.*r);
    float core=exp(-36.*r);
    frag=vec4(C*(.21*glow+core),1.);
}
