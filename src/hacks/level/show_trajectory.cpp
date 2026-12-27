#include <Geode/Geode.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/EffectGameObject.hpp>
#include <Geode/modify/EnhancedGameObject.hpp>
#include <Geode/modify/HardStreak.hpp>

#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../interface/imgui/widget_helper.hpp"
#include "../../interface/imgui/widgetH.hpp"
#include "../../interface/cocos/hack_settings_popup.hpp"
#include "../../core/utils.hpp"
#include "../../core/checkpointData.hpp"
#include "imgui.h"

using namespace geode::prelude;

GUI_HACK_CREATE("Level", "Show Trajectory", "Draws the predicted paths of a player for continuous button holds/release", true);

namespace TrajectoryManager {
    static PlayerObject* dummy_jump = nullptr;
    static PlayerObject* dummy_normal = nullptr;

    static bool is_simulating = false;
    static bool simulation_dead = false;
    static bool needs_update = false;

    static float dt_step = 0.25f;
    static cocos2d::CCDrawNode* draw_node = nullptr;

    // config is too slow to read it on every step
    struct Settings {
        int iterations = 150;
        int stepMultiplier = 1;
        bool noCollisions = false;
        bool player1 = true;
        bool player2 = true;
        cocos2d::ccColor4F jumpColor, normalColor, playerColor, playerInnerColor;
    };
    static Settings settings;

    static void loadSettings() {
        auto& config = Config::get();
        settings.iterations = config.get<int>("level.show_trajectory::iterations", 150);
        settings.stepMultiplier = std::max(1, config.get<int>("level.show_trajectory::step_multiplier", 1));
        settings.noCollisions = config.get<bool>("level.show_trajectory::no_collisions", false);
        settings.player1 = config.get<bool>("level.show_trajectory::player1", true);
        settings.player2 = config.get<bool>("level.show_trajectory::player2", true);
        settings.jumpColor = GDH::Utils::hexToColor4F(config.get<std::string>("level.show_trajectory::jumpColor", "#E900FFFF"));
        settings.normalColor = GDH::Utils::hexToColor4F(config.get<std::string>("level.show_trajectory::normalColor", "#00FFFFFF"));
        settings.playerColor = GDH::Utils::hexToColor4F(config.get<std::string>("level.show_hitboxes::playerColor", "#FF0000FF"));
        settings.playerInnerColor = GDH::Utils::hexToColor4F(config.get<std::string>("level.show_hitboxes::playerInnerColor", "#003FFFFF"));
    }

    // hitboxes of a section are collected once per frame
    struct NearObject {
        GameObject* object;
        float minX, maxX, minY, maxY;
    };
    static std::unordered_map<std::vector<GameObject*>*, std::vector<NearObject>> sections;
    static std::vector<GameObject*> near_objects;

    static std::unordered_set<GameObject*> activated_objects;

    static bool has_borders = false;
    static float min_portal_y = 0.f;
    static float max_portal_y = 0.f;

    static float getPortalSpeed(GameObject* object) {
        switch (object->m_objectID) {
            case 200: return 0.7f;
            case 201: return 0.9f;
            case 202: return 1.1f;
            case 203: return 1.3f;
            case 1334: return 1.6f;
            default: return 0.f;
        }
    }

    static bool isPredictable(GameObject* object) {
        if (object->m_isGroupDisabled || object->m_isDisabled) return false;

        switch (object->m_objectType) {
            case GameObjectType::Decoration:
            case GameObjectType::CollisionObject:
            case GameObjectType::SecretCoin:
            case GameObjectType::UserCoin:
            case GameObjectType::Collectible:
            case GameObjectType::DualPortal:
            case GameObjectType::SoloPortal:
            case GameObjectType::InverseMirrorPortal:
            case GameObjectType::NormalMirrorPortal:
            case GameObjectType::EnterEffectObject:
            case GameObjectType::CustomRing:
                return false;
            case GameObjectType::Modifier:
                return getPortalSpeed(object) != 0.f;
            default:
                return true;
        }
    }

    static std::vector<NearObject>& getSection(PlayLayer* layer, std::vector<GameObject*>* objects, int count) {
        auto [it, isNew] = sections.try_emplace(objects);
        auto& section = it->second;
        if (!isNew) return section;

        for (int i = 0; i < count; ++i) {
            auto object = objects->at(i);
            if (!object || object == layer->m_anticheatSpike || !isPredictable(object)) continue;

            bool isSlope = object->m_objectType == GameObjectType::Slope;
            auto rect = isSlope ? object->getObjectRect(2.f, 2.f) : object->getObjectRect();

            // the player can be moved by another object in the same step
            float offset = 30.f;
            if (object->m_objectRadius > 0.f) offset += object->m_objectRadius * std::max(object->m_scaleX, object->m_scaleY);
            section.push_back({object, rect.getMinX() - offset, rect.getMaxX() + offset, rect.getMinY() - offset, rect.getMaxY() + offset});
        }

        return section;
    }

    static void createDrawNode(cocos2d::CCLayer* layer, cocos2d::CCNode* debugNode) {
        auto* parent = debugNode ? debugNode->getParent() : layer;
        if (!parent) return;

        draw_node = cocos2d::CCDrawNode::create();
        draw_node->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
        draw_node->setZOrder(9999);
        draw_node->setID("trajectory-node"_spr);
        draw_node->m_bUseArea = false;
        parent->addChild(draw_node);
    }

    static PlayerObject* createVirtualPlayer(PlayLayer* layer) {
        if (!layer) return nullptr;
        auto* dummy = PlayerObject::create(1, 1, layer, layer, true);
        if (dummy) {
            dummy->setPosition({0, 105});
            dummy->setVisible(false);
            dummy->setID("trajectory-fake-player"_spr);
            if (layer->m_objectLayer) {
                layer->m_objectLayer->addChild(dummy);
            }
        }
        return dummy;
    }

    static void clearCollisionLogs(PlayerObject* player) {
        if (!player) return;
        if (player->m_collisionLogTop) player->m_collisionLogTop->removeAllObjects();
        if (player->m_collisionLogBottom) player->m_collisionLogBottom->removeAllObjects();
        if (player->m_collisionLogLeft) player->m_collisionLogLeft->removeAllObjects();
        if (player->m_collisionLogRight) player->m_collisionLogRight->removeAllObjects();
    }

    static void renderHitboxOutline(const cocos2d::CCRect& rect, const cocos2d::ccColor4F& border) {
        if (!draw_node) return;
        cocos2d::CCPoint vertices[4] = {
            {rect.getMinX(), rect.getMinY()},
            {rect.getMinX(), rect.getMaxY()},
            {rect.getMaxX(), rect.getMaxY()},
            {rect.getMaxX(), rect.getMinY()}
        };
        draw_node->drawPolygon(vertices, 4, {0.f, 0.f, 0.f, 0.f}, 0.25f, border);
    }

    static void simulatePath(PlayLayer* layer, PlayerObject* simPlayer, PlayerObject* sourcePlayer, bool isJumpInput) {
        if (!layer || !simPlayer || !sourcePlayer) return;

        simPlayer->copyAttributes(sourcePlayer);
        GDH::PracticeFix::copyPlayerState(sourcePlayer, simPlayer);

        simPlayer->m_playEffects = false;
        simPlayer->m_hasNoEffects = true;
        simPlayer->m_uniqueID = sourcePlayer->m_uniqueID; // objects remember players by id

        simPlayer->m_gravityMod = sourcePlayer->m_gravityMod;
        simPlayer->m_isSideways = sourcePlayer->m_isSideways;

        simPlayer->m_isDashing = sourcePlayer->m_isDashing;
        simPlayer->m_dashX = sourcePlayer->m_dashX;
        simPlayer->m_dashY = sourcePlayer->m_dashY;
        simPlayer->m_dashAngle = sourcePlayer->m_dashAngle;
        simPlayer->m_isOnGround = sourcePlayer->m_isOnGround;

        simPlayer->m_touchedRings = sourcePlayer->m_touchedRings;
        simPlayer->m_touchingRings->removeAllObjects();
        for (auto ring : CCArrayExt<RingObject*>(sourcePlayer->m_touchingRings)) {
            if (isPredictable(ring)) simPlayer->m_touchingRings->addObject(ring); // toggle orb would switch a real group
        }

        // speed portal that is touched right now works only on the next step
        if (layer->m_gameState.m_timeModRelated != 0.f) simPlayer->updateTimeMod(layer->m_gameState.m_timeModRelated, true);

        bool isFreeMode = layer->m_gameState.m_isFreeMode;
        activated_objects.clear();
        has_borders = false;
        simulation_dead = false;

        if (isJumpInput) {
            simPlayer->pushButton(PlayerButton::Jump);
        } else {
            simPlayer->releaseButton(PlayerButton::Jump);
            simPlayer->m_jumpBuffered = false;
        }

        simPlayer->setVisible(false);

        // iterations are counted for 240 TPS
        int joinedSteps = std::max(1, static_cast<int>(0.125f / dt_step));
        float dt = dt_step * joinedSteps * settings.stepMultiplier;
        int iterations = std::max(1, static_cast<int>(settings.iterations * 0.25f / dt));
        auto& lineColor = isJumpInput ? settings.jumpColor : settings.normalColor;

        for (int i = 0; i < iterations && !simulation_dead; ++i) {
            cocos2d::CCPoint lastPos = simPlayer->getPosition();

            simPlayer->m_totalTime += dt / 60.f;
            simPlayer->resetTouchedRings(false);
            clearCollisionLogs(simPlayer);

            simPlayer->update(dt);

            if (!settings.noCollisions && layer->checkCollisions(simPlayer, dt, false) == 1) {
                simulation_dead = true;
            }

            simPlayer->updateRotation(dt);
            simPlayer->m_lastPlayerPos = simPlayer->getPosition();

            draw_node->drawSegment(lastPos, simPlayer->getPosition(), 0.65f, lineColor);
        }

        layer->m_gameState.m_isFreeMode = isFreeMode;

        renderHitboxOutline(simPlayer->getObjectRect(), settings.playerColor);
        renderHitboxOutline(simPlayer->getObjectRect(0.25f, 0.25f), settings.playerInnerColor);
    }

    static void runTrajectorySimulation(PlayLayer* layer) {
        if (!layer || !draw_node) return;

        auto& config = Config::get();
        if (!config.get<bool>("level.show_trajectory", false)) {
            draw_node->clear();
            return;
        }

        if (!dummy_jump || !dummy_normal || !needs_update) return;
        needs_update = false;

        loadSettings();
        sections.clear();

        is_simulating = true;
        draw_node->clear();

        if (settings.player1) {
            simulatePath(layer, dummy_jump, layer->m_player1, true);
            simulatePath(layer, dummy_normal, layer->m_player1, false);
        }

        if (settings.player2 && layer->m_gameState.m_isDualMode) {
            simulatePath(layer, dummy_jump, layer->m_player2, true);
            simulatePath(layer, dummy_normal, layer->m_player2, false);
        }

        is_simulating = false;
    }

    static void reset() {
        dummy_jump = nullptr;
        dummy_normal = nullptr;
        draw_node = nullptr;
        is_simulating = false;
        simulation_dead = false;
        needs_update = false;
        sections.clear();
    }
}

class $modify(ShowTrajectoryPlayLayer, PlayLayer) {
    struct Fields {
        cocos2d::CCDrawNode* m_drawNode = nullptr;

        ~Fields() {
            // the next level can be created before this one is destroyed
            if (m_drawNode == TrajectoryManager::draw_node) TrajectoryManager::reset();
        }
    };

    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        (void) self.setHookPriority("PlayLayer::destroyPlayer", -50); 
        hack.addHookPtr(self.getHook("PlayLayer::destroyPlayer"));
        hack.addHookPtr(self.getHook("PlayLayer::playEndAnimationToPos"));
        hack.addHookPtr(self.getHook("PlayLayer::playGravityEffect"));
        hack.addHookPtr(self.getHook("PlayLayer::toggleGlitter"));
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        TrajectoryManager::dummy_jump = TrajectoryManager::createVirtualPlayer(this);
        TrajectoryManager::dummy_normal = TrajectoryManager::createVirtualPlayer(this);
        TrajectoryManager::createDrawNode(this, m_debugDrawNode);
        m_fields->m_drawNode = TrajectoryManager::draw_node;

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (object != m_anticheatSpike && TrajectoryManager::is_simulating) {
            if (player == TrajectoryManager::dummy_jump || player == TrajectoryManager::dummy_normal) {
                TrajectoryManager::simulation_dead = true;
                return;
            }
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void playEndAnimationToPos(cocos2d::CCPoint position) {
        if (TrajectoryManager::is_simulating) return;
        PlayLayer::playEndAnimationToPos(position);
    }

    void playGravityEffect(bool flip) {
        if (TrajectoryManager::is_simulating) return;
        PlayLayer::playGravityEffect(flip);
    }

    void toggleGlitter(bool visible) {
        if (TrajectoryManager::is_simulating) return;
        PlayLayer::toggleGlitter(visible);
    }
};

class $modify(ShowTrajectoryBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("GJBaseGameLayer::canBeActivatedByPlayer"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::collisionCheckObjects"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::flipGravity"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::playerTouchedRing"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::playerTouchedTrigger"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::playerWillSwitchMode"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::getMinPortalY"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::getMaxPortalY"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::teleportPlayer"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::checkCameraLimitAfterTeleport"));
        hack.addHookPtr(self.getHook("GJBaseGameLayer::gameEventTriggered"));
    }

    void updateCamera(float dt) {
        TrajectoryManager::needs_update = true;
        GJBaseGameLayer::updateCamera(dt);
    }

    // the game makes several steps per frame, but only the last one is visible
    void visit() override {
        if (auto pl = PlayLayer::get())
            TrajectoryManager::runTrajectorySimulation(pl);

        GJBaseGameLayer::visit();
    }

    bool canBeActivatedByPlayer(PlayerObject* player, EffectGameObject* object) {
        if (TrajectoryManager::is_simulating) {
            return !object->hasBeenActivatedByPlayer(player) && TrajectoryManager::activated_objects.insert(object).second;
        }
        return GJBaseGameLayer::canBeActivatedByPlayer(player, object);
    }

    void collisionCheckObjects(PlayerObject* player, std::vector<GameObject*>* objects, int objectCount, float dt) {
        if (!TrajectoryManager::is_simulating) {
            GJBaseGameLayer::collisionCheckObjects(player, objects, objectCount, dt);
            return;
        }

        auto& nearObjects = TrajectoryManager::near_objects;
        nearObjects.clear();

        auto rect = player->getObjectRect();
        for (auto& [object, minX, maxX, minY, maxY] : TrajectoryManager::getSection(PlayLayer::get(), objects, objectCount)) {
            if (rect.getMaxX() < minX || rect.getMinX() > maxX || rect.getMaxY() < minY || rect.getMinY() > maxY) continue;
            nearObjects.push_back(object);
        }

        if (!nearObjects.empty()) GJBaseGameLayer::collisionCheckObjects(player, &nearObjects, nearObjects.size(), dt);
    }

    void flipGravity(PlayerObject* object, bool flip, bool noEffects) {
        if (TrajectoryManager::is_simulating) return object->flipGravity(flip, true);
        GJBaseGameLayer::flipGravity(object, flip, noEffects);
    }

    void playerTouchedRing(PlayerObject* player, RingObject* object) {
        if (!TrajectoryManager::is_simulating) return GJBaseGameLayer::playerTouchedRing(player, object);

        if (!player->m_touchingRings->containsObject(object)) player->m_touchingRings->addObject(object);
        player->m_touchedRings.insert(object->m_uniqueID);

        bool isFlying = player->m_isShip || player->m_isBird || player->m_isDart || player->m_isSwing;
        if (!isFlying && !object->m_claimTouch) player->ringJump(object, false);
    }

    void playerTouchedTrigger(PlayerObject* player, EffectGameObject* object) {
        if (!TrajectoryManager::is_simulating) return GJBaseGameLayer::playerTouchedTrigger(player, object);

        if (TrajectoryManager::activated_objects.insert(object).second)
            player->updateTimeMod(TrajectoryManager::getPortalSpeed(object), true);
    }

    void playerWillSwitchMode(PlayerObject* player, GameObject* object) {
        if (!TrajectoryManager::is_simulating) return GJBaseGameLayer::playerWillSwitchMode(player, object);

        auto portal = static_cast<EffectGameObject*>(object);
        float height = getGroundHeightForMode(static_cast<int>(object->m_objectType));
        float bottom = object->getStartPos().y - height / 2;
        if (!portal->m_cameraDisableGridSnap) bottom = std::floor(bottom / 30.f) * 30.f;

        TrajectoryManager::has_borders = true;
        TrajectoryManager::min_portal_y = std::max(bottom, 90.f);
        TrajectoryManager::max_portal_y = TrajectoryManager::min_portal_y + height;
        m_gameState.m_isFreeMode = portal->m_cameraIsFreeMode;
    }

    float getMinPortalY() {
        if (TrajectoryManager::is_simulating && TrajectoryManager::has_borders) return TrajectoryManager::min_portal_y;
        return GJBaseGameLayer::getMinPortalY();
    }

    float getMaxPortalY() {
        if (TrajectoryManager::is_simulating && TrajectoryManager::has_borders) return TrajectoryManager::max_portal_y;
        return GJBaseGameLayer::getMaxPortalY();
    }

    void teleportPlayer(TeleportPortalObject* object, PlayerObject* player) {
        if (!TrajectoryManager::is_simulating) return GJBaseGameLayer::teleportPlayer(object, player);

        // the exit is random, so nobody knows where the path continues
        if (!object->m_orangePortal && object->m_targetGroupID > 0 && getGroup(object->m_targetGroupID)->count() > 1) {
            TrajectoryManager::simulation_dead = true;
            return;
        }

        bool noEffects = object->m_hasNoEffects;
        object->m_hasNoEffects = true;
        GJBaseGameLayer::teleportPlayer(object, player);
        object->m_hasNoEffects = noEffects;
    }

    void checkCameraLimitAfterTeleport(PlayerObject* player, float yOffset) {
        if (TrajectoryManager::is_simulating) return;
        GJBaseGameLayer::checkCameraLimitAfterTeleport(player, yOffset);
    }

    void gameEventTriggered(GJGameEvent event, int material, int playerID) {
        if (TrajectoryManager::is_simulating) return;
        GJBaseGameLayer::gameEventTriggered(event, material, playerID);
    }

    void destroyObject(GameObject *object) {
        if (TrajectoryManager::is_simulating) {
            if (object->m_objectType == GameObjectType::Breakable) return;
        }
        GJBaseGameLayer::destroyObject(object);
    }
};

class $modify(ShowTrajectoryPlayerObject, PlayerObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("PlayerObject::update"));
        hack.addHookPtr(self.getHook("PlayerObject::stopDashing"));
        hack.addHookPtr(self.getHook("PlayerObject::playSpiderDashEffect"));
        hack.addHookPtr(self.getHook("PlayerObject::incrementJumps"));
    }

    void update(float dt) {
        PlayerObject::update(dt);
        if (!TrajectoryManager::is_simulating) TrajectoryManager::dt_step = dt;
    }

    void stopDashing() {
        if (!TrajectoryManager::is_simulating)
            return PlayerObject::stopDashing();

        bool orig = m_playEffects;

        m_playEffects = false;
        PlayerObject::stopDashing();
        m_playEffects = orig;
    }

    void playSpiderDashEffect(cocos2d::CCPoint from, cocos2d::CCPoint to) {
        if (TrajectoryManager::is_simulating) return;
        PlayerObject::playSpiderDashEffect(from, to);
    }

    void incrementJumps() {
        if (TrajectoryManager::is_simulating) return;
        PlayerObject::incrementJumps();
    }
};

class $modify(ShowTrajectoryEffectGameObject, EffectGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("EffectGameObject::triggerObject"));
    }

    void triggerObject(GJBaseGameLayer* layer, int uniqueID, const std::vector<int>* remapKeys) {
        if (TrajectoryManager::is_simulating) return;
        EffectGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
};

class $modify(ShowTrajectoryEnhancedGameObject, EnhancedGameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("EnhancedGameObject::activatedByPlayer"));
    }

    void activatedByPlayer(PlayerObject* player) {
        if (TrajectoryManager::is_simulating) return;
        EnhancedGameObject::activatedByPlayer(player);
    }
};

class $modify(ShowTrajectoryGameObject, GameObject) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("GameObject::playShineEffect"));
    }

    void playShineEffect() {
        if (TrajectoryManager::is_simulating) return;
        GameObject::playShineEffect();
    }
};

class $modify(ShowTrajectoryHardStreak, HardStreak) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");       

        hack.addHookPtr(self.getHook("HardStreak::addPoint"));
    }

    void addPoint(cocos2d::CCPoint point) {
        if (TrajectoryManager::is_simulating) return;
        HardStreak::addPoint(point);
    }
};

$execute {
    auto& config = Config::get();
    auto& gui = GDH::Gui::get();
    auto& hack = gui.getWindow("Level").findHackByName("Show Trajectory");

    hack.setCustomWindowImGui([
        iterationsKey = hack.formatAdditionalSetting("iterations"),
        cJumpKey = hack.formatAdditionalSetting("jumpColor"),
        cNormalKey = hack.formatAdditionalSetting("normalColor"),
        cPlayerKey = hack.formatAdditionalSetting("playerColor"),
        cPlayerInnerKey = hack.formatAdditionalSetting("playerInnerColor"),
        noCollisionsKey = hack.formatAdditionalSetting("no_collisions"),
        player1Key = hack.formatAdditionalSetting("player1"),
        player2Key = hack.formatAdditionalSetting("player2"),
        stepMultiplierKey = hack.formatAdditionalSetting("step_multiplier")
    ]{
        ImGuiWidgetConfig::DragInt("##Trajectory_Iterations", iterationsKey, 1, 10, 2000, 150, "Iterations: %d");
        ImGuiH::Tooltip("240 iterations are always one second, any TPS gives the same length", ImGui::IsItemHovered());
        ImGuiWidgetConfig::DragInt("##Trajectory_StepMultiplier", stepMultiplierKey, 1, 1, 10, 1, "Inaccuracy Multiplier: %dx");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGuiWidgetConfig::Checkbox("Player 1", player1Key, true);
        ImGui::SameLine();
        ImGuiWidgetConfig::Checkbox("Player 2", player2Key, true);
        ImGuiWidgetConfig::Checkbox("Disable Collisions", noCollisionsKey, false);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Line Colors:");
        ImGuiWidgetConfig::ColorEdit4Hex("Jump Trajectory", cJumpKey, "#E900FFFF");
        ImGuiWidgetConfig::ColorEdit4Hex("Normal Trajectory", cNormalKey, "#00FFFFFF");
    });

    hack.setCustomWindowCocos([
        iterationsKey = hack.formatAdditionalSetting("iterations"),
        cJumpKey = hack.formatAdditionalSetting("jumpColor"),
        cNormalKey = hack.formatAdditionalSetting("normalColor"),
        cPlayerKey = hack.formatAdditionalSetting("playerColor"),
        cPlayerInnerKey = hack.formatAdditionalSetting("playerInnerColor"),
        noCollisionsKey = hack.formatAdditionalSetting("no_collisions"),
        player1Key = hack.formatAdditionalSetting("player1"),
        player2Key = hack.formatAdditionalSetting("player2"),
        stepMultiplierKey = hack.formatAdditionalSetting("step_multiplier")
    ](cocos2d::CCNode* popupNode){
        auto* popup = static_cast<HackSettingsPopup*>(popupNode);
        popup->addConfigIntInput("Iterations", iterationsKey, 10, 2000, 150);
        popup->addConfigIntInput("Inaccuracy Multiplier (1 - 10)", stepMultiplierKey, 1, 10, 1);

        popup->addConfigToggle("Player 1", player1Key, true);
        popup->addConfigToggle("Player 2", player2Key, true);
        popup->addConfigToggle("Disable Collisions", noCollisionsKey, false);

        popup->addSeparator();

        popup->addConfigColor4Hex("Jump Trajectory", cJumpKey, "#E900FFFF");
        popup->addConfigColor4Hex("Normal Trajectory", cNormalKey, "#00FFFFFF");
    });
}