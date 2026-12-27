#pragma once
#include "mesh.hpp"

namespace cc {

struct Bvh {
    std::vector<glm::vec4> data;
    void build(const std::vector<Vertex>& vertices);
};

} // namespace cc