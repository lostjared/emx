#include"level.hpp"
#include<iostream>
#include<sstream>
#include<string>
#include<fstream>
#include<vector>
#include<filesystem>
#include<iomanip>
#include<stdexcept>
#include<utility>

namespace game {  

    Tile::Tile(uint8_t c, uint8_t s, uint32_t i) : color(c), solid(s), img(i) {}

    void Tile::set(const Tile &tile) {
        *this = tile;
    }
    // set tile
    void Tile::setTile(const Tile &tile) {
        color = tile.color;
        img = tile.img;
        solid = tile.solid;
    }

    Level::Level() : width(0), height(0) {}

    void Level::copyFrom(const Level &source) {
        if (this == &source) return;
        Level next;
        next.width = source.width;
        next.height = source.height;
        next.tiles = source.tiles;
        next.level_name = source.level_name;
        swap(next);
    }

    void Level::swap(Level &other) noexcept {
        std::swap(width, other.width);
        std::swap(height, other.height);
        tiles.swap(other.tiles);
        level_name.swap(other.level_name);
    }

    bool Level::validSize(int w, int h) {
        return w > 0 && h > 0 && w <= maxTiles / h;
    }

    static std::filesystem::path filePath(const std::string &filename) {
        return std::filesystem::path(std::u8string(filename.begin(), filename.end()));
    }

    static bool isText(const std::string &filename) {
        auto ext = filePath(filename).extension().string();
        return ext.size() == 4 && ext[0] == '.' && (ext[1] == 'T' || ext[1] == 't') &&
               (ext[2] == 'X' || ext[2] == 'x') && (ext[3] == 'T' || ext[3] == 't');
    }

    bool Level::loadLevel(const std::string &filename) {
        std::ifstream file(filePath(filename), std::ios::binary);
        return file && unserialize(file);
    }

    bool Level::loadLevelText(const std::string &filename) {
        std::ifstream file(filePath(filename));
        return file && unserialize_text(file);
    }

    bool Level::loadLevelByName(const std::string &filename) {
        return isText(filename) ? loadLevelText(filename) : loadLevel(filename);
    }

    bool Level::saveLevelByName(const std::string &filename) {
        return isText(filename) ? saveLevelText(filename) : saveLevel(filename);
    }

    bool Level::write(std::ostream &out, bool text) {
        if (tiles.empty() || level_name.size() > 4096) return false;
        if (text) serialize_text(out);
        else if (!serialize(out)) return false;
        return bool(out.flush());
    }

    bool Level::saveLevel(const std::string &filename) {
        std::ofstream file(filePath(filename), std::ios::binary);
        return file && write(file, false);
    }

    bool Level::saveLevelText(const std::string &filename) {
        std::ofstream file(filePath(filename));
        return file && write(file, true);
    }

    void Level::create(int32_t w, int32_t h, const Tile &init_tile) {
        if (!validSize(w, h)) throw std::invalid_argument("Invalid map dimensions");
        tiles.assign(w * h, init_tile);
        width = w;
        height = h;
    }

    Tile *Level::at(int32_t x, int32_t y) {
        if (x < 0 || x >= width || y < 0 || y >= height) return nullptr;
        const auto index = static_cast<uint64_t>(x) * height + y;
        if (index >= tiles.size()) return nullptr;
        return &tiles[static_cast<std::size_t>(index)];
    }

    // output map to stdout
    void Level::output_map(std::ostream &out) {
        if(width == 0 || height == 0 || tiles.empty()) {
            out << "[empty map]\n";
            return;
        }
        for(int x = 0; x < width; ++x) {
            for(int y = 0; y < height; ++y) {
                Tile *t = at(x,y);
                if(t != nullptr) {
                     out << "x: " << x << ", y: " << y << " " << t->color << "\n";
                }
            }
        }
    }

    // Legacy maps store a 12-byte record in column-major order. Keep the
    // three padding bytes deterministic and independent of the compiler ABI.
    struct DiskTile {
        uint8_t color, solid, unused[2];
        uint32_t img;
        uint8_t layers[3], padding;
    };
    static_assert(sizeof(DiskTile) == 12);

    bool Level::serialize(std::ostream &out) {
        const uint32_t header[] = {0x420, static_cast<uint32_t>(level_name.size())};
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        out.write(level_name.data(), level_name.size());
        out.write(reinterpret_cast<const char*>(&width), sizeof(width));
        out.write(reinterpret_cast<const char*>(&height), sizeof(height));
        for (const Tile &t : tiles) {
            DiskTile record{t.color, t.solid, {}, t.img, {t.layers[0], t.layers[1], t.layers[2]}, 0};
            out.write(reinterpret_cast<const char*>(&record), sizeof(record));
        }
        return bool(out);
    }

    void Level::serialize_text(std::ostream &out) {
        out << "map " << std::quoted(level_name) << " \"" << width << "x" << height << "\" {\n";
        for (const Tile &t : tiles) {
            out << "{ " << int(t.color) << " " << t.img << " " << int(t.solid)
                << " " << int(t.layers[0]) << " " << int(t.layers[1]) << " " << int(t.layers[2]) << " }\n";
        }
        out << "};\n";
    }

    bool Level::unserialize(std::istream &in) {
        Level next;
        uint32_t header[2];
        if (!in.read(reinterpret_cast<char*>(header), sizeof(header)) ||
            header[0] != 0x420 || header[1] > 4096) return false;
        next.level_name.resize(header[1]);
        int32_t w, h;
        if (!in.read(next.level_name.data(), header[1]) ||
            !in.read(reinterpret_cast<char*>(&w), sizeof(w)) ||
            !in.read(reinterpret_cast<char*>(&h), sizeof(h)) || !validSize(w, h)) return false;
        next.create(w, h, {});
        for (Tile &t : next.tiles) {
            DiskTile record;
            if (!in.read(reinterpret_cast<char*>(&record), sizeof(record))) return false;
            t = Tile(record.color, record.solid, record.img);
            std::copy_n(record.layers, 3, t.layers);
        }
        swap(next);
        return true;
    }

    bool Level::unserialize_text(std::istream &in) {
        Level next;
        std::string tag;
        char open, cross, close, brace;
        int w, h;
        if (!(in >> tag >> std::quoted(next.level_name) >> open >> w >> cross >> h >> close >> brace) ||
            tag != "map" || next.level_name.size() > 4096 || open != '"' || cross != 'x' ||
            close != '"' || brace != '{' || !validSize(w, h)) return false;
        next.create(w, h, {});
        for (Tile &t : next.tiles) {
            unsigned color, solid, a, b, c;
            uint64_t image;
            if (!(in >> open >> color >> image >> solid >> a >> b >> c >> close) ||
                open != '{' || close != '}' || image > UINT32_MAX ||
                (color | solid | a | b | c) > 255) return false;
            t = Tile(uint8_t(color), uint8_t(solid), uint32_t(image));
            t.layers[0] = uint8_t(a);
            t.layers[1] = uint8_t(b);
            t.layers[2] = uint8_t(c);
        }
        if (!(in >> tag) || tag != "};") return false;
        swap(next);
        return true;
    }

    // check Type
    bool Level::checkType(const Point &p, int type) {
        Tile *tile = at(p.x, p.y);
        if(tile != nullptr) {
            if(tile->solid == type)
                return true;
        }
        return false;
    }
    
    // check multiple types
    bool Level::checkTypes(const std::vector<Point> &p, int type) {
        for(auto &i : p) {
            if(checkType(i, type) == false)
                return false;
        }
        return true;
    }

    // check tile solid
    bool Level::checkTileSolid(int x, int y) {
        Tile *tile = at(x, y);
        if(tile != nullptr) {
            if(tile->solid == 0)
                return false;
        }
        return true;
    }

    // check solid from Point
    bool Level::checkSolid(const Point &p) {
        return checkTileSolid(p.x, p.y);
    }

    // check solid from multiple points
    bool Level::check(const std::vector<Point> &p) {
        for(auto &i : p) {
            if(checkTileSolid(i.x, i.y))
                return true;
        }
        return false;
    }    

    // check if rect contains a solid
    bool Level::checkRect(const Rect &r) {
        for(int i = r.x; i <= r.x+r.w; ++i) {
            for(int z = r.y; z <= r.y+r.h; ++z) {
                Tile *tile = at(i, z);
                if(tile != nullptr) {
                    if(tile->solid == 1)
                        return false;
                } else return false;
            }
        }
        return true;
    }

    // check if rect contains a type
    bool Level::checkRectForType(const Rect &r, int type) {
        for(int i = r.x; i <= r.x+r.w; ++i) {
            for(int z = r.y; z <= r.y+r.h; ++z) {
                Tile *tile = at(i, z);
                if(tile != nullptr) {
                    if(tile->solid == type)
                        return true;
                }
            }
        }
        return false;
    }

    // check multiple rects for type
    bool Level::checkRectsForType(const std::vector<Rect> &v, int type) {
        for(auto &i : v) {
            if(!checkRectForType(i, type))
                return false;
        }
        return true;
    }

    // set level name
    void Level::setLevelName(const std::string &name) {
         level_name = name;
    }
  
    // get level name
    std::string Level::getLevelName() const {
        return level_name;  
    }

    // at Point
    bool atPoint(int x1, int y1, int w, int h, int &x, int &y) {
        if (w <= 0 || h <= 0) return false;
        x = x1 / w;
        y = y1 / h;
        return x >= 0 && y >= 0;
    }

    // is Point in Rect?
    bool PointInRect(const Point &p, const Rect &r) {
        if(p.x >= r.x && p.x <= r.x+r.w && p.y >= r.y && p.y <= r.y+r.h)
            return true;
        return false;
    }

}
