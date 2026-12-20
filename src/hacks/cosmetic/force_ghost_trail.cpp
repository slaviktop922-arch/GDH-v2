#include <Geode/Geode.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include "../../core/gui.hpp"
#include "../../core/config.hpp"

GUI_HACK_CREATE("Cosmetic", "Force Ghost Trail", "Ghost trail is always on, no matter what the level triggers do", false);
GUI_HACK_CREATE("Cosmetic", "No Ghost Trail", "Ghost trail is always off, even if the level turns it on", false);

static void refreshGhostTrail() {
    auto pl = PlayLayer::get();
    if (!pl) return;

    for (auto player : {pl->m_player1, pl->m_player2}) {
        if (player) player->toggleGhostEffect(GhostType::Disabled);
    }
}

class $modify(GhostTrailPlayerObject, PlayerObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& force = gui.getWindow("Cosmetic").findHackByName("Force Ghost Trail");
        auto& disable = gui.getWindow("Cosmetic").findHackByName("No Ghost Trail");

        force.setHandler([](bool) { refreshGhostTrail(); });
        disable.setHandler([](bool) { refreshGhostTrail(); });
    }

    void toggleGhostEffect(GhostType type) {
        auto& config = Config::get();
        if (config.get<bool>("cosmetic.no_ghost_trail", false)) type = GhostType::Disabled;
        else if (config.get<bool>("cosmetic.force_ghost_trail", false)) type = GhostType::Enabled;

        PlayerObject::toggleGhostEffect(type);
    }
};
