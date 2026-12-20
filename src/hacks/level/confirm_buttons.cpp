#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include "../../core/gui.hpp"

using namespace geode::prelude;

GUI_HACK_CREATE("Level", "Confirm Reset", "Asks before restarting the level from the pause menu", false);
GUI_HACK_CREATE("Level", "Confirm Full Reset", "Asks before restarting the level from the very start", false);
GUI_HACK_CREATE("Level", "Confirm Practice", "Asks before entering practice mode", false);
GUI_HACK_CREATE("Level", "Confirm Normal", "Asks before leaving practice mode", false);
GUI_HACK_CREATE("Level", "Confirm Edit", "Asks before opening the level in the editor", false);

static bool s_confirmed = false;

class $modify(ConfirmButtonsPauseLayer, PauseLayer) {
    static void onModify(auto& self) {
        auto& level = GDH::Gui::get().getWindow("Level");
        level.findHackByName("Confirm Reset").addHookPtr(self.getHook("PauseLayer::onRestart"));
        level.findHackByName("Confirm Full Reset").addHookPtr(self.getHook("PauseLayer::onRestartFull"));
        level.findHackByName("Confirm Practice").addHookPtr(self.getHook("PauseLayer::onPracticeMode"));
        level.findHackByName("Confirm Normal").addHookPtr(self.getHook("PauseLayer::onNormalMode"));
        level.findHackByName("Confirm Edit").addHookPtr(self.getHook("PauseLayer::onTryEdit"));
    }

    bool askConfirm(const char* text, void(PauseLayer::*button)(CCObject*), CCObject* sender) {
        if (s_confirmed) {
            s_confirmed = false;
            return false;
        }

        geode::createQuickPopup("Confirm", text, "No", "Yes", [self = WeakRef(this), button, sender](auto, bool yes) {
            auto layer = self.lock();
            if (!yes || !layer) return;
            s_confirmed = true;
            (layer.data()->*button)(sender);
        });
        return true;
    }

    void onRestart(CCObject* sender) {
        if (!askConfirm("Restart the level?", &PauseLayer::onRestart, sender)) PauseLayer::onRestart(sender);
    }

    void onRestartFull(CCObject* sender) {
        if (!askConfirm("Restart the level from the <cy>start</c>?", &PauseLayer::onRestartFull, sender)) PauseLayer::onRestartFull(sender);
    }

    void onPracticeMode(CCObject* sender) {
        if (!askConfirm("Enter <cg>practice mode</c>?", &PauseLayer::onPracticeMode, sender)) PauseLayer::onPracticeMode(sender);
    }

    void onNormalMode(CCObject* sender) {
        if (!askConfirm("Leave practice mode?", &PauseLayer::onNormalMode, sender)) PauseLayer::onNormalMode(sender);
    }

    void onTryEdit(CCObject* sender) {
        if (!askConfirm("Open the level in the <cy>editor</c>?", &PauseLayer::onTryEdit, sender)) PauseLayer::onTryEdit(sender);
    }
};
