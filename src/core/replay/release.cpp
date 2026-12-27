#include "../replayEngine.hpp"

using namespace GDH;

// jump, left, right for each player
std::array<bool, 6> ReplayEngine::get_holding() {
    std::array<bool, 6> holding = {false, false, false, false, false, false};
    size_t count = mode == state::record ? m_inputFrames.size() : std::min(m_inputIndex, m_inputFrames.size());

    for (size_t i = 0; i < count; ++i) {
        const auto& input = m_inputFrames[i];
        int base = input.isPlayer2 ? 3 : 0;

        if (input.button >= 1 && input.button <= 3) {
            holding[base + input.button - 1] = input.down;
        }
        else if (input.button == 5 && !input.down) {
            // finger left the d-pad
            holding[base + 1] = false;
            holding[base + 2] = false;
        }
    }

    return holding;
}

std::array<bool, 6> ReplayEngine::get_pressed(GJBaseGameLayer* self) {
    auto ui = self->m_uiLayer;

    std::array<bool, 6> pressed = {
        ui->m_p1TouchId != -1 || ui->m_p1Jumping, directions[0], directions[1],
        ui->m_p2TouchId != -1 || ui->m_p2Jumping, directions[2], directions[3]
    };

    if (swap_controls()) std::swap_ranges(pressed.begin(), pressed.begin() + 3, pressed.begin() + 3);
    return pressed;
}

// UILayer remembers only jump
void ReplayEngine::handle_directions(GJBaseGameLayer* self) {
    for (const auto& command : self->m_queuedButtons) {
        int button = static_cast<int>(command.m_button);
        int base = command.m_isPlayer2 ? 2 : 0;

        if (button == 2 || button == 3) {
            directions[base + button - 2] = command.m_isPush;
        }
        else if (button == 5 && !command.m_isPush) {
            directions[base] = false;
            directions[base + 1] = false;
        }
    }
}

// the game releases everything on pause and respawn, so macro does the same
void ReplayEngine::handle_release(GJBaseGameLayer* self) {
    self->m_queuedButtons.clear();

    auto holding = get_holding();
    for (int i = 0; i < 6; ++i) {
        if (!holding[i]) continue;

        playButton(self, false, i % 3 + 1, i >= 3);
        m_inputFrames.push_back({get_frame(), false, i % 3 + 1, i >= 3});
    }

    self->m_player1->releaseAllButtons();
    self->m_player2->releaseAllButtons();
}

void ReplayEngine::handle_press(GJBaseGameLayer* self) {
    auto holding = get_holding();
    auto pressed = get_pressed(self);

    for (int i = 0; i < 6; ++i) {
        // queue goes through handleButton, so it's recorded as a usual click
        if (holding[i] != pressed[i]) self->queueButton(i % 3 + 1, pressed[i], (i >= 3) != swap_controls(), 0.0);
    }
}

void ReplayEngine::press_holding(GJBaseGameLayer* self) {
    self->m_player1->releaseAllButtons();
    self->m_player2->releaseAllButtons();

    auto holding = get_holding();
    for (int i = 0; i < 6; ++i) {
        if (holding[i]) playButton(self, true, i % 3 + 1, i >= 3);
    }
}