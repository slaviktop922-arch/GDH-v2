#include "theme_editor.hpp"
#include "hacks_layer.hpp"
#include "overlay_button.hpp"
#include "ui.hpp"
#include "theme.hpp"
#include "../../core/config.hpp"
#include "../../core/gui.hpp"

using namespace geode::prelude;

ThemeEditorPopup* ThemeEditorPopup::create() {
    auto ret = new ThemeEditorPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ThemeEditorPopup::init() {
    if (!geode::Popup::init(340.f, 240.f)) return false;
    GDH::UI::drawWindowBg(m_bgSprite);

    auto winSize = m_mainLayer->getContentSize();
    auto& theme = GDH::Theme::get();

    auto title = GDH::UI::label("Theme Editor");
    title->setPosition({winSize.width / 2.f, winSize.height - 18.f});
    title->setScale(0.6f);
    m_mainLayer->addChild(title);

    auto closeBtn = GDH::UI::iconButton("GDH_closeBtn.png"_spr, "GDH_closeGlyph.png"_spr);
    closeBtn->setScale(0.75f);
    this->setCloseButtonSpr(closeBtn);

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    std::pair<const char*, ccColor3B*> colors[] = {
        {"Background", &theme.background},
        {"Panel", &theme.panel},
        {"Frame", &theme.frame},
        {"Accent", &theme.accent},
        {"Accent Text", &theme.accentText},
        {"Text", &theme.text}
    };

    float y = winSize.height - 50.f;
    for (auto& [name, color] : colors) {
        auto swatch = ColorChannelSprite::create();
        swatch->setScale(0.6f);
        swatch->setColor(*color);
        m_swatches.push_back({swatch, color});

        auto swatchBtn = CCMenuItemExt::createSpriteExtra(swatch, [this, color](CCMenuItemSpriteExtra*) {
            auto picker = geode::ColorPickPopup::create(*color);
            picker->setCallback([self = geode::WeakRef(this), color](ccColor4B const& picked) {
                *color = geode::cocos::to3B(picked);
                GDH::Theme::get().save();

                if (auto popup = self.lock()) {
                    popup->m_changed = true;
                    popup->refresh();
                }
            });
            picker->show();
        });
        swatchBtn->setPosition({35.f, y});
        menu->addChild(swatchBtn);

        auto label = GDH::UI::label(name);
        label->setAnchorPoint({0.f, 0.5f});
        label->setScale(0.5f);
        label->setPosition({55.f, y});
        m_mainLayer->addChild(label);

        y -= 27.f;
    }

    auto importBtn = CCMenuItemExt::createSpriteExtra(RoundButton::create("Import", 60, 25.f, 0.5f), [this](CCMenuItemSpriteExtra*) {
        geode::async::spawn(
            geode::utils::file::pick(
                geode::utils::file::PickMode::OpenFile,
                geode::utils::file::FilePickOptions{
                    .filters = { { "JSON Theme File", { "*.json" } } }
                }
            ),
            [self = geode::WeakRef(this)](geode::utils::file::PickResult res) {
                if (!res) return;
                auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                if (!pathOpt) return;

                auto selectedPath = *pathOpt;
                if (selectedPath.extension() != "json") {
                    GDH::MaterialLayer(FLAlertLayer::create("Import", "Invalid file format. Only .json files are allowed", "OK"))->show();
                    return;
                }

                if (asp::fs::copy(selectedPath, getThemeDataPath()).isErr()) {
                    GDH::MaterialLayer(FLAlertLayer::create("Import", "Failed to copy theme file", "OK"))->show();
                    return;
                }

                GDH::Theme::get().load();
                if (auto popup = self.lock()) {
                    popup->m_changed = true;
                    popup->refresh();
                }
            }
        );
    });
    importBtn->setPosition({winSize.width / 2.f - 85.f, 22.f});
    menu->addChild(importBtn);

    auto exportBtn = CCMenuItemExt::createSpriteExtra(RoundButton::create("Export", 60, 25.f, 0.5f), [](CCMenuItemSpriteExtra*) {
        if (!asp::fs::exists(getThemeDataPath())) {
            GDH::Theme::get().save();
        }

        geode::async::spawn(
            geode::utils::file::pick(
                geode::utils::file::PickMode::SaveFile,
                geode::utils::file::FilePickOptions{
                    .defaultPath = getThemeDataPath(),
                    .filters = { { "JSON Theme File", { "*.json" } } }
                }
            ),
            [](geode::utils::file::PickResult res) {
                if (!res) return;
                auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                if (!pathOpt) return;

                if (asp::fs::copy(getThemeDataPath(), *pathOpt).isErr()) {
                    GDH::MaterialLayer(FLAlertLayer::create("Export", "Failed to export theme file", "OK"))->show();
                    return;
                }

                GDH::MaterialLayer(FLAlertLayer::create("Export", "Theme exported successfully!", "OK"))->show();
            }
        );
    });
    exportBtn->setPosition({winSize.width / 2.f, 22.f});
    menu->addChild(exportBtn);

    auto resetBtn = CCMenuItemExt::createSpriteExtra(RoundButton::create("Reset", 60, 25.f, 0.5f), [this](CCMenuItemSpriteExtra*) {
        GDH::Theme::get() = GDH::Theme();
        GDH::Theme::get().save();
        m_changed = true;
        refresh();
    });
    resetBtn->setPosition({winSize.width / 2.f + 85.f, 22.f});
    menu->addChild(resetBtn);

    refresh();
    return true;
}

void ThemeEditorPopup::refresh() {
    for (auto& [swatch, color] : m_swatches) {
        swatch->setColor(*color);
    }

    auto& theme = GDH::Theme::get();
    CCSize size = {150.f, 150.f};

    if (m_preview) m_preview->removeFromParent();
    m_preview = GDH::UI::windowRect(size);
    m_preview->setPosition({m_mainLayer->getContentWidth() - size.width / 2.f - 20.f, 128.f});
    m_mainLayer->addChild(m_preview);

    auto panel = GDH::UI::rect(theme.panel, {52.f, size.height - 12.f});
    panel->setAnchorPoint({0.f, 0.f});
    panel->setPosition({6.f, 6.f});
    m_preview->addChild(panel);

    auto activeTab = RoundButton::create("Core", 30, 20.f, 0.45f, true);
    activeTab->setPosition({32.f, size.height - 22.f});
    m_preview->addChild(activeTab);

    auto tab = RoundButton::create("Level", 30, 20.f, 0.45f);
    tab->setPosition({32.f, size.height - 46.f});
    m_preview->addChild(tab);

    auto toggleOn = GDH::UI::toggler(0.6f, [](CCMenuItemToggler*) {});
    toggleOn->toggle(true);
    toggleOn->setPosition({82.f, size.height - 22.f});
    m_preview->addChild(toggleOn);

    auto toggleOff = GDH::UI::toggler(0.6f, [](CCMenuItemToggler*) {});
    toggleOff->setPosition({82.f, size.height - 46.f});
    m_preview->addChild(toggleOff);

    auto onLabel = GDH::UI::label("Noclip");
    onLabel->setAnchorPoint({0.f, 0.5f});
    onLabel->setScale(0.4f);
    onLabel->setPosition({99.f, size.height - 22.f});
    m_preview->addChild(onLabel);

    auto offLabel = GDH::UI::label("Speedhack");
    offLabel->setAnchorPoint({0.f, 0.5f});
    offLabel->setScale(0.4f);
    offLabel->setPosition({99.f, size.height - 46.f});
    m_preview->addChild(offLabel);

    auto valueBox = GDH::UI::rect(theme.frame, {40.f, 18.f});
    valueBox->setPosition({86.f, size.height - 72.f});
    m_preview->addChild(valueBox);

    auto value = GDH::UI::label("1.00");
    value->setScale(0.35f);
    value->setPosition(valueBox->getPosition());
    m_preview->addChild(value);

    auto button = RoundButton::create("Button", 60, 22.f, 0.45f);
    button->setPosition({104.f, 30.f});
    m_preview->addChild(button);
}

void ThemeEditorPopup::onClose(CCObject* sender) {
    geode::Popup::onClose(sender);
    if (!m_changed) return;

#ifdef GEODE_IS_MOBILE
    refreshOverlayShortcutButtons();
#else
    if (OverlayButton::instance) OverlayButton::instance->applyTheme();
#endif
    if (!HacksLayer::isOpened()) return;

    HacksLayer::get()->onClose(nullptr);
    geode::queueInMainThread([] {
        HacksLayer::get()->show();
    });
}
