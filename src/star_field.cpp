#include"star_field.hpp"
#include<cstdlib>

namespace game {
    // starfield constructor
    StarField::StarField() {
       
    }

    void StarField::init(int num_stars) {
        stars.clear();
        if (images.empty()) return;

        for (int i = 0; i < num_stars; ++i) {
            stars.push_back({rand()%1280-20, rand()%720-20, static_cast<int>(rand() % images.size()), rand()%3});
        }
    }

    // set the star field images    
    void StarField::setImages(const std::vector<Image> &i) {
        images = i;
    }

    // draw the star field
    void StarField::draw(RenderObject *ro) {
        if (!ro || images.empty()) return;
        for (const auto &star : stars) {
            if (star.type < 0 || static_cast<std::size_t>(star.type) >= images.size()) continue;
            ro->drawAt(images[star.type], star.x, star.y);
        }
    }
    
    // process the positions of the stars
    void StarField::proc() {
        if (images.empty()) return;
        static int index = 0;
        ++index;

        if(index < 3) return;
        index = 0;        

        for(auto i = stars.begin(); i != stars.end(); ++i) {
            i->y ++;
            if(i->dir == 1) {
                i->x += 1;
            } else if(i->dir == 2) {
                i->x -= 1;
            }
            if(i->y > 720) {
                i->y = 0;
                i->x = rand()%1280;
                i->dir = rand()%3;
                i->type = static_cast<int>(rand() % images.size());
            }
        }
    }
 
}
