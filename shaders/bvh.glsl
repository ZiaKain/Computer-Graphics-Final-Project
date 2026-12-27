// 由 render.cpp 拼接到 GLSL 330 片元程序。见 src/bvh.cpp 的节点与三角形布局。
uniform samplerBuffer staticTree;
uniform samplerBuffer movingTree;

struct SurfaceHit {
    float t;
    vec3 n;
    vec3 color;
    int mat;
};

// 对三个轴分别求射线穿过两平面之间的 t 区间，再取区间交集。
bool hitBounds(vec3 o,vec3 invDir,vec3 lo,vec3 hi,float nearest) {
    vec3 a=(lo-o)*invDir, b=(hi-o)*invDir;
    vec3 entry=min(a,b), leave=max(a,b);
    return max(max(entry.x,entry.y),max(entry.z,0.0))
        <= min(min(leave.x,leave.y),min(leave.z,nearest));
}

void traceTree(samplerBuffer tree,vec3 o,vec3 d,vec3 invDir,inout SurfaceHit hit) {
    int node=0, endNode=int(texelFetch(tree,0).w);
    int best=-1;
    vec2 uv=vec2(0.0);
    // 前序遍历无需保存栈。未命中或者已经处理完叶子时，直接跳到子树末尾。
    while(node<endNode) {
        vec4 lo=texelFetch(tree,node);
        vec4 hi=texelFetch(tree,node+1);
        if(hitBounds(o,invDir,lo.xyz,hi.xyz,hit.t)) {
            int count=int(hi.w);
            if(count<0) {
                node+=2;
                continue;
            }
            for(int i=0;i<count;++i) {
                int idx=node+2+i*6;
                vec3 p=texelFetch(tree,idx).xyz;
                vec3 e1=texelFetch(tree,idx+1).xyz;
                vec3 e2=texelFetch(tree,idx+2).xyz;
                // Möller–Trumbore 双面求交，解 o+t*d=p+u*e1+v*e2。
                vec3 q=cross(d,e2);
                float det=dot(e1,q);
                if(abs(det)<1e-12) continue;
                vec3 w=o-p, r=cross(w,e1);
                float u=dot(w,q)/det, v=dot(d,r)/det;
                float t=dot(e2,r)/det;
                if(u>=-1e-6 && v>=-1e-6 && u+v<=1.000001 && t>2e-5 && t<hit.t) {
                    hit.t=t;
                    best=idx;
                    uv=vec2(u,v);
                }
            }
        }
        node=int(lo.w);
    }
    if(best<0) return;

    // 只对最近命中的三角形读取材质和顶点法线。
    vec4 v0=texelFetch(tree,best), e1=texelFetch(tree,best+1), e2=texelFetch(tree,best+2);
    vec4 n0=texelFetch(tree,best+3);
    vec3 n1=texelFetch(tree,best+4).xyz, n2=texelFetch(tree,best+5).xyz;
    vec3 n=n0.xyz*(1.0-uv.x-uv.y)+n1*uv.x+n2*uv.y;
    if(dot(n,n)<1e-14) n=cross(e1.xyz,e2.xyz);
    hit.n=normalize(dot(n,d)>0.0 ? -n : n);
    hit.color=vec3(v0.w,e1.w,e2.w);
    hit.mat=int(n0.w);
}

void traceScene(vec3 o,vec3 d,inout SurfaceHit hit) {
    // 与某坐标轴垂直时避免 (lo-o)*Inf 产生 NaN。
    vec3 invDir=1.0/mix(d,vec3(1e-18),lessThan(abs(d),vec3(1e-18)));
    traceTree(movingTree,o,d,invDir,hit);
    traceTree(staticTree,o,d,invDir,hit);
}
