#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "../../../core/config.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/utils.hpp"

class $modify(TPSPlayLayer, PlayLayer) {
    static void onModify(auto& self) {
        auto& tps = GDH::Gui::get().getWindow("Invisible").findHackByName("TPS");
        tps.addHookPtr(self.getHook("PlayLayer::updateProgressbar"));
        tps.addHookPtr(self.getHook("PlayLayer::destroyPlayer"));
        tps.addHookPtr(self.getHook("PlayLayer::levelComplete"));
    }

    int recalculateProgress() {
        auto& config = Config::get();
        float value = config.get<float>("invisible.tps::value", 240.f);

        auto timestamp = m_level->m_timestamp;
        auto currentProgress = m_gameState.m_currentProgress;

        if (timestamp > 0 && value != 240.f) {
            double progress = GDH::Utils::getRealProgress(this);
            m_gameState.m_currentProgress = (timestamp * progress * 0.02);
        }
        return currentProgress;
    }

    void updateProgressbar() {
        auto recurrentProgress = recalculateProgress();
        PlayLayer::updateProgressbar();
        m_gameState.m_currentProgress = recurrentProgress;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) override {
        auto recurrentProgress = recalculateProgress();
        PlayLayer::destroyPlayer(player, object);
        m_gameState.m_currentProgress = recurrentProgress;
    }

    void levelComplete() {
        auto& config = Config::get();
        float value = config.get<float>("invisible.tps::value", 240.f);

        auto old_timestamp = m_gameState.m_commandIndex;
        if (value != 240.f) {
            auto ticks = static_cast<unsigned int>(std::round(m_gameState.m_levelTime * 480));
            m_gameState.m_commandIndex = ticks;
        }
        PlayLayer::levelComplete();
        m_gameState.m_commandIndex = old_timestamp;
    }
};
