#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJEffectManager.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/RandTriggerGameObject.hpp>
#include <Geode/modify/SpawnTriggerGameObject.hpp>
#include <Geode/modify/CheckpointObject.hpp>
#include <bit>
#include <random>
#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../core/replayEngine.hpp"
#include "../../interface/imgui/widget_helper.hpp"
#include "../../interface/imgui/widgetH.hpp"
#include "../../interface/cocos/hack_settings_popup.hpp"

GUI_HACK_CREATE("Level", "Derandomizer", "Removes randomness from the level, the same seed always gives the same result", true);

class Derandomizer {
public:
    static Derandomizer& get() {
        static Derandomizer instance;
        return instance;
    }

    Derandomizer& operator=(const Derandomizer&) = delete;
    Derandomizer(const Derandomizer&) = delete;

    std::unordered_map<uint64_t, uint64_t> activations;

    void handle_frame() {
        auto& engine = GDH::ReplayEngine::get();
        GameToolbox::fast_srand(mix(engine.get_seed(), engine.get_current_frame()));
    }

    void handle_variance(GJBaseGameLayer* self) {
        std::mt19937_64 random(GDH::ReplayEngine::get().get_seed());

        for (auto& value : self->m_varianceValues)
            value = (random() % 32768) / 32767.f * 2.f - 1.f;

        for (auto object : geode::cocos::CCArrayExt<GameObject*>(self->m_objects))
            object->m_varianceIndex = static_cast<short>(random() % 1900);
    }

    // the result depends only on the number of activations
    void handle_object(GameObject* object, geode::Function<void()> original) {
        auto state = GameToolbox::getfast_srand();

        // m_uniqueID is different with low detail mode, position is always the same
        uint64_t id = mix(object->m_objectID, std::bit_cast<uint32_t>(object->m_startPosition.x));
        id = mix(id, std::bit_cast<uint32_t>(object->m_startPosition.y));

        uint64_t seed = mix(GDH::ReplayEngine::get().get_seed(), id);
        GameToolbox::fast_srand(mix(seed, activations[id]++));

        original();
        GameToolbox::fast_srand(state);
    }

    void handle_toggle(bool enabled) {
        activations.clear();

        auto pl = PlayLayer::get();
        if (!pl) return;

        // startpos state is cached with already chosen random groups
        pl->m_checkpointsDict->removeAllObjects();
        if (!enabled) return;

        for (auto object : geode::cocos::CCArrayExt<GameObject*>(pl->m_objects)) {
            if (object->m_objectID != 1912 && object->m_objectID != 2068) continue;

            ImGuiH::AddPopup("Level has random triggers, restart it from 0% to make them repeatable");
            break;
        }
    }
private:
    Derandomizer() = default;

    uint64_t mix(uint64_t seed, uint64_t value) {
        seed = (seed ^ value) + 0x9E3779B97F4A7C15ull;
        seed = (seed ^ (seed >> 30)) * 0xBF58476D1CE4E5B9ull;
        seed = (seed ^ (seed >> 27)) * 0x94D049BB133111EBull;
        return seed ^ (seed >> 31);
    }
};

class $modify(DerandomizerGJEffectManager, GJEffectManager) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("GJEffectManager::updateSpawnTriggers"));
    }

    void updateSpawnTriggers(float dt) {
        Derandomizer::get().handle_frame();
        GJEffectManager::updateSpawnTriggers(dt);
    }
};

class $modify(DerandomizerEffectGameObject, EffectGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("EffectGameObject::triggerObject"));
    }

    void triggerObject(GJBaseGameLayer* layer, int uniqueID, const std::vector<int>* remapKeys) {
        if (m_objectID != 1912) return EffectGameObject::triggerObject(layer, uniqueID, remapKeys);

        Derandomizer::get().handle_object(this, [&] {
            EffectGameObject::triggerObject(layer, uniqueID, remapKeys);
        });
    }
};

class $modify(DerandomizerRandTriggerGameObject, RandTriggerGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("RandTriggerGameObject::triggerObject"));
    }

    void triggerObject(GJBaseGameLayer* layer, int uniqueID, const std::vector<int>* remapKeys) {
        if (m_objectID != 2068) return RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);

        Derandomizer::get().handle_object(this, [&] {
            RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);
        });
    }
};

class $modify(DerandomizerSpawnTriggerGameObject, SpawnTriggerGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("SpawnTriggerGameObject::triggerObject"));
    }

    void triggerObject(GJBaseGameLayer* layer, int uniqueID, const std::vector<int>* remapKeys) {
        if (m_delayRange == 0.f) return SpawnTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);

        Derandomizer::get().handle_object(this, [&] {
            SpawnTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);
        });
    }
};

class $modify(DerandomizerGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("GJBaseGameLayer::setupLevelStart"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::teleportPlayer"));

        hack.setHandler([](bool enabled) {
            Derandomizer::get().handle_toggle(enabled);
        });

        hack.setCustomWindowImGui([] {
            ImGuiWidgetConfig::DragInt("##derandomizer::seed", "level.derandomizer::seed", 1.f, 1, INT_MAX, 1, "Seed: %d");
        });

        hack.setCustomWindowCocos([](cocos2d::CCNode* popupNode) {
            auto* popup = static_cast<HackSettingsPopup*>(popupNode);
            popup->addConfigIntInput("Seed", "level.derandomizer::seed", 1, INT_MAX, 1);
        });
    }

    void setupLevelStart(LevelSettingsObject* settings) {
        auto& engine = GDH::ReplayEngine::get();
        if (engine.mode == state::record && engine.get_current_frame() == 0) engine.lock_seed();

        auto& derandomizer = Derandomizer::get();
        derandomizer.activations.clear();
        derandomizer.handle_variance(this);
        derandomizer.handle_frame();
        GJBaseGameLayer::setupLevelStart(settings);
    }

    void teleportPlayer(TeleportPortalObject* object, PlayerObject* player) {
        auto exits = getGroup(object->m_targetGroupID);
        if (object->m_orangePortal || object->m_targetGroupID <= 0 || exits->count() < 2) {
            return GJBaseGameLayer::teleportPlayer(object, player);
        }

        Derandomizer::get().handle_object(object, [&] {
            float offset = object->m_teleportYOffset;
            object->m_orangePortal = static_cast<TeleportPortalObject*>(exits->objectAtIndex(GameToolbox::fast_rand() % exits->count()));
            GJBaseGameLayer::teleportPlayer(object, player);

            object->m_orangePortal = nullptr;
            object->m_teleportYOffset = offset;
        });
    }
};

class $modify(DerandomizerCheckpointObject, CheckpointObject) {
    struct Fields {
        std::unordered_map<uint64_t, uint64_t> m_activations;
    };
};

class $modify(DerandomizerPlayLayer, PlayLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Derandomizer");

        hack.addHookPtr(self.getHook("PlayLayer::createCheckpoint"));
        hack.addHookPtr(self.getHook("PlayLayer::loadFromCheckpoint"));
    }

    CheckpointObject* createCheckpoint() {
        auto checkpoint = PlayLayer::createCheckpoint();
        if (!checkpoint) return checkpoint;

        auto fields = static_cast<DerandomizerCheckpointObject*>(checkpoint)->m_fields.self();
        fields->m_activations = Derandomizer::get().activations;

        return checkpoint;
    }

    void loadFromCheckpoint(CheckpointObject* checkpoint) {
        if (!checkpoint) return PlayLayer::loadFromCheckpoint(checkpoint);

        auto& derandomizer = Derandomizer::get();
        derandomizer.handle_variance(this);
        PlayLayer::loadFromCheckpoint(checkpoint);

        auto fields = static_cast<DerandomizerCheckpointObject*>(checkpoint)->m_fields.self();
        derandomizer.activations = fields->m_activations;
    }
};