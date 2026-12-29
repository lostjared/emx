#ifndef _GAME_H__P
#define _GAME_H__P

#include<string>
#include"game.hpp"

namespace game {

    class Window {
    public:
        Window() = default;
        static bool createWindow(const std::string &title, int w, int h);
        static void setObject(GameObject *obj);
        static void eventProc();
        static void releaseObject();
        static int loop();
        static void quit();
        static void init_object(GameObject *obj);
    protected:
        // Arrows are polled via RenderObject::keyDown. Truncating an extended
        // SDL keycode to char can turn Up (0x40000052) into the restart key.
        static void dispatchKey(uint32_t key, bool pressed) {
            if (key > 0x7f) return;
            if (pressed) current_object->keydown(static_cast<char>(key));
            else current_object->keyup(static_cast<char>(key));
        }
        static bool active;
        static GameObject *current_object;   
    };

}

#endif
