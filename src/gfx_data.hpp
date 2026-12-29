#ifndef _GFX_DATA_H_
#define _GFX_DATA_H_

#include<iostream>
#include<fstream>
#include<functional>
#include<vector>
#include"game.hpp"

namespace game {

    struct GfxItem {
        uint32_t index;
        uint32_t solid;
        uint32_t obj;
        std::string filename;
    };

    struct GfxImage {
        Image image;
    };

    class GfxData {
    public:
        GfxData() = default;
        bool open(const std::string &filename);
        bool load(RenderObject *ro, const Color &c);
        
        using Reader = std::function<bool(const GfxItem &, char *, int)>;
        bool read(const Reader &reader);

        template<typename F>
        bool load(F f) {
            return read([&](const GfxItem &item, char *data, int size) {
                f(item.obj, data, size);
                return true;
            });
        }

        void close();
    protected:
        std::vector<GfxImage> gfx;
        std::fstream file;
    };

}


#endif
