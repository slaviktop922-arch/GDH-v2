#pragma once
#include <Geode/Geode.hpp>

namespace GDH {
    struct Theme {
        cocos2d::ccColor3B background = {33, 33, 78};
        cocos2d::ccColor3B panel = {50, 50, 107};
        cocos2d::ccColor3B frame = {71, 71, 131};
        cocos2d::ccColor3B accent = {202, 186, 242};
        cocos2d::ccColor3B accentText = {33, 33, 78};
        cocos2d::ccColor3B text = {255, 255, 255};

        static Theme& get();

        void load();
        void save() const;

        static cocos2d::ccColor3B mix(cocos2d::ccColor3B a, cocos2d::ccColor3B b, float t);
        static cocos2d::ccColor3B lighter(cocos2d::ccColor3B color) { return mix(color, {255, 255, 255}, 0.2f); }
        static cocos2d::ccColor3B darker(cocos2d::ccColor3B color) { return mix(color, {0, 0, 0}, 0.2f); }
    };
}
