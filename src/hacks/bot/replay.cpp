#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/CheckpointObject.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include "../level/frame_stepper.hpp"
#include "../../core/config.hpp"
#include "../../core/replayEngine.hpp"
#include "../../core/keybinds.hpp"
#include "../../interface/imgui/widgetH.hpp"

class $modify(ReplayGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("GJBaseGameLayer::processQueuedButtons", geode::Priority::LastPost);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto& engine = GDH::ReplayEngine::get();
        auto& config = Config::get();
        if (engine.is_playing() && config.get<bool>("engine::ignore_inputs", true)) return;
        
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
        
    void processQueuedButtons(float dt, bool clearInputQueue) {
        auto &engine = GDH::ReplayEngine::get();
        engine.handle_directions(this);
        engine.handle_mode(this);
        
        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        
        if (dt > 0.f && !m_levelEndAnimationStarted) {
            engine.handle_commands(this);
            engine.handle_update(this);
            engine.inc_frame();
        }
    }

    void gameEventTriggered(GJGameEvent event, int material, int playerID) {
        if (!GDH::ReplayEngine::get().outOfMacro) GJBaseGameLayer::gameEventTriggered(event, material, playerID);
    }
};

class $modify(ReplayPlayerObject, PlayerObject) {
    void releaseAllButtons() {
        if (!GDH::ReplayEngine::get().outOfMacro) PlayerObject::releaseAllButtons();
    }

    void loadFromCheckpoint(PlayerCheckpoint* checkpoint) {
        // dash orb pushes the player when the dash ends, so it must be released as usual
        if (GDH::ReplayEngine::get().outOfMacro) checkpoint->m_jumpBuffered |= checkpoint->m_isDashing;
        PlayerObject::loadFromCheckpoint(checkpoint);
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

class $modify(ReplayCheckpointObject, CheckpointObject) {
    struct Fields {
        uint64_t m_frame = 0;
        double m_timePlayed = 0.0;
        std::unordered_map<int, int> m_persistentItems;
        geode::Ref<CheckpointObject> m_exact; // platformer checkpoint puts the player in its center
    };
};

class $modify(ReplayPlayLayer, PlayLayer) {
    static void onModify(auto& self) {
        // practice fix, derandomizer and frame stepper need the right frame
        (void) self.setHookPriority("PlayLayer::resetLevel", geode::Priority::Early);
    }

    static ReplayCheckpointObject::Fields* getFields(CheckpointObject* checkpoint) {
        return static_cast<ReplayCheckpointObject*>(checkpoint)->m_fields.self();
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        auto& engine = GDH::ReplayEngine::get();
        engine.handle_start();

        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        if (engine.get_actions_size() == 0) {
            engine.replay_name = fmt::format("{}", level->m_levelName);
        }

        return true;
    }

    void resetLevel() override {
        auto &engine = GDH::ReplayEngine::get();
        engine.handle_directions(this);
        if (m_hasCompletedLevel) engine.directions.fill(false); // everything is released on the end screen

        if (!FrameStepper::g_back && engine.handle_restart()) return this->restartLevel();

        auto checkpoint = getLastCheckpoint();
        auto checkpoints = m_checkpointArray;
        engine.outOfMacro = engine.mode != state::disable;

        if (engine.outOfMacro && checkpoint && getFields(checkpoint)->m_exact) {
            checkpoint = getFields(checkpoint)->m_exact;
            m_checkpointArray = cocos2d::CCArray::createWithObject(checkpoint);
        }

        auto data = checkpoint ? *getFields(checkpoint) : ReplayCheckpointObject::Fields{};
        engine.set_frame(data.m_frame);

        if (engine.outOfMacro) {
            m_timePlayed = data.m_timePlayed;
            m_effectManager->m_persistentItemCountMap = data.m_persistentItems;
            if (!FrameStepper::g_back) m_attempts = engine.get_restarts(data.m_frame);
        }

        PlayLayer::resetLevel();
        m_checkpointArray = checkpoints;
        engine.outOfMacro = false;

        engine.handle_respawn(this, FrameStepper::g_back || (engine.is_playing() && checkpoint));

        if (engine.mode == state::continue_mode && !m_isPracticeMode) {
            togglePracticeMode(true);
            #ifdef GEODE_IS_DESKTOP
            ImGuiH::AddPopup("Continue Feature: Switching to practice mode. Don't forget to set checkpoints!");
            #endif
        }
    }

    // the next attempt begins from the last platformer checkpoint or from zero
    void restartLevel() {
        auto& engine = GDH::ReplayEngine::get();
        auto checkpoints = m_checkpointArray;
        m_checkpointArray = cocos2d::CCArray::create();

        for (auto checkpoint : geode::cocos::CCArrayExt<CheckpointObject*>(checkpoints)) {
            if (checkpoint->m_player1Checkpoint->m_platformerCheckpoint) m_checkpointArray->addObject(checkpoint);
        }

        m_attempts = engine.get_restarts(engine.get_current_frame());
        PlayLayer::resetLevel();

        // usual deaths return to the start of this attempt
        if (m_isPracticeMode) m_tryPlaceCheckpoint = true;
        else if (auto flag = getLastCheckpoint()) getFields(flag)->m_exact = this->createCheckpoint();

        m_checkpointArray = checkpoints;
        engine.handle_respawn(this, engine.is_playing());
    }

    void processCheckpoints() override {
        auto& engine = GDH::ReplayEngine::get();
        auto last = getLastCheckpoint();
        PlayLayer::processCheckpoints();

        auto checkpoint = getLastCheckpoint();
        if (engine.mode != state::disable && checkpoint && checkpoint != last && checkpoint->m_player1Checkpoint->m_platformerCheckpoint) {
            getFields(checkpoint)->m_exact = this->createCheckpoint();
        }

        if (engine.is_restart() && !m_playerDied) this->resetLevel();
    }

    CheckpointObject* createCheckpoint() {
        auto checkpoint = PlayLayer::createCheckpoint();
        if (!checkpoint) return checkpoint;

        auto fields = getFields(checkpoint);
        fields->m_frame = GDH::ReplayEngine::get().get_current_frame();
        fields->m_timePlayed = m_timePlayed;
        fields->m_persistentItems = m_effectManager->m_persistentItemCountMap;

        return checkpoint;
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
        if (engine.mode == state::record) engine.handle_release(this);

        engine.outOfMacro = engine.mode != state::disable;
        PlayLayer::pauseGame(unfocused);
        engine.outOfMacro = false;
        engine.directions.fill(false);
    }

    void resume() {
        auto& engine = GDH::ReplayEngine::get();
        engine.outOfMacro = engine.mode != state::disable;
        PlayLayer::resume();
        engine.outOfMacro = false;
    }
};

class $modify(ReplayLevelEditorLayer, LevelEditorLayer) {
    void onPlaytest() {
        auto &engine = GDH::ReplayEngine::get();
        engine.handle_start();

        LevelEditorLayer::onPlaytest();
        engine.handle_respawn(this, false);
    }
};