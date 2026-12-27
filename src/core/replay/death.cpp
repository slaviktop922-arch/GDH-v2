#include "../replayEngine.hpp"

using namespace GDH;

// while recording the player decides when to restart, on playback the macro does
bool ReplayEngine::is_restart() {
    if (mode == state::record) return intentionalDeath && !legacyFrame;
    return is_playing() && std::any_of(m_restarts.begin(), m_restarts.end(), [this](const restart_data& action) { return action.frame == m_currentFrame; });
}

bool ReplayEngine::handle_restart() {
    if (!is_restart()) return false;
    if (mode == state::record) m_restarts.push_back({m_currentFrame});

    intentionalDeath = false;
    m_currentFrame++;
    return true;
}

size_t ReplayEngine::get_restarts(uint64_t frame) {
    return std::count_if(m_restarts.begin(), m_restarts.end(), [frame](const restart_data& action) { return action.frame < frame; });
}
