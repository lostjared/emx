#include "window.hpp"
#include "gl_batch.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <cstdlib>
#include <ctime>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

namespace game {
namespace {

[[noreturn]] void fail(const std::string &operation) {
    throw std::runtime_error(operation + ": " + SDL_GetError());
}

using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
const Color white{255, 255, 255};

// Keep the decoded BMP for changes to its transparency key. Text and the
// one-pixel texture for solid rectangles have no need for a CPU copy.
struct Sprite {
    GLuint id = 0;
    int w = 0, h = 0;
    Surface pixels{nullptr, SDL_DestroySurface};

    Sprite() = default;
    Sprite(const Sprite &) = delete;
    Sprite &operator=(const Sprite &) = delete;
    ~Sprite() { if (id) glDeleteTextures(1, &id); }

    void upload(int width, int height, int pitch, const void *data) {
        w = width;
        h = height;
        if (!id) glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch / 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL texture upload failed");
    }

    void setKey(const Color &key) {
        for (int y = 0; y < pixels->h; ++y) {
            auto *p = static_cast<Uint8*>(pixels->pixels) + y * pixels->pitch;
            for (int x = 0; x < pixels->w; ++x, p += 4)
                p[3] = (p[0] == key.r && p[1] == key.g && p[2] == key.b) ? 0 : 255;
        }
        upload(pixels->w, pixels->h, pixels->pitch, pixels->pixels);
    }
};

Surface rgba(SDL_Surface *source) {
    Surface input(source, SDL_DestroySurface);
    if (!input) fail("Cannot decode image");
    Surface output(SDL_ConvertSurface(input.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!output) fail("Cannot convert image");
    return output;
}

struct Label {
    Sprite sprite;
    Font font = -1;
    std::string text;
};

class GLRenderer final : public RenderObject {
    SDL_Window *window = nullptr;
    SDL_GLContext context = nullptr;
    std::unique_ptr<GLBatch> batch;
    std::unique_ptr<Sprite> solid;
    std::vector<std::unique_ptr<Sprite>> images;
    std::vector<TTF_Font*> fonts;
    std::vector<SDL_Joystick*> sticks;
    std::vector<std::unique_ptr<Label>> labels;
    size_t labelIndex = 0;
    bool vsync = false;

    Image addImage(SDL_Surface *source, const Color *key) {
        auto sprite = std::make_unique<Sprite>();
        sprite->pixels = rgba(source);
        if (key) sprite->setKey(*key);
        else {
            auto *p = sprite->pixels.get();
            sprite->upload(p->w, p->h, p->pitch, p->pixels);
        }
        images.push_back(std::move(sprite));
        return int(images.size()) - 1;
    }

public:
    void init(const std::string &title, int width, int height) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK)) fail("SDL3 initialization");
        if (!TTF_Init()) fail("SDL3_ttf initialization");
        std::srand(unsigned(std::time(nullptr)));
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#ifdef __APPLE__
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
        window = SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_OPENGL);
        if (!window) fail("SDL3 OpenGL window");
        context = SDL_GL_CreateContext(window);
        if (!context) fail("OpenGL 3.3 core context");
        vsync = SDL_GL_SetSwapInterval(1);
        std::cout << "OpenGL " << glGetString(GL_VERSION) << " on " << glGetString(GL_RENDERER) << "\n";
        batch = std::make_unique<GLBatch>();
        solid = std::make_unique<Sprite>();
        const Uint8 pixel[] = {255,255,255,255};
        solid->upload(1, 1, 4, pixel);

        int count = 0;
        auto *ids = SDL_GetJoysticks(&count);
        for (int i = 0; i < count; ++i)
            if (auto *stick = SDL_OpenJoystick(ids[i])) sticks.push_back(stick);
        SDL_free(ids);
    }

    ~GLRenderer() override {
        // All GL resources must die while this thread still owns the context.
        releaseResources();
        solid.reset();
        batch.reset();
        for (auto *stick : sticks) SDL_CloseJoystick(stick);
        if (context) SDL_GL_DestroyContext(context);
        if (window) SDL_DestroyWindow(window);
        if (TTF_WasInit()) TTF_Quit();
        SDL_Quit();
    }

    void releaseResources() override {
        labels.clear();
        labelIndex = 0;
        images.clear();
        for (auto *font : fonts) TTF_CloseFont(font);
        fonts.clear();
    }

    void frame(GameObject &object) {
        const auto start = SDL_GetTicks();
        int width, height;
        if (!SDL_GetWindowSizeInPixels(window, &width, &height)) fail("Window size");
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT);
        labelIndex = 0;
        object.draw(this);
        batch->flush();
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("OpenGL draw failed");
        if (!SDL_GL_SwapWindow(window)) fail("OpenGL presentation");
        const auto elapsed = SDL_GetTicks() - start;
        if (!vsync && elapsed < 16) SDL_Delay(Uint32(16 - elapsed));
    }

    Image loadImage(const std::string &path) override { return loadImage(path, white); }
    Image loadImage(const std::string &path, const Color &key) override {
        return addImage(SDL_LoadBMP(path.c_str()), &key);
    }
    Image loadImage(char *bytes, int32_t size, const Color &key) override {
        auto *stream = SDL_IOFromConstMem(bytes, size);
        if (!stream) fail("Image stream");
        return addImage(SDL_LoadBMP_IO(stream, true), &key);
    }
    Texture loadTexture(const std::string &path) override {
        return addImage(SDL_LoadBMP(path.c_str()), nullptr);
    }
    void setImageColorKey(Image image, const Color &key) override {
        batch->flush();
        images.at(image)->setKey(key);
    }
    Size imageSize(Image image) override {
        if (image < 0 || size_t(image) >= images.size()) return {0,0};
        return {unsigned(images[image]->w), unsigned(images[image]->h)};
    }
    void drawAt(Image image, int x, int y) override { drawTinted(image, x, y, white); }
    void drawAt(Image image, const Point &p) override { drawAt(image, p.x, p.y); }
    void drawTinted(Image image, int x, int y, const Color &tint) override {
        const auto &s = *images.at(image);
        batch->quad(s.id, {x,y,s.w,s.h}, tint);
    }
    void fillRect(const Rect &dst, const Color &color) override {
        batch->quad(solid->id, dst, color);
    }
    void drawAtRect(Image image, const Rect &dst) override {
        batch->quad(images.at(image)->id, dst, white);
    }
    void drawTextureAtRect(Texture texture, const Rect &dst) override { drawAtRect(texture, dst); }
    void drawAtRect(Image image, const Rect &src, const Rect &dst) override {
        const auto &s = *images.at(image);
        if (s.w <= 0 || s.h <= 0) return;
        batch->quad(s.id, dst, white, float(src.x)/s.w, float(src.y)/s.h,
                    float(src.x+src.w)/s.w, float(src.y+src.h)/s.h);
    }
    void drawAtRect(Image image, int x, int y, int w, int h) override {
        drawAtRect(image, {x,y,w,h});
    }
    void drawAtRect(Image image, int x, int y, int w, int h, int dx, int dy, int dw, int dh) override {
        drawAtRect(image, {x,y,w,h}, {dx,dy,dw,dh});
    }

    Font loadFont(const std::string &path, int size) override {
        auto *font = TTF_OpenFont(path.c_str(), float(size));
        if (!font) fail("Cannot open font " + path);
        fonts.push_back(font);
        return int(fonts.size()) - 1;
    }
    void printText(Font font, const Point &p, const std::string &text, const Color &color) override {
        printText(font, p.x, p.y, text, color);
    }
    void printText(Font font, int x, int y, const std::string &text, const Color &color) override {
        if (text.empty()) return;
        // Reuse one texture per visible label, including when the score changes.
        if (labelIndex == labels.size()) labels.push_back(std::make_unique<Label>());
        auto &label = *labels[labelIndex++];
        auto &s = label.sprite;
        if (label.font != font || label.text != text) {
            auto bitmap = rgba(TTF_RenderText_Blended(fonts.at(font), text.data(), text.size(),
                                                       {255,255,255,255}));
            s.upload(bitmap->w, bitmap->h, bitmap->pitch, bitmap->pixels);
            label.font = font;
            label.text = text;
        }
        batch->quad(s.id, {x,y,s.w,s.h}, color);
    }

    unsigned int getTicks() override { return static_cast<unsigned>(SDL_GetTicks()); }
    bool keyDown(const Key &key) override {
        const bool *keys = SDL_GetKeyboardState(nullptr);
        static constexpr SDL_Scancode codes[] = {
            SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP,
            SDL_SCANCODE_DOWN, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_R
        };
        if (keys[codes[int(key)]]) return true;
        for (auto *stick : sticks) {
            if (key == Key::KEY_A && SDL_GetJoystickButton(stick, 0)) return true;
            if (key == Key::KEY_S && SDL_GetJoystickButton(stick, 1)) return true;
            if (key == Key::KEY_LEFT && SDL_GetJoystickAxis(stick, 0) < -8000) return true;
            if (key == Key::KEY_RIGHT && SDL_GetJoystickAxis(stick, 0) > 8000) return true;
            if (key == Key::KEY_UP && SDL_GetJoystickAxis(stick, 1) < -8000) return true;
            if (key == Key::KEY_DOWN && SDL_GetJoystickAxis(stick, 1) > 8000) return true;
        }
        return false;
    }
};

std::unique_ptr<GLRenderer> renderer;
} // namespace

bool Window::active = false;
GameObject *Window::current_object = nullptr;

bool Window::createWindow(const std::string &title, int w, int h) {
    try {
        auto candidate = std::make_unique<GLRenderer>();
        candidate->init(title, w, h);
        renderer = std::move(candidate);
        return true;
    } catch (const std::exception &error) {
        std::cerr << "SDL3 / OpenGL: " << error.what() << "\n";
        return false;
    }
}

void Window::init_object(GameObject *object) { object->init(renderer.get()); }
void Window::setObject(GameObject *object) { current_object = object; }

void Window::eventProc() {
    renderer->frame(*current_object);
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
            (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)) {
            active = false;
            return;
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
            dispatchKey(event.key.key, true);
        if (event.type == SDL_EVENT_KEY_UP) dispatchKey(event.key.key, false);
    }
}

int Window::loop() {
    if (!current_object || !renderer) return EXIT_FAILURE;
    active = true;
    while (active) eventProc();
    quit();
    return EXIT_SUCCESS;
}

void Window::releaseObject() {
    if (auto *object = std::exchange(current_object, nullptr)) object->release(renderer.get());
}

void Window::quit() {
    active = false;
    releaseObject();
    renderer.reset();
}
} // namespace game
