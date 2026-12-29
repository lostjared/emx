#include"gfx_data.hpp"
#include <filesystem>

namespace game {
    // open GfxData object with filename to gfx file
    bool GfxData::open(const std::string &filename) {
        file.open(std::filesystem::path(std::u8string(filename.begin(), filename.end())), std::ios::in | std::ios::binary);
        if(!file.is_open()) {
            std::cout << "game: Error could not open resource file: " << filename << "\n";
            return false;
        }
        uint32_t magic = 0;
        file.read(reinterpret_cast<char*>(&magic), sizeof(magic));
        if(!file || magic != 0x421) {
            std::cerr << "game: Invalid resource file...\n";
            close();
            return false;
        }
        return true;   
    }

    // close gfxData object
    void GfxData::close() {
        file.close();
    }

    bool GfxData::read(const Reader &reader) {
        if (!file.is_open()) return false;
        while (file.peek() != EOF) {
            GfxItem item;
            uint32_t len;
            if (!file.read(reinterpret_cast<char*>(&len), sizeof(len)) || !len || len > 4096)
                return false;
            item.filename.resize(len);
            uint32_t header[4];
            if (!file.read(item.filename.data(), len) ||
                !file.read(reinterpret_cast<char*>(header), sizeof(header))) return false;
            item.index = header[0];
            item.solid = header[1];
            item.obj = header[2];
            if (!header[3] || header[3] > 64 * 1024 * 1024) return false;
            std::vector<char> bytes(header[3]);
            if (!file.read(bytes.data(), header[3]) || !reader(item, bytes.data(), int(header[3])))
                return false;
        }
        bool ok = file.eof();
        close();
        return ok;
    }

    bool GfxData::load(RenderObject *ro, const Color &c) {
        return load([&](int, char *data, int size) {
            gfx.push_back({ro->loadImage(data, size, c)});
        });
    }
}
