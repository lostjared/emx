#define SDL_MAIN_HANDLED
#ifdef EMX_SDL3_GL
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#else
#include <SDL.h>
#endif
#include<cstdint>
#include"version.hpp"
#include"window.hpp"
#include"game_level.hpp"
#include<iostream>
#include"argz.hpp"
#include<string>

int main(int argc, char **argv) {

    SDL_SetMainReady();
    std::string assets_path;

    std::cout << argv[0] << " v" << GAME_VERSION << " (C) 2024 LostSideDead Software\n";
    int width = 1280, height = 720;
    bool previewFrame = false;
    std::string def_level, background, gfx_file;
#ifdef FOR_WASM
    // Animation frames continue after main returns.
    static game::GameLevel level;
    assets_path = "/assets";
    def_level = assets_path + "/levels/map.lvl";
    gfx_file = assets_path + "/img/level.gfx";
    background = assets_path + (argc > 1 && std::string(argv[1]) == "stars"
        ? "/img/backgrounds/bg1.bmp" : "/img/backgrounds/custom.bmp");
#else
    game::GameLevel level;
    if (argc == 2 && argv[1][0] != '-') {
        def_level = argv[1];
        argc = 1;
    }
    Argz<std::string> argz(argc, argv);
    argz.addOptionSingleValue('r', "resolution ex 1280x720")
    .addOptionDoubleValue('R', "resolution", "resolution ex: 1280x720")
    .addOptionSingleValue('l', "level file")
    .addOptionSingleValue ('b',"background image")
    .addOptionSingleValue('g', "Graphics Package")
    .addOptionSingle('h', "print help")
    .addOptionSingle('t', "render a test frame and quit")
    .addOptionSingleValue('p', "path");
    int value = 0;

    Argument<std::string> arg;
    try {
        while((value = argz.proc(arg)) != -1) {
            switch(value) {
                case 't': previewFrame = true; break;
                case 'p':
                    assets_path = arg.arg_value;
                    std::cout << "Using path: " << assets_path << "\n";
                    level.assets_path = assets_path;
                break;
                case 'h':
                case 'v':
                    argz.help(std::cout);
                    exit(EXIT_SUCCESS);
                    break;
                case 'R':
                case 'r': {
                    auto pos = arg.arg_value.find("x");
                    if(pos == std::string::npos)  {
                        std::cerr << "use format WidthxHeight.\n";
                        std::cerr.flush();
                        exit(EXIT_FAILURE);
                    }
                    std::string left = arg.arg_value.substr(0, pos);
                    std::string right = arg.arg_value.substr(pos + 1);
                    width = atoi(left.c_str());
                    height = atoi(right.c_str());
                    std::cout << " Setting resolution: " << arg.arg_value << "\n";
                }
                break;
                case 'l':
                    def_level = arg.arg_value;
                    break;
                case 'b':
                    background = arg.arg_value;
                    break;
                case 'g':
                    gfx_file =  arg.arg_value;
                    break;
            }
        }
    } catch(const ArgException<std::string> &e) {
        std::cerr << "Syntax Error: " << e.text() << "\n";
        return EXIT_FAILURE;
    }

    if(assets_path.empty()) {
#ifdef EMX_SDL3_GL
        const char *base = SDL_GetBasePath();
        assets_path = base ? std::string(base) + "assets" : "assets";
#else
        char *base = SDL_GetBasePath();
        assets_path = base ? std::string(base) + "assets" : "assets";
        SDL_free(base);
#endif
        level.assets_path = assets_path;
        std::cout << "Using default assets path: " << assets_path << "\n";
    }


    if (def_level.empty()) def_level = assets_path + "/levels/training.lvl";
    if (gfx_file.empty()) gfx_file = assets_path + "/img/level.gfx";
    if (background.empty()) background = assets_path + "/img/backgrounds/bg1.bmp";
#endif

#ifdef EMX_SDL3_GL
    const std::string backend = "SDL3 / OpenGL";
#else
    const std::string backend = "SDL2";
#endif
    std::cout << "Graphics backend: " << backend << "\n";
    if (!game::Window::createWindow("EMX  |  " + backend + "  |  Tab - Map view    A - Jump    S - Shoot    R - Restart", width, height)) {
        std::cerr << "Error on init.\n";
        return EXIT_FAILURE;
    }
    try {
        game::Window::init_object(&level);
        game::Window::setObject(&level);
        level.loadLevel(def_level,gfx_file,background);
        std::cout << "game: Level: " << def_level << " loaded.\n";
        fflush(stdout);
        if (previewFrame) {
            game::Window::eventProc();
            level.keydown('\t');
            game::Window::eventProc();
            level.keydown('\t');
            // Exercise the same Escape and teardown path as an interactive playtest.
            SDL_Event escape{};
#ifdef EMX_SDL3_GL
            escape.type = SDL_EVENT_KEY_DOWN;
            escape.key.key = SDLK_ESCAPE;
#else
            escape.type = SDL_KEYDOWN;
            escape.key.keysym.sym = SDLK_ESCAPE;
#endif
            if (SDL_PushEvent(&escape) != 1) {
                game::Window::quit();
                return EXIT_FAILURE;
            }
        }
        return game::Window::loop();
    } catch (const std::exception &error) {
        std::cerr << backend << " viewer failed: " << error.what() << "\n";
        game::Window::quit();
        return EXIT_FAILURE;
    }
}
