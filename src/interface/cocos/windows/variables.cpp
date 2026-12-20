#include <Geode/Geode.hpp>
#include "../hacks_tab.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/variables.hpp"

using namespace geode::prelude;

static int s_typeIndex = 0;
static int s_itemIndex[3] = {};
static float s_actionValue = 0.f;

void refreshVariablesTab(HacksTab* tab);

static CCMenu* createSelectorRow(const std::string& text, geode::Function<void()> onLeft, geode::Function<void()> onRight) {
    auto row = CCMenu::create();
    row->setContentSize({340.f, 32.f});
    row->setLayout(RowLayout::create()->setAxisAlignment(AxisAlignment::Center)->setCrossAxisAlignment(AxisAlignment::Center)->setGap(8.f));

    auto leftArrow = CCSprite::create("GDH_arrow.png"_spr);
    leftArrow->setScale(0.6f);
    row->addChild(CCMenuItemExt::createSpriteExtra(leftArrow, [onLeft = std::move(onLeft)](auto) mutable { onLeft(); }));

    auto labelContainer = CCNode::create();
    labelContainer->setContentSize({140.f, 20.f});

    auto label = geode::Label::create(text, "GoogleSans.fnt"_spr);
    label->setScale(0.6f);
    label->setAlignment(geode::Label::Alignment::Center);
    label->setPosition({70.f, 10.f});
    labelContainer->addChild(label);
    row->addChild(labelContainer);

    auto rightArrow = CCSprite::create("GDH_arrow.png"_spr);
    rightArrow->setScale(0.6f);
    rightArrow->setFlipX(true);
    row->addChild(CCMenuItemExt::createSpriteExtra(rightArrow, [onRight = std::move(onRight)](auto) mutable { onRight(); }));

    row->updateLayout();
    return row;
}

void refreshVariablesTab(HacksTab* tab) {
    if (!tab || !tab->m_scrollLayer || !tab->m_scrollLayer->m_contentLayer) return;
    using Type = GDH::Variables::Type;

    auto content = tab->m_scrollLayer->m_contentLayer;
    content->removeAllChildren();

    content->setLayout(
        ColumnLayout::create()
            ->setAutoScale(false)
            ->setAxisReverse(true)
            ->setAutoGrowAxis(true)
            ->setGap(6.f)
    );

    auto& locked = GDH::Variables::locked;
    const auto& types = GDH::Variables::categories;
    const auto& items = GDH::Variables::getItems(s_typeIndex);
    const int type = s_typeIndex;
    const int index = s_itemIndex[type];
    const auto& item = items[index];
    const int typeCount = static_cast<int>(types.size());
    const int itemCount = static_cast<int>(items.size());

    auto addToggleRow = [tab, content](const std::string& text, bool on, geode::Function<void(bool)> callback) {
        auto row = CCMenu::create();
        row->setContentSize({340.f, 30.f});

        auto toggle = CCMenuItemExt::createTogglerWithFilename("GDH_togglerOn.png"_spr, "GDH_togglerOff.png"_spr, 0.8f, [callback = std::move(callback)](CCMenuItemToggler* sender) mutable {
            callback(!sender->isOn());
        });
        toggle->setPosition({135.f, 15.f});
        toggle->toggle(on);
        row->addChild(toggle);
        row->addChild(tab->AddTextToToggle(text.c_str(), toggle));

        content->addChild(row);
    };

    auto addDrag = [content](float value, bool isInt, geode::Function<void(float)> callback) {
        auto row = CCMenu::create();
        row->setContentSize({340.f, 30.f});

        auto drag = DragValue::create(160.f, value, -1000000.f, 1000000.f, isInt ? 1.f : 0.01f, isInt, std::move(callback));
        drag->setPosition({170.f, 15.f});
        row->addChild(drag);

        content->addChild(row);
    };

    auto buttonsMenu = CCMenu::create();
    buttonsMenu->setContentSize({340.f, 25.f});

    auto addButton = [buttonsMenu](const char* text, float x, geode::Function<void()> callback) {
        auto sprite = ButtonSprite::create(text, 80, true, "GoogleSans.fnt"_spr, "GDH_button_01.png"_spr, 26.f, 0.55f);
        auto button = CCMenuItemExt::createSpriteExtra(sprite, [callback = std::move(callback)](auto) mutable { callback(); });
        button->setPosition({x, 12.5f});
        buttonsMenu->addChild(button);
    };

    content->addChild(createSelectorRow(types[type],
        [tab, typeCount] {
            s_typeIndex = (s_typeIndex + typeCount - 1) % typeCount;
            refreshVariablesTab(tab);
        },
        [tab, typeCount] {
            s_typeIndex = (s_typeIndex + 1) % typeCount;
            refreshVariablesTab(tab);
        }
    ));

    std::string itemName = item.name;
    if (locked.contains({type, index})) itemName += " (locked)";

    content->addChild(createSelectorRow(itemName,
        [tab, type, itemCount] {
            s_itemIndex[type] = (s_itemIndex[type] + itemCount - 1) % itemCount;
            refreshVariablesTab(tab);
        },
        [tab, type, itemCount] {
            s_itemIndex[type] = (s_itemIndex[type] + 1) % itemCount;
            refreshVariablesTab(tab);
        }
    ));

    auto statusLabel = geode::Label::create(GDH::Variables::getStatus(type), "GoogleSans.fnt"_spr);
    statusLabel->setScale(0.45f);
    statusLabel->setColor({170, 170, 220});
    content->addChild(statusLabel);

    if (type == 0) {
        addToggleRow("Player 2", GDH::Variables::player2, [tab](bool on) {
            GDH::Variables::player2 = on;
            refreshVariablesTab(tab);
        });
    }

    tab->addSeparator();

    double value = 0;
    bool available = GDH::Variables::get(type, index, value);

    auto apply = [tab, type, index](double newValue) {
        GDH::Variables::set(type, index, newValue);
        if (GDH::Variables::locked.contains({type, index})) GDH::Variables::locked[{type, index}] = newValue;
        refreshVariablesTab(tab);
    };

    if (available) {
        switch (item.type) {
            case Type::Float:
            case Type::Int:
                addDrag(value, item.type == Type::Int, [apply](float newValue) { apply(newValue); });
                addButton("Refresh", 170.f, [tab] { refreshVariablesTab(tab); });
                content->addChild(buttonsMenu);
                break;
            case Type::Bool:
                addToggleRow(item.name, value != 0, [apply](bool on) { apply(on); });
                break;
            case Type::Combo: {
                int count = static_cast<int>(item.choices.size());
                int current = std::clamp(static_cast<int>(value), 0, count - 1);
                content->addChild(createSelectorRow(item.choices[current],
                    [apply, current, count] { apply((current + count - 1) % count); },
                    [apply, current, count] { apply((current + 1) % count); }
                ));
                break;
            }
            case Type::ReadOnly: {
                auto text = value == std::floor(value) ? std::to_string(static_cast<long long>(value)) : fmt::format("{:.3f}", value);
                auto valueLabel = geode::Label::create(text, "GoogleSans.fnt"_spr);
                valueLabel->setScale(0.6f);
                content->addChild(valueLabel);

                addButton("Refresh", 170.f, [tab] { refreshVariablesTab(tab); });
                content->addChild(buttonsMenu);
                break;
            }
            case Type::Action:
                addDrag(s_actionValue, false, [](float newValue) { s_actionValue = newValue; });
                addButton("Apply", 170.f, [apply] { apply(s_actionValue); });
                content->addChild(buttonsMenu);
                break;
        }
    }

    if (type != 2 && item.type != Type::ReadOnly && item.type != Type::Action) {
        bool isLocked = locked.contains({type, index});
        // still shown when unavailable so a locked value can be released
        if (available || isLocked) {
            addToggleRow("Lock", isLocked, [tab, type, index, value](bool on) {
                if (on) GDH::Variables::locked[{type, index}] = value;
                else GDH::Variables::locked.erase({type, index});
                refreshVariablesTab(tab);
            });
        }
    }

    content->updateLayout();
    tab->m_scrollLayer->updateLayout();
    tab->m_scrollLayer->moveToTop();
}

$execute {
    auto& gui = GDH::Gui::get();
    auto& window = gui.getWindow("Variables");

    window.setCustomWindowCocos([](cocos2d::CCNode* node) {
        auto tab = static_cast<HacksTab*>(node);
        refreshVariablesTab(tab);
    });
}