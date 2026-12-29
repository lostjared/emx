#pragma once

#include "game.hpp"
#include <vector>
#include <memory>

namespace game {
struct GLFunctions;

// One vertex upload per frame. Adjacent quads using the same texture share
// a draw call, without reordering transparent sprites.
class GLBatch {
public:
    GLBatch();
    ~GLBatch();
    GLBatch(const GLBatch &) = delete;
    GLBatch &operator=(const GLBatch &) = delete;
    void quad(unsigned texture, const Rect &dst, const Color &tint,
              float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
    void flush();
private:
    struct Vertex {
        float x, y, u, v;
        uint8_t r, g, b, a;
    };
    struct Range { unsigned texture; int first, count; };
    std::unique_ptr<GLFunctions> functions;
    std::vector<Vertex> vertices;
    std::vector<Range> ranges;
    unsigned program = 0, vao = 0, vbo = 0;
};

}
