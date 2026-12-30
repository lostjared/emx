#include "gl_batch.hpp"
#include "window_const.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <cstddef>
#include <stdexcept>

namespace game {
namespace {
static_assert(WINDOW_SIZE_WIDTH > 0 && WINDOW_SIZE_HEIGHT > 0);

template<class T>
T load(const char *symbol) {
    auto proc = SDL_GL_GetProcAddress(symbol);
    if (!proc) throw std::runtime_error(std::string("Missing OpenGL function ") + symbol);
    return reinterpret_cast<T>(proc);
}

} // namespace

// Windows only exports OpenGL 1.1 directly. Resolve the core functions once
// a context is current, including when the viewer is reinitialized.
struct GLFunctions {
#define GL_PROC(type, name) type name = load<type>("gl" #name)
    GL_PROC(PFNGLCREATESHADERPROC, CreateShader);
    GL_PROC(PFNGLSHADERSOURCEPROC, ShaderSource);
    GL_PROC(PFNGLCOMPILESHADERPROC, CompileShader);
    GL_PROC(PFNGLGETSHADERIVPROC, GetShaderiv);
    GL_PROC(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog);
    GL_PROC(PFNGLDELETESHADERPROC, DeleteShader);
    GL_PROC(PFNGLCREATEPROGRAMPROC, CreateProgram);
    GL_PROC(PFNGLATTACHSHADERPROC, AttachShader);
    GL_PROC(PFNGLLINKPROGRAMPROC, LinkProgram);
    GL_PROC(PFNGLGETPROGRAMIVPROC, GetProgramiv);
    GL_PROC(PFNGLGETPROGRAMINFOLOGPROC, GetProgramInfoLog);
    GL_PROC(PFNGLUSEPROGRAMPROC, UseProgram);
    GL_PROC(PFNGLDELETEPROGRAMPROC, DeleteProgram);
    GL_PROC(PFNGLGENVERTEXARRAYSPROC, GenVertexArrays);
    GL_PROC(PFNGLBINDVERTEXARRAYPROC, BindVertexArray);
    GL_PROC(PFNGLDELETEVERTEXARRAYSPROC, DeleteVertexArrays);
    GL_PROC(PFNGLGENBUFFERSPROC, GenBuffers);
    GL_PROC(PFNGLBINDBUFFERPROC, BindBuffer);
    GL_PROC(PFNGLBUFFERDATAPROC, BufferData);
    GL_PROC(PFNGLDELETEBUFFERSPROC, DeleteBuffers);
    GL_PROC(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray);
    GL_PROC(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer);
#undef GL_PROC
};

namespace {
const char *vertexSource = R"glsl(#version 330 core
layout(location=0) in vec2 position;
layout(location=1) in vec2 texcoord;
layout(location=2) in vec4 color;
out vec2 uv;
out vec4 tint;
void main() {
    gl_Position = vec4(position, 0.0, 1.0);
    uv = texcoord;
    tint = color;
}
)glsl";

const char *fragmentSource = R"glsl(#version 330 core
uniform sampler2D sprite;
in vec2 uv;
in vec4 tint;
out vec4 pixel;
void main() {
    pixel = texture(sprite, uv) * tint;
}
)glsl";

void attach(const GLFunctions &gl, GLuint program, GLenum type, const char *source) {
    GLuint shader = gl.CreateShader(type);
    gl.ShaderSource(shader, 1, &source, nullptr);
    gl.CompileShader(shader);
    GLint ok;
    gl.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        gl.GetShaderInfoLog(shader, sizeof(log), nullptr, log);
        gl.DeleteShader(shader);
        throw std::runtime_error(std::string("Shader compile failed: ") + log);
    }
    gl.AttachShader(program, shader);
    gl.DeleteShader(shader);
}
} // namespace

GLBatch::GLBatch() : functions(std::make_unique<GLFunctions>()) {
    const auto &gl = *functions;
    program = gl.CreateProgram();
    try {
        attach(gl, program, GL_VERTEX_SHADER, vertexSource);
        attach(gl, program, GL_FRAGMENT_SHADER, fragmentSource);
        gl.LinkProgram(program);
        GLint ok;
        gl.GetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[1024]{};
            gl.GetProgramInfoLog(program, sizeof(log), nullptr, log);
            throw std::runtime_error(std::string("Shader link failed: ") + log);
        }
    } catch (...) {
        gl.DeleteProgram(program);
        throw;
    }
    gl.UseProgram(program);
    gl.GenVertexArrays(1, &vao);
    gl.BindVertexArray(vao);
    gl.GenBuffers(1, &vbo);
    gl.BindBuffer(GL_ARRAY_BUFFER, vbo);
    gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                           reinterpret_cast<void*>(offsetof(Vertex, u)));
    gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
                           reinterpret_cast<void*>(offsetof(Vertex, r)));
    for (int i = 0; i < 3; ++i) gl.EnableVertexAttribArray(i);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

GLBatch::~GLBatch() {
    const auto &gl = *functions;
    gl.DeleteBuffers(1, &vbo);
    gl.DeleteVertexArrays(1, &vao);
    gl.UseProgram(0);
    gl.DeleteProgram(program);
}

void GLBatch::quad(unsigned texture, const Rect &dst, const Color &tint,
                   float u0, float v0, float u1, float v1) {
    if (dst.w <= 0 || dst.h <= 0 || dst.x >= WINDOW_SIZE_WIDTH || dst.y >= WINDOW_SIZE_HEIGHT ||
        dst.x + dst.w <= 0 || dst.y + dst.h <= 0) return;
    if (ranges.empty() || ranges.back().texture != texture)
        ranges.push_back({texture, int(vertices.size()), 0});
    ranges.back().count += 6;

    const float left = dst.x * (2.0f / WINDOW_SIZE_WIDTH) - 1;
    const float top = 1 - dst.y * (2.0f / WINDOW_SIZE_HEIGHT);
    const float right = (dst.x + dst.w) * (2.0f / WINDOW_SIZE_WIDTH) - 1;
    const float bottom = 1 - (dst.y + dst.h) * (2.0f / WINDOW_SIZE_HEIGHT);
    auto add = [&](float x, float y, float u, float v) {
        vertices.push_back({x, y, u, v, tint.r, tint.g, tint.b, 255});
    };
    add(left, top, u0, v0);
    add(left, bottom, u0, v1);
    add(right, bottom, u1, v1);
    add(left, top, u0, v0);
    add(right, bottom, u1, v1);
    add(right, top, u1, v0);
}

void GLBatch::flush() {
    if (vertices.empty()) return;
    functions->BufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STREAM_DRAW);
    for (const auto &range : ranges) {
        glBindTexture(GL_TEXTURE_2D, range.texture);
        glDrawArrays(GL_TRIANGLES, range.first, range.count);
    }
    vertices.clear();
    ranges.clear();
}

}
