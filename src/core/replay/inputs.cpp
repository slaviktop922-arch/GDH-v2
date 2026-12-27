#include "../replayEngine.hpp"
#include "../config.hpp"
#include "../labels.hpp"
#include "../../interface/imgui/widgetH.hpp"

using namespace GDH;

void ReplayEngine::handle_button(bool down, int button, bool isPlayer1) {
    if (mode != state::record)
        return;

    if (button < 1 || button > 5)
        return;

    if (swap_controls()) {
        isPlayer1 = !isPlayer1;
    }

    auto frame = get_frame();
    bool isPlayer2 = !isPlayer1;

    m_inputFrames.push_back({frame, down, button, isPlayer2});
}

void ReplayEngine::handle_commands(GJBaseGameLayer* self) {
    auto frame = get_frame();

    if (mode == state::continue_mode && m_inputIndex >= m_inputFrames.size() && get_restarts(frame) == m_restarts.size()) {
        std::erase_if(m_physicFrames, [frame](const physic_data& action) {
            return action.frame >= frame;
        });

        mode = state::record;

        #ifdef GEODE_IS_DESKTOP
        ImGuiH::AddPopup("Switched to Record mode. Continue recording!");
        #endif
        return;
    }

    if (!is_playing()) return;
    
    while (m_inputIndex < m_inputFrames.size() && frame >= m_inputFrames[m_inputIndex].frame)
    {
        const auto& input = m_inputFrames[m_inputIndex];
        playButton(self, input.down, input.button, input.isPlayer2);
        m_inputIndex++;
    }
}

void ReplayEngine::handle_update(GJBaseGameLayer* self) {  
    auto& config = Config::get();
    if (!config.get<bool>("engine::accuracy_fix", true)) return;

    auto frame = get_frame();

    if (mode == state::record) {
        bool frameExist = !m_physicFrames.empty() && m_physicFrames.back().frame == frame;
        
        if (!frameExist) {
            auto recordPlayerFrame = [this, frame](auto* player, bool isSecondPlayer) {
                m_physicFrames.push_back({
                    frame, 
                    player->getPositionX(),
                    player->getPositionY(),
                    player->m_yVelocity,
                    isSecondPlayer
                });
            };

            recordPlayerFrame(self->m_player1, false);
            if (self->m_gameState.m_isDualMode)
                recordPlayerFrame(self->m_player2, true);
        }
    }
    else if (is_playing()) {
        while (m_physicIndex < m_physicFrames.size() && frame >= m_physicFrames[m_physicIndex].frame)
        {
            const auto& physicFrame = m_physicFrames[m_physicIndex];
            auto* player = physicFrame.isPlayer2 ? self->m_player2 : self->m_player1;

            player->setPosition({physicFrame.x, physicFrame.y});

            if (config.get<bool>("engine::velocity_fix", false))
                player->m_yVelocity = physicFrame.y_accel;

            m_physicIndex++;
        }
    }
}

void ReplayEngine::playButton(GJBaseGameLayer* self, bool down, int button, bool isPlayer2) {
    if (button == 1) CpsCounter::get().click(down, !isPlayer2);

    // customHandleButton flips players by itself
    customHandleButton(self, down, static_cast<PlayerButton>(button), isPlayer2 == swap_controls());
}

void ReplayEngine::customHandleButton(GJBaseGameLayer* self, bool down, PlayerButton button, bool player1) {
    if (!self->m_isPlatformer && (button == PlayerButton::Left || button == PlayerButton::Right))
        return;

    if (swap_controls())
        player1 = !player1;

    auto applyButton = [&](PlayerObject* player) {
        return down ? player->pushButton(button) : player->releaseButton(button);
    };

    auto triggerEvent = [&](bool secondPlayer) {
        GJGameEvent event = GJGameEvent::None;
        switch (button) {
            case PlayerButton::Jump: event = down ? GJGameEvent::JumpPush : GJGameEvent::JumpRelease; break;
            case PlayerButton::Left: event = down ? GJGameEvent::LeftPush : GJGameEvent::LeftRelease; break;
            case PlayerButton::Right: event = down ? GJGameEvent::RightPush : GJGameEvent::RightRelease; break;
            default: break;
        }
        if (event != GJGameEvent::None)
            self->gameEventTriggered(event, 0, secondPlayer ? 2 : 1);
    };

    bool dualTouch = self->m_effectManager->hasActiveDualTouch();
    if (down) self->m_dualTouchTrigger = dualTouch;
    else if (!self->m_dualTouchTrigger) dualTouch = false;

    bool isDualMode = self->m_gameState.m_isDualMode && !self->m_dualTouchTrigger;
    bool handled = false;

    if (player1 || !dualTouch) {
        if (self->m_levelSettings->m_twoPlayerMode) {
            if (player1 || isDualMode) {
                PlayerObject* player = player1 ? self->m_player1 : self->m_player2;
                handled = applyButton(player);
                if (handled)
                    triggerEvent(!player1);
            }
        } else {
            handled = applyButton(self->m_player1);

            if (isDualMode)
                handled = applyButton(self->m_player2);

            if (handled)
                triggerEvent(false);
        }
    }

    self->m_effectManager->playerButton(down, player1);

    if (down) {
        self->m_clicks++;
        if (button == PlayerButton::Jump)
            self->m_jumping = true;
    }
}