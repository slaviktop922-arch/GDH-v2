#include "variables.hpp"
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

bool GDH::Variables::player2 = false;
std::map<std::pair<int, int>, double> GDH::Variables::locked;

static const float s_speeds[] = {0.7f, 0.9f, 1.1f, 1.3f, 1.6f};
static const int s_zLayers[] = {-5, -3, -1, 1, 3, 0, 5, 7, 9, 11};

static PlayerObject* getPlayer() {
    auto gjbgl = GJBaseGameLayer::get();
    if (!gjbgl) return nullptr;
    if (gjbgl->m_isEditor && gjbgl->m_playbackMode == PlaybackMode::Not) return nullptr;
    return GDH::Variables::player2 ? gjbgl->m_player2 : gjbgl->m_player1;
}

static std::vector<GameObject*> getSelected(EditorUI* editor) {
    std::vector<GameObject*> objects;
    if (editor->m_selectedObjects && editor->m_selectedObjects->count() > 0) {
        for (auto obj : CCArrayExt<GameObject*>(editor->m_selectedObjects))
            objects.push_back(obj);
    } else if (editor->m_selectedObject) {
        objects.push_back(editor->m_selectedObject);
    }
    return objects;
}

static CCPoint getCenter(const std::vector<GameObject*>& objects) {
    CCPoint min = objects[0]->getPosition();
    CCPoint max = min;
    for (auto obj : objects) {
        auto pos = obj->getPosition();
        min.x = std::min(min.x, pos.x);
        min.y = std::min(min.y, pos.y);
        max.x = std::max(max.x, pos.x);
        max.y = std::max(max.y, pos.y);
    }
    return (min + max) / 2.f;
}

const std::vector<GDH::Variables::Item>& GDH::Variables::getItems(int category) {
    if (category == 0) return playerItems;
    if (category == 1) return levelItems;
    return creatorItems;
}

std::string GDH::Variables::getStatus(int category) {
    if (category == 2) {
        auto editor = EditorUI::get();
        if (!editor) return "Not in the editor";

        auto objects = getSelected(editor);
        if (objects.empty()) return "No objects selected";
        if (objects.size() > 1) return fmt::format("{} objects selected", objects.size());

        auto obj = objects[0];
        std::string groups;
        for (int i = 0; i < obj->m_groupCount; i++) {
            int id = obj->getGroupID(i);
            if (id <= 0) continue;
            if (!groups.empty()) groups += ", ";
            groups += std::to_string(id);
        }

        if (groups.empty()) return fmt::format("Object ID {}", obj->m_objectID);
        return fmt::format("Object ID {}, Groups: {}", obj->m_objectID, groups);
    }

    auto gjbgl = GJBaseGameLayer::get();
    if (!gjbgl || !gjbgl->m_level) return "Not in a level";

    if (category == 0) {
        if (!getPlayer()) return "Start playtest to edit player";
        return player2 ? "Player 2" : "Player 1";
    }

    return gjbgl->m_level->m_levelName;
}

bool GDH::Variables::get(int category, int index, double& value) {
    if (category == 0) {
        auto player = getPlayer();
        if (!player) return false;

        switch (index) {
            case 0: value = player->m_position.x; break;
            case 1: value = player->m_position.y; break;
            case 2: value = player->m_yVelocity; break;
            case 3: {
                int closest = 0;
                for (int i = 1; i < 5; i++) {
                    if (std::abs(player->m_playerSpeed - s_speeds[i]) < std::abs(player->m_playerSpeed - s_speeds[closest]))
                        closest = i;
                }
                value = closest;
                break;
            }
            case 4: value = player->m_gravityMod; break;
            case 5: value = player->m_vehicleSize != 1.f; break;
            case 6: value = player->m_isUpsideDown; break;
            case 7: value = player->getRotation(); break;
            default: return false;
        }
        return true;
    }

    if (category == 1) {
        auto gjbgl = GJBaseGameLayer::get();
        if (!gjbgl || !gjbgl->m_level) return false;
        auto level = gjbgl->m_level;

        switch (index) {
            case 0: value = gjbgl->m_attempts; break;
            case 1: value = level->m_attempts.value(); break;
            case 2: value = level->m_jumps.value(); break;
            case 3: value = level->m_normalPercent.value(); break;
            case 4: value = level->m_practicePercent; break;
            case 5: value = gjbgl->m_gameState.m_timeWarp; break;
            case 6: value = gjbgl->m_gameState.m_cameraZoom; break;
            case 7: {
                auto pl = PlayLayer::get();
                if (!pl) return false;
                value = pl->getCurrentPercent();
                break;
            }
            case 8: value = gjbgl->m_gameState.m_levelTime; break;
            case 9: value = level->m_songID; break;
            case 10: value = level->m_levelID.value(); break;
            default: return false;
        }
        return true;
    }

    auto editor = EditorUI::get();
    if (!editor) return false;

    switch (index) {
        case 20: value = editor->m_editorLayer->m_currentLayer; return true;
        case 21: value = editor->m_editorLayer->m_objectLayer->getScale(); return true;
        case 22: value = editor->m_selectedObjectIndex; return true;
    }

    auto objects = getSelected(editor);
    if (objects.empty()) return false;
    auto obj = objects[0];

    switch (index) {
        case 0: value = getCenter(objects).x; break;
        case 1: value = getCenter(objects).y; break;
        case 4: value = obj->getRotation(); break;
        case 6: case 7: value = obj->m_scaleX; break;
        case 8: value = obj->m_scaleY; break;
        case 9:
            value = 5; // Default
            for (int i = 0; i < 10; i++) {
                if (static_cast<int>(obj->m_zLayer) == s_zLayers[i]) value = i;
            }
            break;
        case 10: value = obj->m_zOrder; break;
        case 11: value = obj->m_editorLayer; break;
        case 12: value = obj->m_editorLayer2; break;
        case 15: value = obj->m_isDontFade; break;
        case 16: value = obj->m_isDontEnter; break;
        case 17: value = obj->m_hasNoGlow; break;
        case 18: value = obj->m_isNoTouch; break;
        case 19: value = obj->m_isHighDetail; break;
        default: value = 0; break;
    }
    return true;
}

void GDH::Variables::set(int category, int index, double value) {
    int ivalue = static_cast<int>(std::round(value));
    float fvalue = static_cast<float>(value);

    if (category == 0) {
        auto player = getPlayer();
        if (!player) return;

        switch (index) {
            case 0:
                player->m_position.x = fvalue;
                player->setPosition(player->m_position);
                break;
            case 1:
                player->m_position.y = fvalue;
                player->setPosition(player->m_position);
                break;
            case 2: player->m_yVelocity = value; break;
            case 3: player->updateTimeMod(s_speeds[std::clamp(ivalue, 0, 4)], true); break;
            case 4: player->m_gravityMod = fvalue; break;
            case 5: player->togglePlayerScale(ivalue != 0, true); break;
            case 6: player->flipGravity(ivalue != 0, true); break;
        }
        return;
    }

    if (category == 1) {
        auto gjbgl = GJBaseGameLayer::get();
        if (!gjbgl || !gjbgl->m_level) return;
        auto level = gjbgl->m_level;

        switch (index) {
            case 0:
                gjbgl->m_attempts = std::max(ivalue, 1);
                if (auto pl = PlayLayer::get(); pl && pl->m_attemptLabel)
                    pl->m_attemptLabel->setString(fmt::format("Attempt {}", gjbgl->m_attempts).c_str());
                break;
            case 1: level->m_attempts = std::max(ivalue, 0); break;
            case 2: level->m_jumps = std::max(ivalue, 0); break;
            case 3: level->m_normalPercent = std::clamp(ivalue, 0, 100); break;
            case 4: level->m_practicePercent = std::clamp(ivalue, 0, 100); break;
            case 5:
                if (fvalue > 0.f) gjbgl->updateTimeWarp(fvalue);
                break;
            case 6:
                if (fvalue > 0.f) {
                    gjbgl->m_gameState.m_cameraZoom = fvalue;
                    gjbgl->m_gameState.m_targetCameraZoom = fvalue;
                }
                break;
        }
        return;
    }

    auto editor = EditorUI::get();
    if (!editor) return;

    switch (index) {
        case 20:
            editor->m_editorLayer->m_currentLayer = std::max(ivalue, -1);
            if (editor->m_currentLayerLabel)
                editor->m_currentLayerLabel->setString(ivalue < 0 ? "All" : std::to_string(ivalue).c_str());
            return;
        case 21:
            if (fvalue > 0.f) editor->updateZoom(fvalue);
            return;
        case 22: {
            auto frame = ObjectToolbox::sharedState()->intKeyToFrame(ivalue);
            if (frame && *frame) editor->m_selectedObjectIndex = ivalue;
            return;
        }
    }

    auto objects = getSelected(editor);
    if (objects.empty()) return;

    // move/rotate/scale can be reverted with the editor undo
    if (index <= 8) {
        auto array = CCArray::create();
        for (auto obj : objects) array->addObject(obj);
        editor->m_editorLayer->addToUndoList(UndoObject::createWithTransformObjects(array, UndoCommand::Transform), false);
    }

    auto center = getCenter(objects);
    float scale = std::max(fvalue, 0.01f);

    switch (index) {
        case 0: for (auto obj : objects) editor->moveObject(obj, {fvalue - center.x, 0.f}); break;
        case 1: for (auto obj : objects) editor->moveObject(obj, {0.f, fvalue - center.y}); break;
        case 2: for (auto obj : objects) editor->moveObject(obj, {fvalue, 0.f}); break;
        case 3: for (auto obj : objects) editor->moveObject(obj, {0.f, fvalue}); break;
        case 4: for (auto obj : objects) obj->setRotation(fvalue); break;
        case 5:
            for (auto obj : objects) {
                auto pos = obj->getPosition();
                editor->moveObject(obj, ccpRotateByAngle(pos, center, -CC_DEGREES_TO_RADIANS(fvalue)) - pos);
                obj->setRotation(obj->getRotation() + fvalue);
            }
            break;
        case 6:
            for (auto obj : objects) {
                obj->updateCustomScaleX(scale);
                obj->updateCustomScaleY(scale);
            }
            break;
        case 7: for (auto obj : objects) obj->updateCustomScaleX(scale); break;
        case 8: for (auto obj : objects) obj->updateCustomScaleY(scale); break;
        case 9:
            for (auto obj : objects) {
                obj->setCustomZLayer(s_zLayers[std::clamp(ivalue, 0, 9)]);
                obj->m_updateParents = true;
            }
            break;
        case 10:
            for (auto obj : objects) {
                obj->m_zOrder = ivalue;
                obj->m_updateParents = true;
            }
            break;
        case 11: for (auto obj : objects) obj->m_editorLayer = std::max(ivalue, 0); break;
        case 12: for (auto obj : objects) obj->m_editorLayer2 = std::max(ivalue, 0); break;
        case 13:
            if (ivalue < 1 || ivalue > 9999) return;
            for (auto obj : objects) {
                if (obj->addToGroup(ivalue) == 1) editor->m_editorLayer->addToGroup(obj, ivalue, false);
            }
            break;
        case 14:
            if (ivalue < 1 || ivalue > 9999) return;
            for (auto obj : objects) {
                obj->removeFromGroup(ivalue);
                editor->m_editorLayer->removeFromGroup(obj, ivalue);
            }
            break;
        case 15: for (auto obj : objects) obj->m_isDontFade = ivalue != 0; break;
        case 16: for (auto obj : objects) obj->m_isDontEnter = ivalue != 0; break;
        case 17: for (auto obj : objects) obj->m_hasNoGlow = ivalue != 0; break;
        case 18: for (auto obj : objects) obj->m_isNoTouch = ivalue != 0; break;
        case 19: for (auto obj : objects) obj->m_isHighDetail = ivalue != 0; break;
    }

    editor->updateObjectInfoLabel();
}

class $modify(VariablesGJBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);

        for (auto& [key, value] : GDH::Variables::locked) {
            double current;
            // only write when the game changed it, so things like mini don't get re-toggled every frame
            if (GDH::Variables::get(key.first, key.second, current) && current != value)
                GDH::Variables::set(key.first, key.second, value);
        }
    }
};