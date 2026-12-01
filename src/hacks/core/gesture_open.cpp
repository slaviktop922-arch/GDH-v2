#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include "../../core/config.hpp"
#include "../../interface/cocos/hacks_layer.hpp"

using namespace geode::prelude;

class $modify(GDHGestureTouchDispatcher, cocos2d::CCTouchDispatcher) {
    void touchesMoved(cocos2d::CCSet* touches, cocos2d::CCEvent* event) {
        if (Config::get().get<bool>("ui_icon.gesture_open", false) && !HacksLayer::isOpened()) {
            int upTouches = 0;

            for (auto object : *touches) {
                auto touch = static_cast<cocos2d::CCTouch*>(object);
                if (touch->getLocation().y - touch->getStartLocation().y > 50.f) {
                    upTouches++;
                }
            }

            if (upTouches > 1) {
                HacksLayer::get()->show();
            }
        }

        cocos2d::CCTouchDispatcher::touchesMoved(touches, event);
    }
};
