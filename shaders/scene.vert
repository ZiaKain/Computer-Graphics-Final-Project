#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 color;
layout(location=3) in float type;
uniform mat4 vp;
out vec3 P, N, C;
flat out int mat;
void main() {
    gl_Position=vp*vec4(position,1);
    P=position;
    N=normal;
    C=color;
    mat=int(type);
}
