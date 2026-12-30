#include"game_level.hpp"
#include"gfx_data.hpp"
#include"window_const.hpp"
#include<sstream>
#include<iostream>
#include<string>
#include<fstream>
#include<stdexcept>
#include<utility>

namespace game {

    // initalize the game render object
    void GameLevel::init(RenderObject *ro) {
        render_object = ro;
        loaded = false;
        delta = 0;
        hero.init(ro);
        newGame();
    }


    // hero X location
    int GameLevel::hX() const {
        return hero.x + cam.getCamX();
    }

    // hero Y location     
    int GameLevel::hY() const {
        return hero.y + cam.getCamY();
    }

    // new game
    void GameLevel::newGame() {
        complete = false;
        score = 0;
        lives = 10;
        items = 0;
    }

    // reset the level
    void GameLevel::resetLevel() {
        cam.reset();
        hero.reset();
        emiter.particles.clear();
        if (--lives <= 0) {
            newGame();
            for (const auto &object : objects) object->active = true;
        }
        // reset items / objects
        for (const auto &object : objects) object->reset();
    }

    // A playtest has one map. Freeze it at the exit until the user restarts.
    void GameLevel::nextLevel() {
        complete = true;
    }

    // load level resources from gfx file
    void GameLevel::loadResources(const std::string &gfx_file) {
            if (!render_object) throw std::logic_error("Initialize the renderer before loading resources");
            GfxData data;
            if(data.open(gfx_file)) {
                std::cout << "game: Opened resource file: " << gfx_file << "\n";
                bool ok = data.load([&](int obj, char *buffer, int size) {
                    switch(obj) {
                        case 0:
                            images.push_back(render_object->loadImage(buffer, size, Color(255, 255, 255)));
                            break;
                        case 1:
                            object_images.push_back(render_object->loadImage(buffer, size, Color(255, 255, 255)));
                            break;
                        case 2:
                            hero_images_right.push_back(render_object->loadImage(buffer, size, Color(255, 255, 255)));
                            break;
                        case 3:
                            hero_images_left.push_back(render_object->loadImage(buffer, size, Color(255, 255, 255)));
                            break;
                        case 4:
                            stars.push_back(render_object->loadImage(buffer, size, Color(0,0,0)));
                            break;
                        case 5:
                            g_img_r.push_back(render_object->loadImage(buffer, size, Color(255,255,255)));
                            break;
                        case 6:
                            g_img_l.push_back(render_object->loadImage(buffer, size, Color(255,255,255)));
                            break;
                    }
                });
                if (!ok) {
                    std::cerr << "Invalid graphics package: " << gfx_file << "\n";
                    exit(EXIT_FAILURE);
                }
            } else {
                std::cout << "game: Could not open resource file: " << gfx_file << "....\n";
                exit(EXIT_FAILURE);
            }
    }

    void GameLevel::clearResources() {
        loaded = false;
        for (const auto &object : objects) object->release();
        objects.clear();
        if (render_object) render_object->releaseResources();
    }

    void GameLevel::release(RenderObject *ro) {
        if (ro != render_object) return;
        clearResources();
        render_object = nullptr;
    }

    // load the level
    void GameLevel::loadLevel(const std::string &filename, const std::string &gfx_, const std::string &background) {

        if (!render_object) throw std::logic_error("Initialize the renderer before loading a level");
        clearResources();
        hudFont = render_object->loadFont(assets_path + "/img/DejaVuSans-Bold.ttf", 24);

       if(!images.empty())
            images.erase(images.begin(), images.end());

        if(!object_images.empty())
            object_images.erase(object_images.begin(), object_images.end());

        if(!hero_images_left.empty())
            hero_images_left.erase(hero_images_left.begin(), hero_images_left.end());

        if(!hero_images_right.empty())
            hero_images_right.erase(hero_images_right.begin(), hero_images_right.end());


        g_img_l.clear();
        g_img_r.clear();
        stars.clear();
        loadResources(gfx_);
        loadResources(assets_path + "/img/hero.gfx");
        loadResources(assets_path + "/img/enemy1.gfx");

        if (images.empty() || hero_images_left.size() < 9 || hero_images_right.size() < 9 ||
            g_img_l.size() < 10 || g_img_r.size() < 10) {
            std::cerr << "Incomplete graphics package\n";
            exit(EXIT_FAILURE);
        }
        hero.setImages(hero_images_left, hero_images_right);

        if(!shot.empty()) 
            shot.erase(shot.begin(), shot.end());

        shot.push_back(render_object->loadImage(assets_path + "/img/shot.bmp"));

        emiter.setImages(shot);

        if(!level.loadLevelByName(filename)) {
            std::cerr << "Error loading level..\n";
            exit(EXIT_FAILURE);
        }
        
        bg_img = render_object->loadImage(background);        

        if(background == assets_path + "/img/backgrounds/bg1.bmp") {
            if(!stars.empty())
                stars.erase(stars.begin(), stars.end());

            loadResources(assets_path + "/img/bg1.gfx");
            if (stars.empty()) exit(EXIT_FAILURE);
            field.setImages(stars);
            field.init(25);
            field_enabled = true;
        } else {
            field_enabled = false;
        }


        int max_x = level.width * 16 - WINDOW_SIZE_WIDTH;
        int max_y = level.height * 16 - WINDOW_SIZE_HEIGHT;
        tsize = 16;
        cam.init(1280, 720, max_x, max_y);
        // load level objects
        for(int i = 0; i < level.width; ++i) {
            for(int z = 0; z < level.height; ++z) {
                Tile *tile = level.at(i, z);
                if(tile != nullptr) {
                    int id = tile->layers[0];
                    if (id && size_t(id) <= object_images.size()) {
                        auto item = std::make_unique<Item>(i, z, 0, id - 1, 10 + id * 5);
                        item->setImages(object_images);
                        objects.push_back(std::move(item));
                    }
                    if (tile->layers[2] >= Walker && tile->layers[2] <= Hopper) {
                        auto enemy = std::make_unique<Enemy>(i, z, tile->layers[2]);
                        enemy->setImages(g_img_l, g_img_r);
                        objects.push_back(std::move(enemy));
                    }
                }
            }
        }
        loaded = true;
    }

    bool GameLevel::bulletHit(int x, int y) {
        // A bullet fits in one tile. Out-of-bounds positions also stop it.
        if (!level.checkRect({x, y, 0, 0})) return true;
        for (const auto &obj : objects) {
            if (obj->otype != 1 || !static_cast<Enemy*>(obj.get())->dangerous()) continue;
            if (PointInRect({x, y}, {obj->x, obj->y, 1, 3})) {
                obj->death();
                return true;
            }
        }
        return false;
    }

    void GameLevel::procParticles() {
        for (auto it = emiter.particles.begin(); it != emiter.particles.end();) {
            it->x += it->dir == 0 ? -1 : 1;
            if (bulletHit(it->x, it->y)) it = emiter.particles.erase(it);
            else ++it;
        }
    }

    bool GameLevel::hasFooting() {
        const int feet = hY() + 4;
        return feet == level.height || level.checkType({hX(), feet}, 1) ||
               level.checkType({hX() + 1, feet}, 1);
    }

    void GameLevel::updateHero(unsigned int tick, bool moveTick, int direction, bool jump, bool fire) {
        if (moveTick) {
            if (jump && hasFooting()) hero.jump();

            const int x = hX(), y = hY();
            if (direction == 0) {
                hero.restore();
            } else {
                const int front = direction > 0 ? x + 2 : x - 1;
                const bool blocked = !level.checkRect({x + direction, y, 1, 3}) ||
                                     (hero.falling && level.checkTileSolid(front, y + 4));
                if (blocked) {
                    hero.restore();
                } else if (direction > 0) {
                    bool scroll = hero.x > HALF_MAP_W && cam.getX() < level.width * 16 - WINDOW_SIZE_WIDTH;
                    hero.moveRight(scroll);
                } else {
                    bool scroll = hero.x <= HALF_MAP_W && cam.getX() > 0;
                    hero.moveLeft(scroll);
                }
            }
            hero.update(&cam);

            if (!hero.jumping && level.checkRect({hX(), hY() + 1, 1, 3})) {
                bool scroll = hero.y >= HALF_MAP_H && cam.getY() < level.height * 16 - WINDOW_SIZE_HEIGHT;
                hero.moveDown(scroll);
            }
            hero.updateDown(&level, &cam);
        }

        if (level.checkRectForType({hX(), hY(), 1, 3}, 2)) {
            resetLevel();
            return;
        }
        if (level.checkRectForType({hX(), hY(), 1, 3}, 3)) {
            nextLevel();
            return;
        }

        // Recheck after movement, including the first frame after spawning,
        // stepping off a ledge, or landing. Jump takes priority over fire.
        hero.falling = !hero.jumping && !hasFooting();
        if (hero.jumping || hero.falling) hero.cur_frame = 4;
        if (fire && !jump && hero.tryFire(tick)) {
            const bool right = hero.dir == Direction::RIGHT;
            const int x = hX() + (right ? 2 : -1), y = hY() + 2;
            if (!bulletHit(x, y)) emiter.addParticle(x, y, 0, right ? 1 : 0);
        }
    }

    // draw the level
    void GameLevel::draw(RenderObject *ro) {
        if (!loaded || ro != render_object || tsize <= 0) return;
        if (inspecting && ro->getTicks() - lastPan >= 16) {
            lastPan = ro->getTicks();
            int dx = int(ro->keyDown(Key::KEY_RIGHT)) - int(ro->keyDown(Key::KEY_LEFT));
            int dy = int(ro->keyDown(Key::KEY_DOWN)) - int(ro->keyDown(Key::KEY_UP));
            cam.move(1.0f, float(dx), float(dy));
        }
        int start_col = cam.getX() / tsize;
        int end_col = start_col + (cam.getWidth() / tsize) + (cam.getX() % tsize != 0);
        int start_row = cam.getY() / tsize;
        int end_row = start_row + (cam.getHeight() / tsize);

        int cx = cam.getX();
        int cy = cam.getY();

        int off_x = -cx + start_col * tsize;
        int off_y = -cy + start_row * tsize;
        // draw background image
        ro->drawAt(bg_img, 0, 0);
        
        // draw field
        if(field_enabled == true) {  
            field.draw(ro);
        }

        // draw background
        for(int x = start_col; x < end_col; ++x) {
            for(int y = start_row; y < end_row; ++y) {
                Tile *tile = level.at(x, y);
                if (!tile) continue;
                int xx = (x - start_col) * tsize + off_x;
                int yy = (y - start_row) * tsize + off_y;
                if (tile->img != 0 && tile->img < images.size())
                    ro->drawAt(images[tile->img], xx, yy);
                if (tile->solid == 2) {
                    ro->fillRect({xx, yy + 12, 16, 4}, {255, 69, 89});
                    ro->fillRect({xx + 5, yy + 5, 6, 7}, {255, 119, 89});
                } else if (tile->solid == 3) {
                    ro->fillRect({xx + 1, yy, 3, 16}, {255, 255, 255});
                    ro->fillRect({xx + 4, yy, 12, 9}, {34, 239, 166});
                }
            }
        }       

        // Draw at current positions. Tile layer bytes cannot hold object indices
        // on maps with over 255 objects.
        for (const auto &obj : objects) {
            if (!obj->active) continue;
            int px = obj->x * tsize - cx, py = obj->y * tsize - cy;
            if (px < cam.getWidth() && py < cam.getHeight()) obj->draw(ro, px, py);
            if (complete || inspecting) continue;
            bool overlapX = hX() + 1 >= obj->x && hX() <= obj->x + 1;
            if (obj->otype == 1) {
                if (static_cast<Enemy*>(obj.get())->dangerous() && overlapX &&
                    hY() + 3 >= obj->y && hY() <= obj->y + 3) {
                    resetLevel();
                    break;
                }
            } else {
                auto *item = static_cast<Item*>(obj.get());
                if (item->item_type < 6 && overlapX && hY() + 3 >= obj->y && hY() <= obj->y + 1) {
                    score += item->grab();
                    ++items;
                }
            }
        }
        for (const auto &p : emiter.particles)
            ro->drawAt(shot[p.type], p.x * tsize - cx, p.y * tsize - cy);

        if (inspecting) {
            ro->fillRect({12, 12, 540, 40}, {11, 26, 40});
            ro->printText(hudFont, 24, 18, "Map view    Arrows to pan    Tab to play", {100, 243, 205});
            return;
        }
        if (complete) {
            hero.draw(ro, 0, 0);
            ro->fillRect({350, 315, 580, 90}, {11, 26, 40});
            ro->printText(hudFont, 380, 331, "Level complete!   Score " + std::to_string(score), {64, 245, 185});
            ro->printText(hudFont, 380, 365, "R to replay     Esc to close", {255, 255, 255});
            return;
        }
        unsigned int tick = ro->getTicks();
        static unsigned int prev_tick = 0;
        delta = float(tick-prev_tick)/1000;
        unsigned int timeout = tick-prev_tick;
        static unsigned int amt = 0;
        static unsigned int amt_object = 0;
        amt += timeout;
        amt_object += timeout;
        prev_tick = tick;

        const bool moveTick = amt > 20;
        if (moveTick) {
            field.proc();
            procParticles();
            amt = 0;
        }

        if (amt_object > 40) {
            for (const auto &object : objects) object->logic(&level);
            amt_object = 0;
        }

        int direction = ro->keyDown(Key::KEY_RIGHT) ? 1 : ro->keyDown(Key::KEY_LEFT) ? -1 : 0;
        updateHero(tick, moveTick, direction, ro->keyDown(Key::KEY_A), ro->keyDown(Key::KEY_S));
        hero.draw(ro, 0, 0);

// draw debug strings        
#ifdef DEBUG_MODE
        unsigned int tc = tick / 1000;
        static unsigned int pv = 0;
        static unsigned int frame_c = 0;
        static int frame_counter = 0;
        if(tc > pv) {
            pv = tc;
            frame_counter = frame_c;
            frame_c = 0;
        } else {
            frame_c += 1;
        }
        std::ostringstream frame_count;
        frame_count << frame_counter << " FPS Camera: X: " << cam.getX() << " - Y: " << cam.getY() << " HX: "<< hero.x << "/" << hX() << " HY: " << hero.y << "/" << hY();
        ro->printText(hudFont, 15, 15, frame_count.str(), Color(255,255,255));
#endif
        std::ostringstream score_stream;
        score_stream << level.getLevelName() << " - Lives: " << lives << " Score: " << score << " Items: " << items; 
        ro->printText(hudFont, 25, 50, score_stream.str(), Color(255, 255, 255));
    }

    bool GameLevel::checkPoint(const Point &p) {
        return false;
    }

    // key press down
    void GameLevel::keydown(char key) {
        if (key == '\t') {
            if (inspecting) cam = playCamera;
            else playCamera = cam;
            inspecting = !inspecting;
        } else if (key == 'r' || key == 'R') {
            inspecting = false;
            resetLevel();
            newGame();
            for (const auto &obj : objects) obj->active = true;
        }
    }
     
    // key press up
    void GameLevel::keyup(char key) {

    }        
}
