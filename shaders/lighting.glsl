// 线性 HDR 辐亮度。光栅化片元和次级光线的三角形命中共用此文件。
uniform vec3 eye;
uniform vec4 boundary[5];
uniform bool hasPrism;
uniform bool quality;
uniform float opened;
uniform mat4 lightVP[2];
uniform sampler2DShadow shadowA, shadowB;
const float PI=3.14159265;
const vec3 emitA=vec3(-1.6,3.34,-1.28);
const vec3 emitB=vec3(1.85,3.34,1.45);

// 入射方向、法线均为单位向量。镜面反射仅反转法向分量。
vec3 reflectedRay(vec3 d,vec3 n) {
    return d-2.*dot(d,n)*n;
}

// n 指向入射侧，eta = n_in / n_out。由 Snell 定律计算切向分量，
// 再由单位长度约束求法向分量。根号内为负时不穿过界面。
vec3 dielectricRay(vec3 d,vec3 n,float eta,out bool totalReflection) {
    float c=clamp(-dot(d,n),0.,1.);
    float k=1.-eta*eta*(1.-c*c);
    totalReflection=k<0.;
    if(totalReflection) return reflectedRay(d,n);
    return normalize(eta*d+(eta*c-sqrt(k))*n);
}

float hash3(vec3 p){
    p=fract(p*.1031);
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float valueNoise(vec3 p){
    vec3 i=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    vec2 q=vec2(0,1);
    return mix(mix(mix(hash3(i),hash3(i+q.yxx),f.x),mix(hash3(i+q.xyx),hash3(i+q.yyx),f.x),f.y),
               mix(mix(hash3(i+q.xxy),hash3(i+q.yxy),f.x),mix(hash3(i+q.xyy),hash3(i+1.),f.x),f.y),f.z);
}

// 透视深度图与照明共用灯位，两侧阴影随支架和镜片位置独立变化。
float visibility(sampler2DShadow sm,mat4 m,vec3 p,vec3 n,vec3 l) {
    vec4 h=m*vec4(p+n*.003,1.);
    if(h.w<.12) return 1.;
    vec3 q=h.xyz/h.w*.5+.5;
    float border=max(abs(q.x-.5),abs(q.y-.5));
    if(border>.5 || q.z>=1.) return 1.;
    q.z-=(.00010+.00037*(1.-max(0.,dot(n,normalize(l)))))/max(.45,h.w*.44);
    float s=texture(sm,q); // 深度比较纹理使用线性过滤，硬件返回 2×2 滤波后的可见度
    return mix(s,1.,smoothstep(.43,.5,border));
}
vec3 fresnel(vec3 f0,float cosine) {
    return f0+(1.-f0)*pow(clamp(1.-cosine,0.,1.),5.);
}
struct Surface {
    vec3 albedo, f0;
    float rough,metal;
};
Surface surfaceAt(vec3 p, int m, vec3 c, inout vec3 n) {
    vec3 base=pow(max(c,vec3(0)),vec3(2.2));
    float a=valueNoise(p*7.2);
    float grain=quality?valueNoise(p*173.)-.5:0.;
    float rough=.72,metal=0.;
    if(m==0 || m==5) {
        // 石材的多尺度明度和微法线变化。
        float b=valueNoise(p*36.);
        base*=.56+.48*a+.32*b+.24*grain;
        n=normalize(n+vec3(grain,b-.5,valueNoise(p.zxy*66.)-.5)*(m==0?.20:.08));
        rough=m==0?.81:.46;
    } else if(m==1) {
        vec3 w=p*vec3(1.7,34,14);
        float rings=.5+.5*sin(6.*(w.y+w.z)+10.*valueNoise(w*.35));
        base*=.50+.32*rings+.46*valueNoise(w)+grain*.22;
        rough=.46-.1*rings;
    } else if(m==2 || m==3) {
        base*=.83+.20*a+grain*.17;
        metal=m==2?.88:.58;
        rough=(m==2?.29:.41)+.11*(a-.5)+grain*.12;
        n=normalize(n+vec3(grain,a-.5,grain*.35)*.025);
    } else if(m==4){
        // 带半光清漆的深色台面。
        base*=.77+.41*a+.17*grain;
        rough=.43;
    }
    return Surface(base,mix(vec3(.04),base,metal),rough,metal);
}

// Phong 光照明模型：漫反射加理想镜面反射高光。粗糙度映射为高光指数，
// 保留 Schlick 菲涅尔与距离衰减。
vec3 direct(Surface s,vec3 n,vec3 v,vec3 l,vec3 flux,float radius) {
    float d2=max(.0001,dot(l,l));
    float dist=sqrt(d2);
    l/=dist;
    float nl=clamp(dot(n,l),0.,1.);
    if(nl<=0.)return vec3(0);
    vec3 r=reflect(-l,n);
    float rv=max(dot(r,v),0.);
    float shininess=mix(160.,6.,clamp(s.rough,0.,1.))*.75;
    float spec=pow(rv,shininess)*(shininess+2.)/(2.*PI);
    vec3 f=fresnel(s.f0,clamp(dot(n,v),0.,1.));
    vec3 diffuse=(1.-f)*(1.-s.metal)*s.albedo/PI;
    return (diffuse+f*spec)*nl*flux/(d2+radius*radius);
}

// 截取台面到灯的有限线段中位于棱镜内部的部分，按玻璃内行程估计直射光衰减。
vec3 transmitted(vec3 p,vec3 l) {
    if(!hasPrism || p.y>1.0 || p.y<.86 || dot(p.xz,p.xz)>4.) return vec3(1.);
    float lo=0.,hi=1.;
    for(int i=0;i<5;i++){
        float b=dot(l,boundary[i].xyz);
        float a=boundary[i].w-dot(p,boundary[i].xyz);
        if(abs(b)<.000001) {if(a<0.)return vec3(1.);continue;}
        if(b>0.) hi=min(hi,a/b);
        else lo=max(lo,a/b);
    }
    float distanceInGlass=length(l)*max(0.,hi-lo);
    return exp(-distanceInGlass*vec3(1.8,1.16,.86));
}
vec3 shade(vec3 p,vec3 n,vec3 v,vec3 c,int m) {
    if(m==6) return pow(max(vec3(0),c),vec3(2.2))*4.1;
    if(m==11) {
        float clouds=valueNoise(p*.85)+.22*valueNoise(p*4.3);
        return vec3(.09,.245,.43)*(.24+.65*(p.y-1.1)+.43*clouds);
    }
    if(dot(n,v)<0.) n=-n;
    vec3 normal=n;
    Surface s=surfaceAt(p,m,c,n);
    float edges=min(6.-abs(p.x),5.25-abs(p.z-.25));
    float occlusion=.45+.55*smoothstep(0.,.63,min(max(.0,p.y)+.10,abs(edges)+.10));
    vec3 hemi=mix(vec3(.11,.083,.056),vec3(.19,.255,.335),n.y*.5+.5);
    vec3 result=s.albedo*hemi*(1.-s.metal*.65)*occlusion;

    // 宽光源的反射方向选取最接近观察光线的灯条位置。
    vec3 r=reflectedRay(-v,n);
    vec3 la=emitA-p,lb=emitB-p;
    float va=visibility(shadowA,lightVP[0],p,normal,la);
    float vb=visibility(shadowB,lightVP[1],p,normal,lb);
    la.x+=clamp((r*max(0.,dot(r,la))-la).x,-.72,.72)*.72;
    lb.x+=clamp((r*max(0.,dot(r,lb))-lb).x,-.72,.72)*.72;
    result+=direct(s,n,v,la,vec3(19.,14.4,9.3)*(.09+.91*va)*transmitted(p,emitA-p),.37);
    result+=direct(s,n,v,lb,vec3(13.,11.8,10.6)*(.09+.91*vb)*transmitted(p,emitB-p),.37);
    // 最近的黄铜壁灯及侧窗蓝色天光。
    vec3 b=vec3(0,2.55,0);
    if(abs(p.x)-.75>abs(p.z-.25)) {
        b.x=sign(p.x)*5.62;
        b.z=clamp(round((p.z-.25)/4.),-1.,1.)*4.+.25;
    } else if(p.z<0.) {
        b.z=-4.62; b.x=p.x < -2.075 ? -4.90 : (p.x<2.50?.75:4.25);
    } else {
        b.z=5.12; b.x=round(p.x/4.9)*4.9;
    }
    result+=direct(s,n,v,b-p,vec3(4.25,2.03,.74),.37);
    vec3 windowPos=(p.x<0.?vec3(-5.8,2.8,2.25):vec3(5.8,2.8,-1.75));
    result+=direct(s,n,v,windowPos-p,vec3(5.4,11.8,24.6),1.13);
    if(opened>.0)
        result+=direct(s,n,v,vec3(2.5,1.45,-5.42)-p,vec3(38.,26.,13.)*opened,.9);
    // 室内低频环境光反射，抛光金属沿掠射方向更亮。
    float rim=pow(1.-max(0.,min(1.,dot(n,v))),4.);
    vec3 env=mix(vec3(.072,.068,.057),vec3(.43,.48,.56),smoothstep(-.38,.95,r.y));
    result+=env*(s.f0+rim*(1.-s.f0))*(.60-.44*s.rough);
    return max(result,vec3(0));
}

