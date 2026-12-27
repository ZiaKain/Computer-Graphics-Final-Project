#pragma once

#include <glm/glm.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace cc {

// 右手坐标系，相机朝向局部 -Z。GLM 矩阵按 [列][行] 索引，基向量放在行上。
inline glm::mat4 viewMatrix(glm::vec3 eye,glm::vec3 target,glm::vec3 upHint) {
    auto unitAxis=[](glm::vec3 v) {
        float square=glm::dot(v,v);
        if(!(square>0)) throw std::invalid_argument("Degenerate view basis");
        return v/std::sqrt(square);
    };
    glm::vec3 back=unitAxis(eye-target);
    glm::vec3 right=unitAxis(glm::cross(upHint,back));
    glm::vec3 up=glm::cross(back,right);
    glm::mat4 view(1.f);
    // 每一行与世界点 p 的齐次坐标相乘，得到 dot(axis,p-eye)。
    for(int col=0;col<3;++col) {
        view[col][0]=right[col];
        view[col][1]=up[col];
        view[col][2]=back[col];
    }
    view[3][0]=-glm::dot(right,eye);
    view[3][1]=-glm::dot(up,eye);
    view[3][2]=-glm::dot(back,eye);
    return view;
}

// OpenGL 裁剪空间。令 w'=-z，令 z=-near、-far 除以 w' 后分别为 -1、1。
inline glm::mat4 perspectiveMatrix(float verticalFov,float aspect,float nearZ,float farZ) {
    if(!(verticalFov>0 && verticalFov<3.141592654f && aspect>0 && nearZ>0 && farZ>nearZ))
        throw std::invalid_argument("Invalid perspective frustum");
    const float halfHeight=std::tan(verticalFov*.5f);
    glm::mat4 projection(0.f);
    projection[0][0]=1.f/(aspect*halfHeight);
    projection[1][1]=1.f/halfHeight;
    projection[2][2]=-(farZ+nearZ)/(farZ-nearZ);
    projection[3][2]=-2.f*farZ*nearZ/(farZ-nearZ);
    projection[2][3]=-1.f;
    return projection;
}

// 屏幕空间遮蔽需要由深度恢复世界坐标。对 [M | I] 做带部分选主元的
// Gauss-Jordan 消元，使用 double 中间量，避免近平面较近时放大舍入误差。
inline glm::mat4 inverseMatrix(const glm::mat4& m) {
    double a[4][8]{};
    double largest=0;
    for(int row=0;row<4;++row) {
        for(int col=0;col<4;++col) {
            a[row][col]=m[col][row];
            if(std::abs(a[row][col])>largest) largest=std::abs(a[row][col]);
        }
        a[row][row+4]=1.;
    }
    for(int k=0;k<4;++k) {
        int pivot=k;
        for(int i=k+1;i<4;++i)
            if(std::abs(a[i][k])>std::abs(a[pivot][k])) pivot=i;
        if(!(std::abs(a[pivot][k])>largest*std::numeric_limits<double>::epsilon()*4))
            throw std::domain_error("Singular view-projection matrix");
        if(pivot!=k) std::swap(a[k],a[pivot]);
        const double divisor=a[k][k];
        for(int j=k;j<8;++j) a[k][j]/=divisor;
        for(int i=0;i<4;++i) {
            if(i==k) continue;
            const double factor=a[i][k];
            for(int j=k;j<8;++j) a[i][j]-=factor*a[k][j];
        }
    }
    glm::mat4 result(0.f);
    for(int row=0;row<4;++row)
        for(int col=0;col<4;++col) result[col][row]=float(a[row][col+4]);
    return result;
}

} // namespace cc
