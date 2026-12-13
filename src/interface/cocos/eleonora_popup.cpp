#include "eleonora_popup.hpp"
#include "../../core/config.hpp"

using namespace geode::prelude;

EleonoraPopup* EleonoraPopup::create() {
    auto ret = new EleonoraPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool EleonoraPopup::init() {
    if (!geode::Popup::init(420.f, 270.f, "GDH_square.png"_spr)) return false;

    auto winSize = m_mainLayer->getContentSize();

    auto title = geode::Label::create("Eleonora (2021-2026)", "GoogleSans.fnt"_spr);
    title->setPosition({winSize.width / 2.f, winSize.height - 18.f});
    title->setScale(0.65f);
    m_mainLayer->addChild(title);

    auto closeBtn = CCSprite::create("GDH_closeBtn.png"_spr);
    closeBtn->setScale(0.75f);
    this->setCloseButtonSpr(closeBtn);

    auto scroll = geode::ScrollLayer::create({380.f, 180.f});
    scroll->setPosition({winSize.width / 2.f, 143.f});
    scroll->m_peekLimitTop = 15.f;
    scroll->m_peekLimitBottom = 15.f;
    m_mainLayer->addChild(scroll);

    if (Config::get().get<bool>("ui.show_scrollbars", true)) {
        auto scrollbar = geode::Scrollbar::create(scroll, geode::Scrollbar::Style::Geode);
        scrollbar->setAnchorPoint({0.5f, 0.5f});
        scrollbar->setPosition({winSize.width - 8.f, scroll->getPositionY()});
        m_mainLayer->addChild(scrollbar);
    }

    auto content = CCMenu::create();
    content->setAnchorPoint({0.f, 0.f});
    content->setContentSize({380.f, 0.f});
    content->setLayout(
        geode::ColumnLayout::create()
            ->setAutoScale(false)
            ->setAxisReverse(true)
            ->setAutoGrowAxis(true)
            ->setGap(8.f)
    );

    if (auto image = CCSprite::create("eleonora.jpg"_spr)) {
        image->setScale(220.f / image->getContentSize().width);
        content->addChild(image);
    }

    auto text = geode::Label::create(
        "this is probably the most tragic moment that could happen in my life. "
        "i have a cat, my beloved pet for 5 years, she was always calm, caring, "
        "always purring next to me and just living her best life. "
        "for the past six months she's had digestive issues and threw up from time to time, "
        "but even after that she'd still stay close and purr next to me. "
        "this morning, following her usual schedule, i gave her the meds the vet prescribed "
        "for what she's been dealing with over the past half year. "
        "she was running around and happy. "
        "unfortunately, i wasn't with her during those first crucial minutes and i can't really tell "
        "what actually happened, whether she was just being goofy and hit her head on the floor "
        "like my family told me, or if she suddenly felt sick and fell through no fault of her own. "
        "it's really hard to process all of this considering how much positivity and love she gave me all this time.\n\n"
        "rest in peace Eleonora (2021-2026)",
        "GoogleSans.fnt"_spr
    );
    text->setScale(0.36f);
    text->setMaxWidth(1000.f);
    text->setAlignment(geode::Label::Alignment::Center);
    text->setLineSpacing(6.f);
    content->addChild(text);

    content->updateLayout();

    float contentHeight = content->getContentHeight() + 10.f;
    scroll->m_contentLayer->setContentSize({380.f, contentHeight});
    content->setPosition({0.f, 5.f});
    scroll->m_contentLayer->addChild(content);
    scroll->moveToTop();

    auto menu = CCMenu::create();
    menu->setPosition({0.f, 0.f});
    m_mainLayer->addChild(menu);

    auto buttonSprite = ButtonSprite::create("Rest in peace", 300, true, "GoogleSans.fnt"_spr, "GDH_button_01.png"_spr, 30.f, 0.7f);
    auto button = CCMenuItemExt::createSpriteExtra(buttonSprite, [this](CCMenuItemSpriteExtra*) {
        this->onClose(nullptr);
    });
    button->setPosition({winSize.width / 2.f, 24.f});
    menu->addChild(button);

    return true;
}

void EleonoraPopup::onClose(CCObject* sender) {
    auto& config = Config::get();
    config.set<bool>("rest_in_peace", true);

    geode::Popup::onClose(sender);
}
