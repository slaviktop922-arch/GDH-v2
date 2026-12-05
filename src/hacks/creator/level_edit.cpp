#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/LevelTools.hpp>
#include "../../core/gui.hpp"

GUI_HACK_CREATE("Creator", "Level Edit", "Edit any online level", false);

class $modify(LevelEditPauseLayer, PauseLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Creator").findHackByName("Level Edit");
        
        hack.addHookPtr(self.getHook("PauseLayer::customSetup"));
        hack.addHookPtr(self.getHook("PauseLayer::onTryEdit"));
    }

    void customSetup() {
        PauseLayer::customSetup();

        auto pl = PlayLayer::get();
        if (!pl || !pl->m_level || pl->m_level->m_levelType == GJLevelType::Editor) return;

        auto spr = cocos2d::CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        spr->setScale(0.788f);

        auto btn = CCMenuItemExt::createSpriteExtra(spr, [this](CCMenuItemSpriteExtra*) {
            this->onTryEdit(nullptr);
        });

        if (m_mainLayer) {
            if (auto menu = m_mainLayer->getChildByID("center-button-menu")) {
                if (auto first = menu->getChildByType()) {
                    menu->insertBefore(btn, first);
                } else {
                    menu->addChild(btn);
                }

                menu->updateLayout();
                return;
            }
        }

        auto menu = m_mainLayer ? m_mainLayer->getChildByType<cocos2d::CCMenu>(0) : nullptr;
        if (!menu) return;

        auto buttons = cocos2d::CCArray::create();
        buttons->addObject(btn);

        for (auto child : menu->getChildrenExt()) {
            if (child->getTag() == -1 && child->getContentWidth() > 50.f) {
                buttons->addObject(child);
            }
        }

        menu->addChild(btn);
        GameToolbox::alignItemsHorisontally(buttons, 10.f, {}, false);
    }

    void onTryEdit(cocos2d::CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_level) return PauseLayer::onTryEdit(sender);

        auto levelType = pl->m_level->m_levelType;
        pl->m_level->m_levelType = GJLevelType::Editor;
        PauseLayer::onTryEdit(sender);
        pl->m_level->m_levelType = levelType;
    }
};

class $modify(LevelEditEditorUI, EditorUI) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Creator").findHackByName("Level Edit");
        
        hack.addHookPtr(self.getHook("EditorUI::onSettings"));
    }

    void onSettings(cocos2d::CCObject* sender) {
        auto lel = LevelEditorLayer::get();
        auto levelType = lel->m_level->m_levelType;

        lel->m_level->m_levelType = GJLevelType::Editor;
        EditorUI::onSettings(sender);
        lel->m_level->m_levelType = levelType;
    }
};

class $modify(LevelEditEditorPauseLayer, EditorPauseLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Creator").findHackByName("Level Edit");
        
        hack.addHookPtr(self.getHook("EditorPauseLayer::init"));
    }

    bool init(LevelEditorLayer* p0) {
        auto lel = LevelEditorLayer::get();
        auto levelType = lel->m_level->m_levelType;

        lel->m_level->m_levelType = GJLevelType::Editor;
        auto ret = EditorPauseLayer::init(p0);
        lel->m_level->m_levelType = levelType;

        return ret;
    }
};

class $modify(LevelEditLevelTools, LevelTools) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Creator").findHackByName("Level Edit");
        
        hack.addHookPtr(self.getHook("LevelTools::verifyLevelIntegrity"));
    }

    static bool verifyLevelIntegrity(std::string p0, int p1) {
        if (LevelTools::verifyLevelIntegrity(p0, p1))
            return true;
            
        return true; // always true
    }
};