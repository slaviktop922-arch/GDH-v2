#pragma once
#include <Geode/Geode.hpp>

namespace GDH::UI {
    cocos2d::CCSprite* icon(const char* file, cocos2d::ccColor3B color);
    cocos2d::CCSprite* iconButton(const char* container, const char* glyph);

    geode::NineSlice* rect(cocos2d::ccColor3B color, cocos2d::CCSize size);
    cocos2d::CCNodeRGBA* outlinedRect(cocos2d::ccColor3B fill, cocos2d::ccColor3B border, cocos2d::CCSize size);
    cocos2d::CCNodeRGBA* windowRect(cocos2d::CCSize size);

    geode::Label* label(std::string const& text);
    CCMenuItemToggler* toggler(float scale, geode::Function<void(CCMenuItemToggler*)> callback);

    void drawWindowBg(cocos2d::CCNode* oldBg);
    void drawButtonBg(ButtonSprite* button);
    void drawInputBg(geode::TextInput* input);
}

class RoundButton : public cocos2d::CCNodeRGBA {
public:
    static RoundButton* create(std::string const& text, float width, float height, float textScale, bool active = false);
    void setActive(bool active);

private:
    bool init(std::string const& text, float width, float height, float textScale, bool active);

    cocos2d::CCNodeRGBA* m_bg = nullptr;
    geode::Label* m_label = nullptr;
};
