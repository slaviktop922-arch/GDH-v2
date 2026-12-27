#include "../replayEngine.hpp"
#include "../config.hpp"

using namespace GDH;

void ReplayEngine::handle_start() {
    m_currentFrame = 0;
    intentionalDeath = false;
    directions.fill(false);
}

void ReplayEngine::handle_respawn(GJBaseGameLayer* self, bool keepClicks) {
    if (m_currentFrame == 0) m_currentFrame = get_frame_legacy(); // startpos

    handle_reset();

    if (mode == state::record) {
        if (!keepClicks) handle_release(self);
        handle_press(self);
    }
    else if (is_playing() && !keepClicks) press_holding(self);
}

void ReplayEngine::handle_mode(GJBaseGameLayer* self) {
    if (m_lastMode == mode) return;

    bool wasRecording = m_lastMode == state::record;

    handle_reset();

    if (is_playing()) press_holding(self);
    else if (!wasRecording) handle_press(self);
}

void ReplayEngine::handle_reset() {
    m_lastMode = mode;
    auto frame = get_frame();

    if (mode == state::record) {
        remove_actions(frame);
    }
    else if (is_playing()) {
        auto isPassed = [frame](const auto& action) { return action.frame < frame; };
        m_physicIndex = std::count_if(m_physicFrames.begin(), m_physicFrames.end(), isPassed);
        m_inputIndex = std::count_if(m_inputFrames.begin(), m_inputFrames.end(), isPassed);
    }
}

void ReplayEngine::remove_actions(uint64_t currentFrame) {
    // clearing physic frames
    std::erase_if(m_physicFrames, [currentFrame](const physic_data& action) {
        return action.frame >= currentFrame;
    });

    // clearing inputs
    std::erase_if(m_inputFrames, [currentFrame](const input_data& action) {
        return action.frame >= currentFrame;
    });

    std::erase_if(m_restarts, [currentFrame](const restart_data& action) {
        return action.frame >= currentFrame;
    });

    // everything is erased, so the next macro uses the selected frame counter
    if (m_physicFrames.empty() && m_inputFrames.empty()) legacyFrame = Config::get().get<bool>("engine::legacy_frame", false);
}