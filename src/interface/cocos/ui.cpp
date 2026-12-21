#include "ui.hpp"
#include "theme.hpp"

using namespace geode::prelude;
using GDH::Theme;

static CCNodeRGBA* createLayers(CCSize size) {
    auto node = CCNodeRGBA::create();
    node->setCascadeColorEnabled(true);
    node->setCascadeOpacityEnabled(true);
    node->setAnchorPoint({0.5f, 0.5f});
    node->setContentSize(size);
    return node;
}

static NineSlice* createSlice(const char* file, ccColor3B color, CCSize size) {
    auto slice = NineSlice::create(file);
    slice->setColor(color);
    slice->setAnchorPoint({0.5f, 0.5f});
    slice->setContentSize(size);
    return slice;
}

static CCNodeRGBA* createOutlined(const char* fillFile, const char* borderFile, ccColor3B fill, ccColor3B border, CCSize size) {
    auto node = createLayers(size);

    auto fillLayer = createSlice(fillFile, fill, size);
    fillLayer->setPosition(size / 2.f);
    node->addChild(fillLayer);

    auto borderLayer = createSlice(borderFile, border, size);
    borderLayer->setPosition(size / 2.f);
    node->addChild(borderLayer);

    return node;
}

CCSprite* GDH::UI::icon(const char* file, ccColor3B color) {
    auto sprite = CCSprite::create(file);
    sprite->setColor(color);
    return sprite;
}

CCSprite* GDH::UI::iconButton(const char* container, const char* glyph) {
    auto& theme = Theme::get();

    auto sprite = icon(container, theme.frame);
    sprite->setCascadeOpacityEnabled(true);

    auto glyphSprite = icon(glyph, theme.accent);
    glyphSprite->setPosition(sprite->getContentSize() / 2.f);
    sprite->addChild(glyphSprite);

    return sprite;
}

NineSlice* GDH::UI::rect(ccColor3B color, CCSize size) {
    return createSlice("GDH_roundBG.png"_spr, color, size);
}

CCNodeRGBA* GDH::UI::outlinedRect(ccColor3B fill, ccColor3B border, CCSize size) {
    return createOutlined("GDH_roundBG.png"_spr, "GDH_roundStroke.png"_spr, fill, border, size);
}

CCNodeRGBA* GDH::UI::windowRect(CCSize size) {
    auto& theme = Theme::get();
    return createOutlined("GDH_square.png"_spr, "GDH_squareStroke.png"_spr, theme.background, theme.accent, size);
}

geode::Label* GDH::UI::label(std::string const& text) {
    auto label = geode::Label::create(text, "GoogleSans.fnt"_spr);
    label->setColor(Theme::get().text);
    return label;
}

static CCSprite* createToggleSprite(bool on) {
    auto& theme = Theme::get();

    auto track = GDH::UI::icon("GDH_togglerTrack.png"_spr, on ? theme.accent : theme.frame);
    track->setCascadeOpacityEnabled(true);

    auto size = track->getContentSize();
    auto knob = GDH::UI::icon("GDH_togglerKnob.png"_spr, on ? theme.accentText : theme.text);
    float margin = (size.height - knob->getContentHeight()) / 2.f;
    float knobX = on ? size.width - margin - knob->getContentWidth() / 2.f : margin + knob->getContentWidth() / 2.f;
    knob->setPosition({knobX, size.height / 2.f});
    track->addChild(knob);

    return track;
}

CCMenuItemToggler* GDH::UI::toggler(float scale, geode::Function<void(CCMenuItemToggler*)> callback) {
    auto onSprite = createToggleSprite(true);
    onSprite->setScale(scale);

    auto offSprite = createToggleSprite(false);
    offSprite->setScale(scale);

    auto toggle = CCMenuItemExt::createToggler(onSprite, offSprite, std::move(callback));
    toggle->setCascadeOpacityEnabled(true);
    toggle->m_onButton->setCascadeOpacityEnabled(true);
    toggle->m_offButton->setCascadeOpacityEnabled(true);
    return toggle;
}

static void replaceBackground(CCNode* oldBg, CCNode* newBg) {
    newBg->setAnchorPoint(oldBg->getAnchorPoint());
    newBg->setPosition(oldBg->getPosition());
    oldBg->getParent()->addChild(newBg, oldBg->getZOrder() - 1);
    oldBg->setVisible(false);
}

void GDH::UI::drawWindowBg(CCNode* oldBg) {
    if (!oldBg || !oldBg->getParent()) return;
    replaceBackground(oldBg, windowRect(oldBg->getScaledContentSize()));
}

void GDH::UI::drawButtonBg(ButtonSprite* button) {
    if (!button || !button->m_BGSprite) return;

    auto& theme = Theme::get();
    replaceBackground(button->m_BGSprite, outlinedRect(theme.frame, theme.accent, button->m_BGSprite->getScaledContentSize()));
    button->m_label->setColor(theme.text);
}

void GDH::UI::drawInputBg(geode::TextInput* input) {
    if (!input) return;
    input->hideBG();

    auto bg = rect(Theme::get().frame, input->getContentSize());
    bg->setPosition(input->getContentSize() / 2.f);
    input->addChild(bg, -1);
}

RoundButton* RoundButton::create(std::string const& text, float width, float height, float textScale, bool active) {
    auto ret = new RoundButton();
    if (ret->init(text, width, height, textScale, active)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool RoundButton::init(std::string const& text, float width, float height, float textScale, bool active) {
    if (!CCNodeRGBA::init()) return false;

    setCascadeColorEnabled(true);
    setCascadeOpacityEnabled(true);
    setAnchorPoint({0.5f, 0.5f});
    setContentSize({width + 16.f, height}); // + 16.f - button padding

    m_label = GDH::UI::label(text);
    m_label->setScale(textScale);
    if (m_label->getScaledContentWidth() > width) {
        m_label->setScale(textScale * width / m_label->getScaledContentWidth());
    }
    m_label->setPosition(getContentSize() / 2.f);
    addChild(m_label, 1);

    setActive(active);
    return true;
}

void RoundButton::setActive(bool active) {
    auto& theme = Theme::get();

    if (m_bg) m_bg->removeFromParent();
    if (active) m_bg = GDH::UI::rect(theme.accent, getContentSize());
    else m_bg = GDH::UI::outlinedRect(theme.frame, theme.accent, getContentSize());
    m_bg->setPosition(getContentSize() / 2.f);
    addChild(m_bg);

    m_label->setColor(active ? theme.accentText : theme.text);
}
