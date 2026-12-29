#include"object.hpp"
#include"level.hpp"
#include"camera.hpp"
#include<iostream>

namespace game {

    void CObject::setImages(const std::vector<Image> &v) {

        if(!frame_data.empty())
            frame_data.erase(frame_data.begin(), frame_data.end());

        std::copy(v.begin(), v.end(), std::back_inserter(frame_data));
    }


    Item::Item(int xx, int yy, int t, int item_t, int item_a) : item_type{item_t}, item_amount{item_a} {
        x = xx;
        y = yy;
        type = t;  
        active = true; 
    }

    void Item::reset() {
        
    }
    
    void Item::init(RenderObject *ro) {

    }
    
    void Item::draw(RenderObject *ro, int x, int y) {
        if(active) ro->drawAt(frame_data[item_type], x, y);
    }

    int Item::grab() {
        active = false;
        return item_amount;
    }

    void Item::release() {

    }

    void Item::logic(Level *level) {

    }

    void Item::death() {

    }
   

    Enemy::Enemy(int xx, int yy, int t) {
        type = t;
        start_x = xx;
        start_y = yy;
        otype = 1;
        reset();
    }

    void Enemy::reset() {
        x = start_x;
        y = start_y;
        active = true;
        die = false;
        rise = cooldown = cur_ani = 0;
        dir = Direction::LEFT;
    }

    void Enemy::setImages(const std::vector<Image> &l, const std::vector<Image> &r) {
        if(!g_img_l.empty()) {
            g_img_l.erase(g_img_l.begin(), g_img_l.end());
        }
        if(!g_img_r.empty()) {
            g_img_r.erase(g_img_r.begin(), g_img_r.end());
        }
        std::copy(l.begin(), l.end(), std::back_inserter(g_img_l));
        std::copy(r.begin(), r.end(), std::back_inserter(g_img_r));
    }
    
    void Enemy::init(RenderObject *ro) {

    }

    void Enemy::draw(RenderObject *ro, int x, int y) {
        const auto &frames = dir == Direction::LEFT ? g_img_l : g_img_r;
        if (active && size_t(cur_ani) < frames.size())
            ro->drawTinted(frames[cur_ani], x, y, enemyTint(type));
    }

    void Enemy::release() {}

    void Enemy::logic(Level *level) {
        if (!active) return;
        if (die) {
            if (++cur_ani >= 10) active = false;
            return;
        }

        // Sprites cover two columns and four rows. checkRect uses inclusive extents.
        const int step = dir == Direction::LEFT ? -1 : 1;
        auto turn = [&] { dir = step < 0 ? Direction::RIGHT : Direction::LEFT; };
        cur_ani = (cur_ani + 1) % 5;
        if (type == Sentry) {
            const int ny = y + step;
            if (std::abs(ny - start_y) > 5 || !level->checkRect({x, ny, 1, 3}))
                turn();
            else
                y = ny;
            return;
        }

        if (type == Hopper) {
            if (!rise && !level->checkRect({x, y + 1, 1, 3})) {
                if (++cooldown < 12) return;
                cooldown = 0;
                rise = 5;
            }
            if (rise && level->checkRect({x, y - 1, 1, 3})) {
                --rise;
                --y;
            } else {
                rise = 0;
                if (level->checkRect({x, y + 1, 1, 3})) ++y;
            }
            if (level->checkRect({x + step, y, 1, 3})) x += step;
            else turn();
            return;
        }

        // Walking enemies must land before taking a horizontal step.
        if (level->checkRect({x, y + 1, 1, 3})) {
            cur_ani = 0;
            ++y;
            return;
        }

        const int nextX = x + step;
        const int frontFoot = step < 0 ? nextX : nextX + 1;
        const bool supported = y + 4 == level->height || level->checkType({frontFoot, y + 4}, 1);
        const bool beyondPatrol = type == Patroller && std::abs(nextX - start_x) > 10;
        if (!supported || beyondPatrol || !level->checkRect({nextX, y, 1, 3}))
            turn();
        else
            x = nextX;
    }

    void Enemy::death() {
        /// draw death
        if(die == false) {
            die = true;   
            cur_ani = 6;
        }
    }

    void Hero::init(RenderObject *ro) {
        reset();
    }

    void Hero::reset() {
        cur_frame = 0;
        dir = Direction::RIGHT;
        x = 5;
        y = (720/16)/2-4;
        draw_x = x*16;
        draw_y = y*16;
        jumping = false;
        jump_index = 0;
        jump_height[0] = jump_height[1] = 0;
        lastShot.reset();
        falling = moving_ = grounded = false;
    }
    
    void Hero::draw(RenderObject *ro, int, int) {
        // The firing pose is visual only. Movement and gravity keep updating.
        int frame = cur_frame;
        if (lastShot && !jumping && !falling) {
            const unsigned int elapsed = ro->getTicks() - *lastShot;
            if (elapsed < 100) frame = 5 + int(elapsed / 25);
        }
        const auto &frames = dir == Direction::LEFT ? left : right;
        ro->drawAt(frames[frame], draw_x, draw_y);
    }

    void Hero::setImages(const std::vector<Image> &vl, const std::vector<Image> &vr) {
        if(!left.empty())
            left.erase(left.begin(), left.end());
        if(!right.empty())
            right.erase(right.begin(), right.end());

        std::copy(vl.begin(), vl.end(), std::back_inserter(left));
        std::copy(vr.begin(), vr.end(), std::back_inserter(right));
    }

    void Hero::set() {
        draw_x = x*16;
        draw_y = y*16;
    }

    void Hero::release() {
        cur_frame = 0;
    }

    void Hero::moveLeft(bool scroll) {

       if(moving_ == false) {
            dir = Direction::LEFT;
            moving_ = true;
            scroll_map[0] = scroll;
            moving_index[0] = 0;
        }
    }

    void Hero::moveRight(bool scroll) {

        if(moving_ == false) {
            dir = Direction::RIGHT;
            moving_= true;
            scroll_map[1] = scroll;
            moving_index[1] = 0;
        }
    }

    void Hero::moveDown(bool scroll) {

        if(grounded == false) {
            grounded = true;
            scroll_map[2] = scroll;
        }
     }


    void Hero::cycle_frame() {
       cur_frame++;
       if(cur_frame > 2)
            cur_frame = 0;
    }

    void Hero::update(Camera *cam) {

        if(moving_ == true) {
            if(dir == Direction::RIGHT) {
                if(scroll_map[1] == false) {
                    draw_x += 8;
                    cycle_frame();
                    moving_index [1] ++;
                    if(moving_index[1] >= 2) {
                        moving_index[1] = 0;
                        moving_ = false;
                        x += 1;
                        cur_frame = 0;
                    }
                } else {
                    cam->move(0.5f, 1.0f, 0.0f);
                    cycle_frame();
                    moving_index[1] ++;
                    if(moving_index[1] >= 2 && (cam->getX()%16)==0) {
                        moving_index[1] = 0;
                        moving_ = false;
                    }
                }

            } else if(dir == Direction::LEFT) {
                if(scroll_map[0] == false) {
                    draw_x -= 8;
                    cycle_frame();
                    moving_index [0] ++;
                    if(moving_index[0] >= 2) {
                        moving_index[0] = 0;
                        moving_ = false;
                        cur_frame = 0;
                        x -= 1;
                    }
                } else {
                    cam->move(0.5f, -1.0f, 0.0f);
                    cycle_frame();
                    moving_index[0] ++;
                    if(moving_index[0] >= 2 && (cam->getX()%16==0)) {
                        moving_index[0] = 0;
                        moving_ = false;
                        cur_frame = 0;
                    }
                    
                }
            }
        }      
    }

    void Hero::updateDown(Level *level, Camera *cam) {

        if(jumping == true) {
            bool dir[3];
            int hx = x+cam->getCamX();
            int hy = y+cam->getCamY();

            dir[0] = level->checkRect(Rect(hx, hy-1, 1, 3));
            if(dir[0] == false) {
                jumping = false;
                grounded = false;
                falling = true;
                jump_height[0] = jump_height[1] = 0;
                return;
            }
        }

        if(jumping == true) {
            if(cam->getCamY() == 0) {
                moveUp(false, cam);
                jump_height[0] ++;
                if((jump_height[0]%10) == 0) {
                    jump_height[0] = 0;
                    jumping = false;
                    grounded = false;
                    falling = true;
                }
            }
            else {
                if(y > 22)
                    moveUp(false, cam);
                else
                    moveUp(true, cam);
                jump_height[0] ++;
                if(jump_height[0]%10== 0) {
                    jump_height[0] = 0;
                    jumping = false;
                    grounded = false;
                    falling = true;
                }
            } 
        } else if(grounded == true) {
            if(scroll_map[2] == false) {
                draw_y += 16;
                cur_frame = 4;
                grounded = false;
                y += 1;
            } else {
                cur_frame = 4;
                cam->move(1.0f, 0.0f, 1.0f);
                grounded = false;
            }
        } 
    }

    void Hero::restore() {
          cur_frame = 0;
    }

    void Hero::moveUp(bool scroll, Camera *cam) {
        if(scroll == false) {
            draw_y -= 16;
            cur_frame = 4;
             y --;
        } else {
            cam->move(1.0f, 0.0f, -1.0f);
            cur_frame = 4;
        }
    }
    void Hero::jump() {

        if(jumping == false && grounded == false) {
            jumping = true;
            jump_index = 0;
        }
    }

    bool Hero::tryFire(unsigned int now) {
        if (jumping || falling) return false;
        if (lastShot && now - *lastShot < fireIntervalMs) return false;
        lastShot = now;
        return true;
    }

    void Hero::death() {

    }

    void Hero::proc_jump(Level *level, Camera *cam) {

    }

    bool Hero::isJumping() const {
        return jumping;
    }

   void Hero::logic(Level *level) {
    
   }
   
}
