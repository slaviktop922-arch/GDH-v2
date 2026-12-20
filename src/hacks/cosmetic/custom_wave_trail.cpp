#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <imgui-cocos.hpp>
#include "../../core/config.hpp"
#include "../../core/gui.hpp"
#include "../../core/utils.hpp"
#include "../../interface/imgui/widget_helper.hpp"
#include "../../interface/cocos/hack_settings_popup.hpp"

GUI_HACK_CREATE("Cosmetic", "Custom Wave Trail", "Own colors for the wave trail of both players", false);

class $modify(CustomWaveTrailGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& hack = GDH::Gui::get().getWindow("Cosmetic").findHackByName("Custom Wave Trail");
        hack.addHookPtr(self.getHook("GJBaseGameLayer::update"));

        auto color1 = hack.formatAdditionalSetting("color1");
        auto color2 = hack.formatAdditionalSetting("color2");

        hack.setCustomWindowImGui([color1, color2] {
            ImGuiWidgetConfig::ColorEdit3Hex("Player 1", color1, "00FFFF");
            ImGuiWidgetConfig::ColorEdit3Hex("Player 2", color2, "FF00FF");
        });

        hack.setCustomWindowCocos([color1, color2](cocos2d::CCNode* node) {
            auto* popup = static_cast<HackSettingsPopup*>(node);
            popup->addConfigColor3Hex("Player 1", color1, "00FFFF");
            popup->addConfigColor3Hex("Player 2", color2, "FF00FF");
        });
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);

        auto& config = Config::get();
        if (m_player1 && m_player1->m_waveTrail)
            m_player1->m_waveTrail->setColor(GDH::Utils::hexToColor(config.get<std::string>("cosmetic.custom_wave_trail::color1", "00FFFF")));
        if (m_player2 && m_player2->m_waveTrail)
            m_player2->m_waveTrail->setColor(GDH::Utils::hexToColor(config.get<std::string>("cosmetic.custom_wave_trail::color2", "FF00FF")));
    }
};
