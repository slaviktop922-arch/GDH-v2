#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include "../../core/config.hpp"
#include "../../core/replayEngine.hpp"
#include "../../core/keybinds.hpp"
#include "../../interface/imgui/widgetH.hpp"

class $modify(ReplayGJBaseGameLayer, GJBaseGameLayer) {

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& engine = GDH::ReplayEngine::get();
        auto& config = Config::get();
        if (engine.mode == state::play && config.get<bool>("engine::ignore_inputs", true)) return;
        
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        engine.handle_button(down, button, isPlayer1);

        if (config.get<bool>("level.dual_clicks", false) && m_level->m_twoPlayerMode && m_gameState.m_isDualMode) {
            bool invert = config.get<bool>("level.dual_clicks::invert_click", false);
            
            if (engine.mode == state::record) {
                engine.customHandleButton(this, invert ? !down : down, static_cast<PlayerButton>(button), !isPlayer1);
                engine.handle_button(invert ? !down : down, button, !isPlayer1);
            }
            else {
                GJBaseGameLayer::handleButton(invert ? !down : down, button, !isPlayer1);
            }
        }
    }
    
    // void processCommands(float dt, bool isHalfTick, bool isLastTick) {
    //     GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    // }
        
    void processQueuedButtons(float dt, bool clearInputQueue) {
        auto &engine = GDH::ReplayEngine::get();
        engine.inc_frame();
        
        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        
        if (!m_levelEndAnimationStarted) {
            engine.handle_commands(this);
            engine.handle_update(this);
        }
    }
};

class $modify(LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        auto& engine = GDH::ReplayEngine::get();
        if (engine.get_actions_size() == 0) {
            engine.replay_name = fmt::format("{}", level->m_levelName);
        }

        return true;
    }
};

class $modify(ReplayEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel* level) {
        if (!EditLevelLayer::init(level)) return false;

        auto& engine = GDH::ReplayEngine::get();
        if (engine.get_actions_size() == 0) {
            engine.replay_name = fmt::format("{}", level->m_levelName);
        }

        return true;
    }
};

class $modify(ReplayPauseLayer, PauseLayer) {
    void keyDown(cocos2d::enumKeyCodes key, double timestamp) {
        auto& engine = GDH::ReplayEngine::get();
        if (engine.mode == state::record && key == cocos2d::KEY_Space) {
            this->schedule(schedule_selector(ReplayPauseLayer::checkSpaceUp));
            return;
        }
        PauseLayer::keyDown(key, timestamp);
    }

    void checkSpaceUp(float dt) {
        auto& kb = GDH::Keybinds::get();
        
        if (!kb.isKeyDown(cocos2d::KEY_Space)) {
            this->unschedule(schedule_selector(ReplayPauseLayer::checkSpaceUp));
            this->onResume(nullptr);
        }
    }
};

class $modify(ReplayPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        
        auto& engine = GDH::ReplayEngine::get();
        if (engine.get_actions_size() == 0) {
            engine.replay_name = fmt::format("{}", level->m_levelName);
        }

        return true;
    }

    void resetLevel() override {
        auto &config = Config::get();
        auto &engine = GDH::ReplayEngine::get();

        engine.set_frame(0);

        PlayLayer::resetLevel();
        
        engine.handle_reset();  

        if (engine.mode == state::continue_mode && !m_isPracticeMode) {
            togglePracticeMode(true);
            #ifdef GEODE_IS_DESKTOP
            ImGuiH::AddPopup("Continue Feature: Switching to practice mode. Don't forget to set checkpoints!");
            #endif
        }
    }

    void playEndAnimationToPos(cocos2d::CCPoint pos) {
        PlayLayer::playEndAnimationToPos(pos);
        geode::queueInMainThread([]() {
            auto& engine = GDH::ReplayEngine::get();
            if (engine.mode == state::record) {
                engine.mode = state::disable;
                engine.setupHacks(state::disable);
            }
        });
    }
    
    void playPlatformerEndAnimationToPos(cocos2d::CCPoint pos, bool instant) {
        PlayLayer::playPlatformerEndAnimationToPos(pos, instant);
        geode::queueInMainThread([]() {
            auto& engine = GDH::ReplayEngine::get();
            if (engine.mode == state::record) {
                engine.mode = state::disable;
                engine.setupHacks(state::disable);
            }
        });
    }

    void pauseGame(bool unfocused) {
        if (!this->canPauseGame() || AppDelegate::get()->m_gamePaused) {
            return PlayLayer::pauseGame(unfocused);
        }

        auto& engine = GDH::ReplayEngine::get();
        if (engine.mode == state::record) engine.handle_reset(true);

        PlayLayer::pauseGame(unfocused);
    }

};

class $modify(ReplayLevelEditorLayer, LevelEditorLayer) {
    void onPlaytest() {
        GDH::ReplayEngine::get().handle_reset();
        LevelEditorLayer::onPlaytest();
    }
};