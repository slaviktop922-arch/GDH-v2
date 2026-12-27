#include "replayEngine.hpp"
#include "config.hpp"
#include "gui.hpp"

using namespace GDH;

uint64_t ReplayEngine::get_frame() {
    if (legacyFrame) return get_frame_legacy();
    return GJBaseGameLayer::get() ? m_currentFrame : 0;
}

uint64_t ReplayEngine::get_frame_legacy() {
    auto gjbgl = GJBaseGameLayer::get();
    if (gjbgl) {
        auto& config = Config::get();
        return static_cast<uint64_t>(gjbgl->m_gameState.m_levelTime * config.get<float>("invisible.tps::value", 240.f));
    }
    return 0;
}

void ReplayEngine::set_legacy_frame(bool enabled) {
    Config::get().set<bool>("engine::legacy_frame", enabled);
    if (m_physicFrames.empty() && m_inputFrames.empty()) legacyFrame = enabled;
}

bool ReplayEngine::swap_controls() {
    auto gjbgl = GJBaseGameLayer::get();
    if (gjbgl && gjbgl->m_isPlatformer) return false;

    return GameManager::get()->getGameVariable(GameVar::Flip2PlayerControls);
}

void ReplayEngine::set_tps(float tps) {
    auto& config = Config::get();
    config.set<float>("invisible.tps::value", tps);
    config.set<float>("invisible.lock_delta::value", tps);

    auto& hack = Gui::get().getWindow("Invisible").findHackByName("TPS");
    if (hack.getEnabled()) {
        hack.disable();
        hack.enable();
    }
}

void ReplayEngine::lock_seed() {
    m_seed = Config::get().get<int>("level.derandomizer::seed", 1);
}

int ReplayEngine::get_seed() {
    if (mode != state::disable && m_seed != 0) return m_seed;
    return Config::get().get<int>("level.derandomizer::seed", 1);
}

void ReplayEngine::setupHacks(state newMode) {
    auto& gui = GDH::Gui::get();

    struct HackTarget {
        std::string window;
        std::string name;
        bool targetStateForRecord;
        bool targetStateForPlay;
    };

    std::vector<HackTarget> targets = {
        {"Invisible", "TPS", true, true},
        {"Level", "Click Between Steps", false, false},
        {"Level", "Click On Steps", false, false},
        {"Level", "Click Between Frames", false, false},
        {"Level", "Practice Fix",  true, true},
        {"Level", "Derandomizer", true, true},
        {"Level", "Respawn Lag Fix", true, false},
        {"Level", "Frame Extrapolation", false, false},
        {"Cosmetic", "No Mirror", true, false},
        {"Cosmetic", "No Death Markers", true, true},
    };

    if (newMode == state::disable) {
        if (!m_savedHackStates.empty()) {
            for (const auto& target : targets) {
                std::string key = std::string(target.window) + "::" + target.name;
                if (m_savedHackStates.contains(key)) {
                    auto& hack = gui.getWindow(target.window).findHackByName(target.name);
                    bool originalState = m_savedHackStates[key];
                    if (hack.getEnabled()) hack.setDisabled(false);
                    originalState ? hack.enable() : hack.disable();
                }
            }
            m_savedHackStates.clear();
        }
        return;
    }

    if (m_savedHackStates.empty()) {
        for (const auto& target : targets) {
            std::string key = std::string(target.window) + "::" + target.name;
            auto& hack = gui.getWindow(target.window).findHackByName(target.name);
            m_savedHackStates[key] = hack.getEnabled();
        }
    }

    for (const auto& target : targets) {
        auto& hack = gui.getWindow(target.window).findHackByName(target.name);
        bool shouldEnable = (newMode == state::record || newMode == state::continue_mode) ? target.targetStateForRecord : target.targetStateForPlay;
        if (hack.getEnabled()) hack.setDisabled(false);
        shouldEnable ? hack.setDisabled(true, true) : hack.disable();
    }
}