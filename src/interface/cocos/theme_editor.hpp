#pragma once
#include <Geode/Geode.hpp>

class ThemeEditorPopup : public geode::Popup {
public:
    static ThemeEditorPopup* create();
    void onClose(CCObject* sender) override;

private:
    bool init() override;
    void refresh();

    std::vector<std::pair<ColorChannelSprite*, cocos2d::ccColor3B*>> m_swatches;
    cocos2d::CCNode* m_preview = nullptr;
    bool m_changed = false;
};
