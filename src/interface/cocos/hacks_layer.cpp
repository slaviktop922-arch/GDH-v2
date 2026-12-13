#include "hacks_layer.hpp"
#include "eleonora_popup.hpp"
#include "../../core/config.hpp"
#include "../../core/gui.hpp"
#include "../../core/labels.hpp"

HacksLayer* HacksLayer::instance = nullptr;

HacksLayer::~HacksLayer() {
    if (instance == this) {
        instance = nullptr;
    }
}

bool HacksLayer::init() {
    if (!Popup::init(460.f, 260.f, "GDH_square.png"_spr))
        return false;

    auto& gui = GDH::Gui::get();
    auto& config = Config::get();

    m_index = config.get<int>("gui_mobile.index", 1);
    m_lastIndexScroll = config.get<int>("gui_mobile.lastIndexScroll", -1);

    auto& windows = gui.getWindows();

    // hide popup's close button
    m_closeBtn->setVisible(false);

    // creating own close button
    if (!config.get<bool>("ui.hide_close_btn", false)) {
        auto close_menu = CCMenu::create();
        close_menu->setID("close-btn"_spr);
        close_menu->setPosition({0.f, 0.f});
    
        auto closeBtn = CCSprite::create("GDH_closeBtn.png"_spr);
        closeBtn->setScale(0.6f);
    
        auto closeBtnClick = CCMenuItemExt::createSpriteExtra(closeBtn, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
    
        closeBtnClick->setAnchorPoint({0.f, 1.f});
    
        auto win = CCDirector::get();
        closeBtnClick->setPosition({win->getScreenLeft() + 3.f, win->getScreenTop() - 3.f});
    
        closeBtnClick->setOpacity(0);
        closeBtnClick->runAction(CCFadeTo::create(0.15f, 255));
    
        close_menu->addChild(closeBtnClick);
        addChild(close_menu);
    }

    auto version = geode::Label::create(geode::Mod::get()->getVersion().toVString(), "GoogleSans.fnt"_spr);
    version->setAnchorPoint({1.f, 0.f});
    version->setScale(0.5f);
    version->setPosition({CCDirector::get()->getScreenRight() - 6.f, 10.f});
    version->setOpacity(0);
    version->runAction(CCFadeTo::create(0.15f, 175));
    addChild(version);
    
    auto logo = cocos2d::CCSprite::create("GDH_logo.png"_spr);
    logo->setAnchorPoint({1.f, 0.f});
    logo->setScale(0.3f);
    logo->setPosition({CCDirector::get()->getScreenRight() - 6.f - version->getScaledContentWidth(), 6.f});
    logo->setOpacity(0);
    logo->runAction(CCFadeTo::create(0.15f, 200));
    addChild(logo);

    auto panel = geode::NineSlice::create("GDH_roundBG.png"_spr);
    panel->setAnchorPoint({0, 0});
    panel->setColor({50, 50, 107});
    panel->setPosition({5.f, 5.f});
    panel->setContentSize({100.f, 250.f});
    m_mainLayer->addChild(panel);

    m_tabsScrollLayer = geode::ScrollLayer::create({200.f, 250.f});
    m_tabsScrollLayer->setPosition({5.f, 130.f});

    auto tabsMenu = CCMenu::create();
    tabsMenu->setAnchorPoint({0.f, 0.f});
    tabsMenu->setContentSize({96.f, 0.f});

    int i = 0;
    for (auto& win : windows) {
        auto winName = win.getName();
        if (winName == "Framerate" || winName == "Invisible")
            continue;

        auto button = ButtonSprite::create(winName.c_str(), 90, true, "GoogleSans.fnt"_spr, (i == m_index) ? "GDH_button_02.png"_spr : "GDH_button_01.png"_spr, 30.f, 0.7f);
        button->m_label->setColor((i == m_index) ? ccColor3B({33, 33, 78}) : ccColor3B({255, 255, 255}));
        button->setScale(0.8f);

        auto buttonClick = CCMenuItemExt::createSpriteExtra(button, [this, i](CCMenuItemSpriteExtra* sender) {
            switchTab(i);
        });
        m_buttonTabs.push_back(buttonClick);
        tabsMenu->addChild(buttonClick);

        auto tab = HacksTab::create();
        tab->setVisible(i == m_index);
        tab->setID(fmt::format("{}"_spr, winName));
        m_mainLayer->addChild(tab);
        
        for (auto& hack : win.getHacks()) {
            tab->addToggle(hack);          
        }

        if (win.avaibleCustomWindowCocos()) win.callCustomWindowCocos(tab);
        else tab->addPadding(2.5f);
        
        tab->m_scrollLayer->m_contentLayer->updateLayout();
        if (i == m_index && m_lastIndexScroll != -1)
            tab->m_scrollLayer->m_contentLayer->setPositionY(static_cast<float>(m_lastIndexScroll));
        else
            tab->m_scrollLayer->moveToTop();

        m_tabs.push_back(tab);

        i++;
    }

    tabsMenu->setLayout(
        geode::ColumnLayout::create()
            ->setGap(5.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(geode::AxisAlignment::End)
            ->setCrossAxisAlignment(geode::AxisAlignment::Center)
            ->setAutoGrowAxis(true)
    );
    tabsMenu->updateLayout();

    float contentHeight = std::max(240.f, tabsMenu->getContentHeight() + 10.f);
    m_tabsScrollLayer->m_contentLayer->setContentSize({96.f, contentHeight});
    tabsMenu->setPosition({107.f, 5.f});

    m_tabsScrollLayer->m_contentLayer->addChild(tabsMenu);
    m_tabsScrollLayer->moveToTop();
    m_mainLayer->addChild(m_tabsScrollLayer);

    m_tabsScrollbar = geode::Scrollbar::create(m_tabsScrollLayer, geode::Scrollbar::Style::Geode);
    m_tabsScrollbar->setAnchorPoint({0.5f, 0.5f});
    m_tabsScrollbar->setPosition({-6.f, m_tabsScrollLayer->getPositionY()});
    m_mainLayer->addChild(m_tabsScrollbar);

    m_contentScrollbar = geode::Scrollbar::create(m_tabs[m_index]->m_scrollLayer, geode::Scrollbar::Style::Geode);
    m_contentScrollbar->setAnchorPoint({0.5f, 0.5f});
    m_contentScrollbar->setPosition({467.f, 130.f});
    m_mainLayer->addChild(m_contentScrollbar);

    updateScrollbars();

    geode::queueInMainThread([&config] {
        if (!config.get<bool>("rest_in_peace", false)) {
            if (auto popup = EleonoraPopup::create()) {
                popup->show();
            }
            return;
        }

        if (config.get<bool>("ui.need_update", false) && config.get<bool>("ui.notify_updates", true)) {
            GDH::MaterialLayer(FLAlertLayer::create("A new update is available!", "Please open the Geode menu and download the latest GDH update to get new features and bug fixes", "OK"))->show();
            config.set<bool>("ui.need_update", false);
        }
    });

    return true;
}

void HacksLayer::updateScrollbars() {
    bool visible = Config::get().get<bool>("ui.show_scrollbars", true);
    if (m_tabsScrollbar) m_tabsScrollbar->setVisible(visible);
    if (m_contentScrollbar) m_contentScrollbar->setVisible(visible);
}

void HacksLayer::switchTab(int newIndex) {
    if (newIndex < 0 || newIndex >= m_tabs.size()) return;

    auto& config = Config::get();
    m_index = newIndex;
    config.set<int>("gui_mobile.index", m_index);

    for (size_t i = 0; i < m_tabs.size(); i++) {
        m_tabs[i]->setVisible(i == m_index);
    }

    if (m_contentScrollbar) {
        m_contentScrollbar->setTarget(m_tabs[m_index]->m_scrollLayer);
    }

    for (size_t i = 0; i < m_buttonTabs.size(); i++) {
        auto* button = m_buttonTabs[i];
        if (button) {
            auto* btnSprite = static_cast<ButtonSprite*>(button->getChildren()->objectAtIndex(0));
            if (btnSprite) {
                btnSprite->updateBGImage(i == m_index ? "GDH_button_02.png"_spr : "GDH_button_01.png"_spr);
                btnSprite->m_label->setColor((i == m_index) ? ccColor3B({33, 33, 78}) : ccColor3B({255, 255, 255}));
            }
        }
    }
}

HacksLayer* HacksLayer::create() {
    auto* ret = new HacksLayer();
    if (ret->init()) { ret->autorelease(); return ret; }
    delete ret;
    return nullptr;
}

HacksLayer* HacksLayer::get() {
    if (!instance) instance = create();
    return instance;
}

bool HacksLayer::isOpened() {
    return instance != nullptr;
}

void HacksLayer::onClose(CCObject* object) {
    auto& config = Config::get();
    config.set<int>("gui_mobile.lastIndexScroll", static_cast<int>(m_tabs[m_index]->m_scrollLayer->m_contentLayer->getPositionY()));
    config.save(getFileDataPath());
    GDH::Labels::Manager::get().save();

    Popup::onClose(object);
    if (instance == this) {
        instance = nullptr;
    }
}