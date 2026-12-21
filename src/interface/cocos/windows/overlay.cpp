#ifdef GEODE_IS_MOBILE
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "../hacks_tab.hpp"
#include "../overlay_button.hpp"
#include "../ui.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/config.hpp"
#include "../theme.hpp"

using namespace geode::prelude;

class HackShortcutButton : public CCMenu {
    std::string m_id;
    CCNodeRGBA* m_bgOn = nullptr;
    CCNodeRGBA* m_bgOff = nullptr;
    geode::Label* m_label = nullptr;

    CCPoint m_target;
    CCPoint m_touchStart;
    CCPoint m_touchOffset;
    float m_scale = 1.f;
    float m_opacity = 0.8f;
    bool m_moved = false;
    bool m_active = false;

    bool init(GDH::Hack& hack, int index) {
        if (!CCMenu::init()) return false;

        auto& config = Config::get();
        m_id = hack.getID();
        m_scale = std::clamp(config.get<float>("overlay_buttons::scale", 1.f), 0.1f, 4.f);
        m_opacity = std::clamp(config.get<float>("overlay_buttons::opacity", 0.8f), 0.f, 1.f);

        setContentSize({70.f, 26.f});
        ignoreAnchorPointForPosition(false);
        setAnchorPoint({0.5f, 0.5f});

        auto& theme = GDH::Theme::get();
        m_bgOff = GDH::UI::outlinedRect(theme.frame, theme.accent, getContentSize());
        m_bgOff->setAnchorPoint({0.f, 0.f});
        addChild(m_bgOff);

        m_bgOn = GDH::UI::rect(theme.accent, getContentSize());
        m_bgOn->setAnchorPoint({0.f, 0.f});
        addChild(m_bgOn);

        m_label = GDH::UI::label(hack.getName());
        m_label->setPosition({getContentWidth() / 2.f, getContentHeight() / 2.f});
        m_label->setScale(0.5f);
        float maxWidth = getContentWidth() - 10.f;
        if (m_label->getScaledContentWidth() > maxWidth)
            m_label->setScale(m_label->getScale() * maxWidth / m_label->getScaledContentWidth());
        addChild(m_label);

        float x = config.get<float>(fmt::format("overlay_buttons::{}::x", m_id), -1.f);
        float y = config.get<float>(fmt::format("overlay_buttons::{}::y", m_id), -1.f);
        if (x < 0.f || y < 0.f) {
            auto winSize = CCDirector::get()->getWinSize();
            x = winSize.width - getContentWidth() * m_scale / 2.f - 10.f;
            y = winSize.height - 60.f - index * (getContentHeight() * m_scale + 6.f);
        }
        m_target = clampToScreen({x, y});
        setPosition(m_target);
        setScale(m_scale);
        setCascadeOpacityEnabled(true);
        setOpacity(static_cast<GLubyte>(m_opacity * 255.f));

        m_active = hack.getEnabled();
        updateStyle();
        setVisible(!config.get<bool>("overlay_buttons::only_level", true) || GJBaseGameLayer::get());
        setZOrder(999);
        scheduleUpdate();
        return true;
    }

    CCPoint clampToScreen(CCPoint pos) const {
        auto winSize = CCDirector::get()->getWinSize();
        float halfW = getContentWidth() * m_scale / 2.f;
        float halfH = getContentHeight() * m_scale / 2.f;
        return {
            std::clamp(pos.x, halfW, std::max(halfW, winSize.width - halfW)),
            std::clamp(pos.y, halfH, std::max(halfH, winSize.height - halfH))
        };
    }

    void updateStyle() {
        m_bgOn->setVisible(m_active);
        m_bgOff->setVisible(!m_active);
        m_label->setColor(m_active ? GDH::Theme::get().accentText : GDH::Theme::get().text);
    }

    void finishTouch() {
        stopAllActions();
        runAction(CCEaseBackOut::create(CCScaleTo::create(0.25f, m_scale)));
        runAction(CCSequence::create(
            CCDelayTime::create(0.8f),
            CCFadeTo::create(0.3f, static_cast<GLubyte>(m_opacity * 255.f)),
            nullptr
        ));
    }

    void savePosition() {
        Config::get().set<float>(fmt::format("overlay_buttons::{}::x", m_id), m_target.x);
        Config::get().set<float>(fmt::format("overlay_buttons::{}::y", m_id), m_target.y);
    }

    void update(float dt) override {
        auto& config = Config::get();
        bool visible = !config.get<bool>("overlay_buttons::only_level", true) || GJBaseGameLayer::get();
        setVisible(visible);
        if (!visible) return;

        bool active = config.get<bool>(m_id, false);
        if (active != m_active) {
            m_active = active;
            updateStyle();
        }

        m_target = clampToScreen(m_target);
        CCPoint pos = getPosition();
        if (ccpDistance(pos, m_target) < 0.5f) {
            setPosition(m_target);
            return;
        }
        setPosition(ccpLerp(pos, m_target, std::min(1.f, 12.f * dt)));
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -999, true);
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (!isVisible()) return false;
        if (!boundingBox().containsPoint(getParent()->convertToNodeSpace(touch->getLocation()))) return false;

        m_moved = false;
        m_touchStart = getParent()->convertToNodeSpace(touch->getLocation());
        m_touchOffset = m_target - m_touchStart;

        stopAllActions();
        runAction(CCScaleTo::create(0.08f, m_scale * 0.85f));
        runAction(CCFadeTo::create(0.08f, 255));
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        CCPoint pos = getParent()->convertToNodeSpace(touch->getLocation());
        if (!m_moved) {
            if (ccpDistance(pos, m_touchStart) < 6.f) return;
            m_moved = true;
        }
        m_target = clampToScreen(pos + m_touchOffset);
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        finishTouch();

        if (m_moved) {
            savePosition();
        } else if (auto hack = GDH::Gui::get().findHackByIDGlobal(m_id)) {
            hack->toggle();
        }
        m_moved = false;
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        finishTouch();
        if (m_moved) savePosition();
        m_moved = false;
    }

public:
    static HackShortcutButton* create(GDH::Hack& hack, int index) {
        auto ret = new HackShortcutButton();
        if (ret->init(hack, index)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void applyConfig(float scale, float opacity) {
        scale = std::clamp(scale, 0.1f, 4.f);
        opacity = std::clamp(opacity, 0.f, 1.f);

        bool resized = scale != m_scale;
        if (resized) {
            m_scale = scale;
            stopAllActions();
            setScale(m_scale);
        }
        if (opacity != m_opacity || resized) {
            m_opacity = opacity;
            setOpacity(static_cast<GLubyte>(m_opacity * 255.f));
        }
        m_target = clampToScreen(m_target);
    }
};

void refreshOverlayShortcutButtons() {
    if (OverlayButton::instance) OverlayButton::instance->applyTheme();

    auto overlay = OverlayManager::get();
    if (!overlay) return;

    overlay->removeChildByID("shortcut-buttons"_spr);

    auto container = CCNode::create();
    container->setID("shortcut-buttons"_spr);
    overlay->addChild(container, 999);

    auto& config = Config::get();
    int index = 0;
    for (auto& window : GDH::Gui::get().getWindows()) {
        auto const& name = window.getName();
        if (name == "Invisible" || name == "Framerate") continue;

        for (auto& hack : window.getHacks()) {
            if (!config.get<bool>("overlay_buttons::" + hack.getID(), false)) continue;
            if (auto button = HackShortcutButton::create(hack, index++)) {
                container->addChild(button);
            }
        }
    }
}

class $modify(ShortcutButtonsMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        refreshOverlayShortcutButtons();
        return true;
    }
};

$execute {
    auto& window = GDH::Gui::get().getWindow("Overlay");

    window.setCustomWindowCocos([](cocos2d::CCNode* node) {
        auto tab = static_cast<HacksTab*>(node);

        auto applySettings = [](float) {
            auto overlay = OverlayManager::get();
            if (!overlay) return;

            auto container = overlay->getChildByID("shortcut-buttons"_spr);
            if (!container) return;

            auto& config = Config::get();
            float scale = config.get<float>("overlay_buttons::scale", 1.f);
            float opacity = config.get<float>("overlay_buttons::opacity", 0.8f);

            auto children = container->getChildren();
            if (!children) return;
            for (unsigned int i = 0; i < children->count(); i++) {
                static_cast<HackShortcutButton*>(children->objectAtIndex(i))->applyConfig(scale, opacity);
            }
        };

        tab->addConfigFloatInput("Button Size", "overlay_buttons::scale", 1.f, 0.5f, 2.f, applySettings);
        tab->addConfigFloatInput("Opacity", "overlay_buttons::opacity", 0.8f, 0.2f, 1.f, applySettings);
        tab->addConfigToggle("Only In Level", "overlay_buttons::only_level", true);

        tab->addConfigButton("Reset Positions", [] {
            auto& config = Config::get();
            for (auto& window : GDH::Gui::get().getWindows()) {
                for (auto& hack : window.getHacks()) {
                    config.erase(fmt::format("overlay_buttons::{}::x", hack.getID()));
                    config.erase(fmt::format("overlay_buttons::{}::y", hack.getID()));
                }
            }
            refreshOverlayShortcutButtons();
        });

        tab->addSeparator();
        tab->addText("Hacks that get their own button on screen:", 0.45f);

        bool firstCategory = true;
        for (auto& window : GDH::Gui::get().getWindows()) {
            auto const& name = window.getName();
            if (window.getHacks().empty() || name == "Invisible" || name == "Framerate") continue;

            if (!firstCategory) tab->addSeparator();
            firstCategory = false;

            tab->addText(name, 0.55f);
            for (auto& hack : window.getHacks()) {
                tab->addConfigToggle(hack.getName(), "overlay_buttons::" + hack.getID(), false, [](bool) {
                    refreshOverlayShortcutButtons();
                });
            }
        }
    });
}
#endif
