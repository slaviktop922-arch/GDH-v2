#include <Geode/Geode.hpp>
#include <Geode/binding/UILayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/CheckpointObject.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include "../../core/gui.hpp"
#include "../../core/checkpointData.hpp"
#include "../../core/replayEngine.hpp"
#include "frame_stepper.hpp"

GUI_HACK_CREATE("Level", "Practice Fix", "The right way to respawn a player", false);

static std::array<bool, 6> m_clickReleased = {true, true, true, true, true, true};

// what gd doesn't put into the checkpoint
struct level_state {
    std::vector<geode::Ref<GameObject>> brokenBlocks;
    std::vector<geode::Ref<EffectGameObject>> usedTriggers;
    std::unordered_map<int, std::pair<double, double>> dynamicMoves;
};

class $modify(PracticeFixCheckpointObject, CheckpointObject) {
    struct ObjectScale {
        GameObject* object;
        float scaleX;
        float scaleY;
        float lastScaleX;
        float lastScaleY;
    };

    struct Fields {
        unsigned int m_levelID = 0; // objects of the checkpoint exist only in this level
        bool m_dualTouchTrigger = false;
        checkpoint_data m_player1;
        checkpoint_data m_player2;
        level_state m_level;
        std::vector<ObjectScale> m_scales;
        std::vector<std::pair<GameObject*, int>> m_oldSections;
    };
};

class $modify(PracticeFixPlayLayer, PlayLayer) {
    struct Fields {
        level_state m_level;
    };

    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Practice Fix");        
        
        hack.addHookPtr(self.getHook("PlayLayer::createCheckpoint"));
        // hack.addHookPtr(self.getHook("PlayLayer::removeCheckpoint"));
        hack.addHookPtr(self.getHook("PlayLayer::loadFromCheckpoint"));
        hack.addHookPtr(self.getHook("PlayLayer::resetLevel"));

        (void) self.setHookPriority("PlayLayer::resetLevel", geode::Priority::VeryLate);

        hack.setHandler([](bool enabled) {
            if (auto pl = PlayLayer::get()) static_cast<PracticeFixPlayLayer*>(pl)->m_fields->m_level = {};
        });
    }

    CheckpointObject* createCheckpoint() {
        CheckpointObject* checkpoint = PlayLayer::createCheckpoint();
        if (!checkpoint) return checkpoint;

        auto data = static_cast<PracticeFixCheckpointObject*>(checkpoint)->m_fields.self();
        data->m_levelID = m_uID;
        data->m_dualTouchTrigger = m_dualTouchTrigger;
        data->m_level = m_fields->m_level;

        for (auto object : m_dynamicSaveObjects) {
            if (object->m_scaleXOffset != 0.f || object->m_scaleYOffset != 0.f)
                data->m_scales.push_back({object, object->m_scaleX, object->m_scaleY, object->m_customScaleX, object->m_customScaleY});

            // follow player y moves the block, but leaves it in the old section
            if (object->m_middleSectionIndex != static_cast<int>(object->m_positionY * m_sectionYFactor))
                data->m_oldSections.push_back({object, object->m_middleSectionIndex});
        }

        auto& releaseP1 = *reinterpret_cast<std::array<bool, 3>*>(&m_clickReleased[0]);
        auto& releaseP2 = *reinterpret_cast<std::array<bool, 3>*>(&m_clickReleased[3]);

        data->m_player1 = GDH::PracticeFix::store(m_player1, releaseP1);
        
        if (m_gameState.m_isDualMode) {
            data->m_player2 = GDH::PracticeFix::store(m_player2, releaseP2);
        }
        
        return checkpoint;
    }

    void removeCheckpoint(bool first) {
        if (FrameStepper::g_back && m_checkpointArray->count()) {
            if (first) m_checkpointArray->removeObjectAtIndex(0);
            else m_checkpointArray->removeLastObject();
            
            return;
        }

        PlayLayer::removeCheckpoint(first);
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        if (!checkpoint) return PlayLayer::loadFromCheckpoint(checkpoint);

        auto data = static_cast<PracticeFixCheckpointObject*>(checkpoint)->m_fields.self();

        // platformer checkpoint isn't the same moment
        if (data->m_levelID != m_uID || checkpoint->m_player1Checkpoint->m_platformerCheckpoint)
            return PlayLayer::loadFromCheckpoint(checkpoint);

        // the game doesn't count dynamic moves (for exapmle portals in "GD Randomizer")
        auto& moves = checkpoint->m_effectManagerState.m_unorderedMapInt_pair_double_double;
        auto usualMoves = moves;
        for (auto& [group, move] : data->m_level.dynamicMoves) {
            moves[group].first += move.first;
            moves[group].second += move.second;
        }

        PlayLayer::loadFromCheckpoint(checkpoint);

        moves = usualMoves;
        m_effectManager->m_unkMap578 = usualMoves;

        m_fields->m_level = data->m_level;
        m_dualTouchTrigger = data->m_dualTouchTrigger;

        for (auto& block : data->m_level.brokenBlocks) block->destroyObject();
        for (auto& trigger : data->m_level.usedTriggers) trigger->m_activatedByPlayer1 = trigger->m_activatedByPlayer2 = true;

        // the game forgets the last scale, so block "grows" in one step and pushes the player
        for (auto& scale : data->m_scales) {
            scale.object->m_scaleX = scale.scaleX;
            scale.object->m_scaleY = scale.scaleY;
            scale.object->m_customScaleX = scale.lastScaleX;
            scale.object->m_customScaleY = scale.lastScaleY;
        }

        for (auto& [object, section] : data->m_oldSections) {
            double positionY = object->m_positionY;
            object->m_positionY = (section + 0.5f) / m_sectionYFactor;
            this->updateObjectSection(object);
            object->m_positionY = positionY;
        }

        // orbs that player already touches
        for (auto& [id, object] : m_gameState.m_stateObjects) object->powerOnObject(m_gameState.m_commandIndex);

        // time warp is applied after the checkpoint is created, so it can still be in the queue
        if (m_gameState.m_queuedTimeWarp > 0.f) this->updateTimeWarp(m_gameState.m_queuedTimeWarp);

        auto& releaseP1 = *reinterpret_cast<std::array<bool, 3>*>(&m_clickReleased[0]);
        auto& releaseP2 = *reinterpret_cast<std::array<bool, 3>*>(&m_clickReleased[3]);

        GDH::PracticeFix::apply(m_player1, data->m_player1, releaseP1);
        
        if (m_gameState.m_isDualMode) {
            GDH::PracticeFix::apply(m_player2, data->m_player2, releaseP2);
        }
        else {
            releaseP2.fill(true);
        }
    }

    void resetLevel() {
        // loadFromCheckpoint brings them back
        m_fields->m_level = {};
        m_clickReleased.fill(true);
        
        PlayLayer::resetLevel();

        if (!m_checkpointArray->count()) GDH::PracticeFix::reset(this);

        auto& engine = GDH::ReplayEngine::get();
        if (engine.mode != state::disable) return;

        if (auto gjbgl = GJBaseGameLayer::get()) {
            gjbgl->m_queuedButtons.clear();
            
            bool swapControls = engine.swap_controls();
            for (int i = 0; i < 3; ++i) {
                if (!m_clickReleased[i]) {
                    engine.customHandleButton(gjbgl, false, static_cast<PlayerButton>(i + 1), !swapControls);
                }
                if (!m_clickReleased[i + 3]) {
                    engine.customHandleButton(gjbgl, false, static_cast<PlayerButton>(i + 1), swapControls);
                }
            }

            auto isJumpButtonPressedForPlayer = [](UILayer* ui, bool player1) -> bool {
                if (player1) {
                    return (ui->m_p1TouchId != -1 || ui->m_p1Jumping);
                } else {
                    return (ui->m_p2TouchId != -1 || ui->m_p2Jumping);
                }
            };

            if (isJumpButtonPressedForPlayer(gjbgl->m_uiLayer, true)) {
                gjbgl->queueButton(1, true, false, 0.0);
            }
            
            if (isJumpButtonPressedForPlayer(gjbgl->m_uiLayer, false)) {
                gjbgl->queueButton(1, true, true, 0.0);
            }
        }
    }
};

class $modify(PracticeFixGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Practice Fix");        
        
        hack.addHookPtr(self.getHook("GJBaseGameLayer::handleButton"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::destroyObject"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::processDynamicObjectActions"));
        (void) self.setHookPriority("GJBaseGameLayer::handleButton", geode::Priority::Late); 
    }

    void destroyObject(GameObject* object) {
        GJBaseGameLayer::destroyObject(object);

        auto pl = static_cast<PracticeFixPlayLayer*>(typeinfo_cast<PlayLayer*>(this));
        if (pl && object->m_isDisabled && object->m_objectType == GameObjectType::Breakable) pl->m_fields->m_level.brokenBlocks.push_back(object);
    }

    void processDynamicObjectActions(int type, float dt) {
        auto pl = static_cast<PracticeFixPlayLayer*>(typeinfo_cast<PlayLayer*>(this));
        if (!pl) return GJBaseGameLayer::processDynamicObjectActions(type, dt);

        auto getMove = [this](int group) {
            auto node = m_effectManager->tryGetMoveCommandNode(group);
            return node ? std::pair(node->m_moveX, node->m_moveY) : std::pair(0.0, 0.0);
        };

        std::unordered_map<int, std::pair<double, double>> before;
        for (auto& action : m_gameState.m_dynamicMoveActions) before[action.m_targetGroupID] = getMove(action.m_targetGroupID);

        GJBaseGameLayer::processDynamicObjectActions(type, dt);

        for (auto& [group, move] : before) {
            auto now = getMove(group);
            auto& total = pl->m_fields->m_level.dynamicMoves[group];
            total.first += now.first - move.first;
            total.second += now.second - move.second;
        }
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (GDH::ReplayEngine::get().swap_controls()) {
            isPlayer1 = !isPlayer1;
        }

        if (button == 5) {
            if (!down) {
                int base = isPlayer1 ? 0 : 3;
                m_clickReleased[base + 1] = true;
                m_clickReleased[base + 2] = true;
            }
            return;
        }

        if (button < 1 || button > 3)
            return;

        int index = button - 1 + (isPlayer1 ? 0 : 3);
        m_clickReleased[index] = !down;
    }
};

class $modify(PracticeFixEffectGameObject, EffectGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Practice Fix");

        hack.addHookPtr(self.getHook("EffectGameObject::triggerActivated"));
    }

    void triggerActivated(float xPosition) {
        EffectGameObject::triggerActivated(xPosition);

        auto pl = static_cast<PracticeFixPlayLayer*>(PlayLayer::get());
        if (pl && m_isSpawnTriggered && !m_isMultiTriggered) pl->m_fields->m_level.usedTriggers.push_back(this);
    }
};