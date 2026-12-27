#pragma once
#include "camera.hpp"
#include <memory>
#include <filesystem>

namespace cc {

struct RenderData;

class Renderer {
    std::unique_ptr<RenderData> data;
public:
    Renderer(const std::filesystem::path& shaders);
    ~Renderer();
    void draw(const Camera& camera,Game& game);
};

void instruments(Mesh& m,const Game& g);

void beams(std::vector<Vertex>& v,const Camera& camera,const Game& g);
} // namespace cc