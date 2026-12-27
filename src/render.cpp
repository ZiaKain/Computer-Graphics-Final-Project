#include "render.hpp"
#include "bvh.hpp"
#include <algorithm>
#define GLAD_GL_IMPLEMENTATION
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <stdexcept>
#include <iostream>

namespace cc {

namespace fs=std::filesystem;

namespace {

GLuint compile(const fs::path& path, GLenum type) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Missing shader: "+path.u8string());
    std::string source((std::istreambuf_iterator<char>(input)),{});
    for(const char* file:{"lighting.glsl","bvh.glsl"}) {
        std::string directive=std::string("#include \"")+file+"\"";
        auto pos=source.find(directive);
        if(pos==std::string::npos) continue;
        std::ifstream include(path.parent_path()/file);
        if(!include) throw std::runtime_error("Missing shader include: "+std::string(file));
        source.replace(pos,directive.size(),std::string(std::istreambuf_iterator<char>(include),{}));
    }
    auto s=source.c_str();
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&s,nullptr);
    glCompileShader(shader);
    int ok; glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) {
        char error[2048]; glGetShaderInfoLog(shader,sizeof(error),nullptr,error);
        throw std::runtime_error(path.u8string()+"\n"+error);
    }
    return shader;
}

struct Program {
    GLuint id;
    Program(fs::path vert,fs::path frag) {
        id=glCreateProgram();
        auto vs=compile(vert,GL_VERTEX_SHADER),fs=compile(frag,GL_FRAGMENT_SHADER);
        glAttachShader(id,vs); glAttachShader(id,fs); glLinkProgram(id);
        glDeleteShader(vs); glDeleteShader(fs);
        int ok; glGetProgramiv(id,GL_LINK_STATUS,&ok);
        if (!ok) {
            char error[2048]; glGetProgramInfoLog(id,sizeof(error),nullptr,error);
            throw std::runtime_error(error);
        }
    }
    ~Program(){glDeleteProgram(id);}
    void use(){glUseProgram(id);}
    int loc(const char* name){return glGetUniformLocation(id,name);}
    void matrix(const char* name,const glm::mat4& m){glUniformMatrix4fv(loc(name),1,GL_FALSE,glm::value_ptr(m));}
};

struct Buffer {
    GLuint vao,vbo;
    GLsizei count=0;
    Buffer(){
        glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo);
        glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        for(int i=0;i<4;i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i,i==3?1:3,GL_FLOAT,GL_FALSE,sizeof(Vertex), reinterpret_cast<void*>(sizeof(V)*i));
        }
    }
    ~Buffer(){glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);}
    void load(const std::vector<Vertex>& v, GLenum mode=GL_DYNAMIC_DRAW) {
        count=GLsizei(v.size());
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,sizeof(Vertex)*count,v.data(),mode);
    }
    void draw() const {
        if(!count) return;
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES,0,count);
    }
};

void checkFbo(){
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("OpenGL framebuffer incomplete");
}

struct TreeBuffer {
    Bvh tree;
    GLuint tex,buf;
    TreeBuffer(){glGenTextures(1,&tex); glGenBuffers(1,&buf);}
    ~TreeBuffer(){glDeleteTextures(1,&tex);glDeleteBuffers(1,&buf);}
    void load(const std::vector<Vertex>& mesh, GLenum usage=GL_DYNAMIC_DRAW) {
        tree.build(mesh);
        GLint limit=0;glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE,&limit);
        if(tree.data.size()>size_t(limit)) throw std::runtime_error("Scene exceeds texture buffer limit");
        glBindBuffer(GL_TEXTURE_BUFFER,buf);
        glBufferData(GL_TEXTURE_BUFFER,tree.data.size()*sizeof(glm::vec4),tree.data.data(),usage);
        glBindTexture(GL_TEXTURE_BUFFER,tex);
        glTexBuffer(GL_TEXTURE_BUFFER,GL_RGBA32F,buf);
    }
};

enum class Map { Color, Depth, Shadow };

void texture(GLuint tex,int w,int h,Map type) { // FBO挂载纹理
    bool depth=type!=Map::Color;
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexImage2D(GL_TEXTURE_2D,0,depth?GL_DEPTH_COMPONENT24:GL_RGBA16F,w,h,0, depth?GL_DEPTH_COMPONENT:GL_RGBA,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,type==Map::Depth?GL_NEAREST:GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,!depth?GL_LINEAR_MIPMAP_LINEAR:type==Map::Depth?GL_NEAREST:GL_LINEAR);
    if(type==Map::Shadow) glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
    if(!depth) glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,6);
    glFramebufferTexture2D(GL_FRAMEBUFFER,depth?GL_DEPTH_ATTACHMENT:GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
}

void bind(Program& p,const char* name,int unit,GLuint tex,GLenum target=GL_TEXTURE_2D) {
    glActiveTexture(GL_TEXTURE0+unit);
    glBindTexture(target,tex);
    glUniform1i(p.loc(name),unit);
}

}

struct RenderData {
    Program scene,optical,depth,beam,resolve,finish;
    Buffer room,props,glass,rays,mirrorCaster;
    TreeBuffer staticTree,movingTree;
    GLuint fbo[5],tableDepth,textures[5],multi[2]{};
    int sampleLimit=0;
    int width=0,height=0,samples=0,rw=0,rh=0;
    bool guide=false,comparing=false;
    Params params;
    Kind selected=Kind::None;
    std::array<bool,3> lights{};
    double prevOpen=-1;
    static constexpr int shadowSize=2048;
    glm::mat4 lightVP[2];
    RenderData(const fs::path& dir) :
        scene(dir/"scene.vert",dir/"scene.frag"),optical(dir/"scene.vert",dir/"optical.frag"),
        depth(dir/"scene.vert",dir/"depth.frag"),beam(dir/"scene.vert",dir/"beam.frag"),
        resolve(dir/"screen.vert",dir/"resolve.frag"),
        finish(dir/"screen.vert",dir/"finish.frag") {
        Mesh m;
        buildRoom(m); buildCeiling(m);
        room.load(m.solid,GL_STATIC_DRAW);staticTree.load(m.solid,GL_STATIC_DRAW);
        glGenFramebuffers(5,fbo); glGenRenderbuffers(1,&tableDepth); glGenTextures(5,textures);
        int colorLimit=0,depthLimit=0,maxSize=0;
        glGetIntegerv(GL_MAX_COLOR_TEXTURE_SAMPLES,&colorLimit);
        glGetIntegerv(GL_MAX_DEPTH_TEXTURE_SAMPLES,&depthLimit);
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maxSize);
        sampleLimit=std::min({colorLimit,depthLimit,maxSize>=2560?8:4});
        const V lamps[2]={{-1.6f,3.34f,-1.28f},{1.85f,3.34f,1.45f}};
        for(int i=0;i<2;i++) {
            lightVP[i]=perspectiveMatrix(130.f*pi/180.f,1.f,.12f,14.f)* viewMatrix(lamps[i],lamps[i]-V(0,1,0),V(0,0,-1));
            glBindFramebuffer(GL_FRAMEBUFFER,fbo[2+i]);
            texture(textures[2+i],shadowSize,shadowSize,Map::Shadow);
            glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);checkFbo(); //阴影贴图不需要颜色输出 关闭颜色写入读取
        }
    }
    ~RenderData(){
        glDeleteFramebuffers(5,fbo);glDeleteRenderbuffers(1,&tableDepth);glDeleteTextures(2,multi);glDeleteTextures(5,textures);
    }
    
    bool multisample(int w,int h,int n) {
        glBindFramebuffer(GL_FRAMEBUFFER,fbo[0]);
        glDeleteTextures(2,multi);
        multi[0]=multi[1]=0;
        if(!n) return true;
        glGenTextures(2,multi);
        for(int i=0;i<2;i++) {
            glBindTexture(GL_TEXTURE_2D_MULTISAMPLE,multi[i]);
            glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE,n, i?GL_DEPTH_COMPONENT24:GL_RGBA16F,w,h,GL_TRUE);
            GLenum err=glGetError();
            if(err==GL_OUT_OF_MEMORY || err==GL_INVALID_OPERATION || err==GL_INVALID_VALUE) return false;
            if(err!=GL_NO_ERROR) throw std::runtime_error("MSAA allocation error "+std::to_string(err));
            int actual=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D_MULTISAMPLE,0,GL_TEXTURE_SAMPLES,&actual);
            if(actual!=n) return false;
            glFramebufferTexture2D(GL_FRAMEBUFFER,i?GL_DEPTH_ATTACHMENT:GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE,multi[i],0);
        }
        return glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    }

    void resize(int screenWidth,int screenHeight,Game& g) {
        g.ultraAvailable=sampleLimit>=8;
        if(g.quality==Quality::Ultra && !g.ultraAvailable) g.quality=Quality::Showcase;
        int w=screenWidth,h=screenHeight;
        if(g.quality==Quality::Ultra) {
            double scale=std::min(2560./w,1440./h);
            w=std::max(1,int(std::lround(w*scale)));
            h=std::max(1,int(std::lround(h*scale)));
        }
        int n=g.quality==Quality::Ultra ? 8 :
              g.quality==Quality::Showcase && sampleLimit>=4 ? 4 : 0;
        if(width==w && height==h && samples==n) return;
        if(!multisample(w,h,n)) {
            width=0;
            sampleLimit=n==8?4:0;
            if(n==8) g.quality=Quality::Showcase;
            resize(screenWidth,screenHeight,g);
            return;
        }
        width=w; height=h; samples=n;
        glBindFramebuffer(GL_FRAMEBUFFER,fbo[1]);
        texture(textures[0],w,h,Map::Color);texture(textures[1],w,h,Map::Depth);checkFbo();
        glBindFramebuffer(GL_FRAMEBUFFER,fbo[4]);
        rw=std::max(1,w/(n?2:3));rh=std::max(1,h/(n?2:3));
        texture(textures[4],rw,rh,Map::Color);
        glBindRenderbuffer(GL_RENDERBUFFER,tableDepth);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,rw,rh);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,tableDepth);
        checkFbo();
    }

    void resolveSamples() {
        glBindFramebuffer(GL_FRAMEBUFFER,fbo[1]);
        resolve.use();
        bind(resolve,"colorMS",0,multi[0],GL_TEXTURE_2D_MULTISAMPLE);
        bind(resolve,"depthMS",1,multi[1],GL_TEXTURE_2D_MULTISAMPLE);
        glUniform1i(resolve.loc("sampleCount"),samples);
        glDepthFunc(GL_ALWAYS);
        glDrawArrays(GL_TRIANGLES,0,3);
        glDepthFunc(GL_LESS);
    }
    
    void geometry(const Game& g) {
        std::array<bool,3> now{};
        for(int i=0;i<3;i++)
            now[i]=g.tutorial ? (i<2 && g.targets[i]) : g.unlocked || g.result.lit(i);
        if(comparing==g.compare && guide==g.tutorial && selected==g.selected && params.mirror==g.params.mirror &&
           params.prism==g.params.prism && params.lens==g.params.lens && params.lensEnabled==g.params.lensEnabled &&
           params.filtersEnabled==g.params.filtersEnabled && params.filters==g.params.filters && now==lights && g.open==prevOpen) return;
        Mesh m;instruments(m,g);buildDoor(m,float(g.open),now,g.tutorial);
        comparing=g.compare;
        if(comparing) {
            const Material hidden=g.selected==Kind::Mirror?MirrorMetal:g.selected==Kind::Prism?Glass: g.selected==Kind::FilterA?FilterGlassA:g.selected==Kind::FilterB?FilterGlassB:LensGlass;
            m.glass.erase(std::remove_if(m.glass.begin(),m.glass.end(),[&](const Vertex& v) {
                return int(v.material)==hidden;
            }),m.glass.end());
        }
        props.load(m.solid);glass.load(m.glass);
        std::vector<Vertex> mirror;
        for(auto& v:m.glass) if(int(v.material)==MirrorMetal) mirror.push_back(v);
        mirrorCaster.load(mirror);
        m.solid.insert(m.solid.end(),m.glass.begin(),m.glass.end());
        movingTree.load(m.solid);
        guide=g.tutorial; params=g.params; selected=g.selected; lights=now; prevOpen=g.open;
        depth.use();
        for(int i=0;i<2;i++) {
            glBindFramebuffer(GL_FRAMEBUFFER,fbo[2+i]);
            glViewport(0,0,shadowSize,shadowSize);glClear(GL_DEPTH_BUFFER_BIT);
            depth.matrix("vp",lightVP[i]);
            room.draw();props.draw();mirrorCaster.draw();
        }
    }

    void lighting(Program& p,const Camera& cam,const Game& g) {
        p.use();
        p.matrix("vp",cam.vp);
        p.matrix("lightVP[0]",lightVP[0]);
        p.matrix("lightVP[1]",lightVP[1]);
        glUniform3fv(p.loc("eye"),1,glm::value_ptr(cam.eye));
        glUniform1i(p.loc("quality"),g.quality!=Quality::Performance);
        glUniform1f(p.loc("opened"),float(g.open));
        glm::vec4 planes[5];
        for(int i=0;i<3;i++) {
            Vec a=g.scene.prism[i],b=g.scene.prism[(i+1)%3];
            Vec n=unit(perp(b-a)); // 归一化三棱镜侧面法线
            if(dot(n,g.scene.prismCenter-a)>0) n=-n; // out
            planes[i]=glm::vec4(world(n,0),float(dot(n,a))); // nP=d
        }
        planes[3]={0,1,0,prismHigh};planes[4]={0,-1,0,-prismLow};
        glUniform4fv(p.loc("boundary[0]"),5,glm::value_ptr(planes[0]));
        glUniform1i(p.loc("hasPrism"),!g.tutorial && !(g.compare && g.selected==Kind::Prism));
        bind(p,"shadowA",0,textures[2]);bind(p,"shadowB",1,textures[3]);
    }

    void opaque(const Camera& cam,const Game& g,bool tablePass) { // 绘制不透明物体
        lighting(scene,cam,g);
        glUniform2f(scene.loc("viewport"),float(width),float(height));
        glUniform1i(scene.loc("tablePass"),tablePass);
        bind(scene,"reflected",4,tablePass?0:textures[4]);
        room.draw();props.draw();
    }

    void optics(const Camera& cam,const Game& g) { // 玻璃追迹
        if(!glass.count) return;
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE); // 关闭颜色写入只更新深度缓冲 深度预通道
        depth.use();
        depth.matrix("vp",cam.vp);
        glass.draw();
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glDepthFunc(GL_EQUAL); // 只有当前片元的深度值等于深度缓冲里已经存好的值，才通过测试、继续执行片元着色器
        lighting(optical,cam,g);
        bind(optical,"staticTree",2,staticTree.tex,GL_TEXTURE_BUFFER);
        bind(optical,"movingTree",3,movingTree.tex,GL_TEXTURE_BUFFER);
        glUniform3fv(optical.loc("lensCenter"),1,glm::value_ptr(world(g.scene.lensCenter)));
        glUniform3fv(optical.loc("lensAxis"),1,glm::value_ptr(world(g.scene.lensAxis,0)));
        glUniform1f(optical.loc("focal"),float(g.params.focal));
        glUniform1f(optical.loc("aperture"),float(g.scene.lensRadius));
        glass.draw();
        glDepthFunc(GL_LESS);
    }

    void lightBeams(const Camera& cam,const Game& g){
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
        std::vector<Vertex> v;
        v.reserve(g.result.segments.size()*24);
        beams(v,cam,g);
        beam.use();
        beam.matrix("vp",cam.vp);
        rays.load(v);rays.draw();
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
};

Renderer::Renderer(const fs::path& p):data(new RenderData(p)){}

Renderer::~Renderer()=default;

void Renderer::draw(const Camera& camera,Game& g) {
    auto& d=*data;
    int w=int(camera.width),h=int(camera.height);
    if(w<=0 || h<=0) return;
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    d.resize(w,h,g);d.geometry(g);
    glClearColor(.006f,.012f,.015f,1);
    Camera mirrored=camera;
    glm::mat4 flip(1.f);flip[1][1]=-1;flip[3][1]=1.76f;
    mirrored.vp=camera.vp*flip;
    mirrored.eye.y=1.76f-camera.eye.y;
    mirrored.up.y*=-1;mirrored.forward.y*=-1;mirrored.right.y*=-1;
    glBindFramebuffer(GL_FRAMEBUFFER,d.fbo[4]);glViewport(0,0,d.rw,d.rh);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    d.opaque(mirrored,g,true);
    if(g.quality!=Quality::Performance && !g.closeup) d.optics(mirrored,g);
    d.lightBeams(mirrored,g);
    glBindFramebuffer(GL_FRAMEBUFFER,d.fbo[d.samples?0:1]);glViewport(0,0,d.width,d.height);
    glActiveTexture(GL_TEXTURE4);glBindTexture(GL_TEXTURE_2D,d.textures[4]);glGenerateMipmap(GL_TEXTURE_2D);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    d.opaque(camera,g,false);d.optics(camera,g);d.lightBeams(camera,g);
    if(d.samples) d.resolveSamples();
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glViewport(0,0,w,h);
    d.finish.use();
    bind(d.finish,"hdr",0,d.textures[0]);
    glGenerateMipmap(GL_TEXTURE_2D);
    glDrawArrays(GL_TRIANGLES,0,3);
}
} // namespace cc