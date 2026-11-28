#include <Geode/Geode.hpp>
#include <Geode/modify/EditButtonBar.hpp>
#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../interface/imgui/widget_helper.hpp"
#include "../../interface/cocos/hack_settings_popup.hpp"

GUI_HACK_CREATE("Creator", "Toolbox Button Bypass", "Allows for more objects in the editor toolbox", false);

class $modify(ToolboxButtonBypassEditButtonBar, EditButtonBar) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Creator").findHackByName("Toolbox Button Bypass");

        hack.addHookPtr(self.getHook("EditButtonBar::loadFromItems"));

        hack.setCustomWindowImGui([
            rowsKey = hack.formatAdditionalSetting("rows"),
            columnsKey = hack.formatAdditionalSetting("columns")
        ] {
            ImGuiWidgetConfig::DragInt("##Toolbox Rows", rowsKey, 1.f, 1, 20, 2, "Rows: %d");
            ImGuiWidgetConfig::DragInt("##Toolbox Columns", columnsKey, 1.f, 1, 60, 12, "Columns: %d");
        });

        hack.setCustomWindowCocos([
            rowsKey = hack.formatAdditionalSetting("rows"),
            columnsKey = hack.formatAdditionalSetting("columns")
        ](cocos2d::CCNode* popupNode) {
            auto* popup = static_cast<HackSettingsPopup*>(popupNode);
            popup->addConfigIntInput("Rows", rowsKey, 1, 20, 2);
            popup->addConfigIntInput("Columns", columnsKey, 1, 60, 12);
        });
    }

    void loadFromItems(cocos2d::CCArray* objects, int rows, int columns, bool keepPage) {
        auto& config = Config::get();
        rows = std::max(1, config.get<int>("creator.toolbox_button_bypass::rows", rows));
        columns = std::max(1, config.get<int>("creator.toolbox_button_bypass::columns", columns));
        EditButtonBar::loadFromItems(objects, rows, columns, keepPage);
    }
};