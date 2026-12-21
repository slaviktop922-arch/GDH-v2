#include "drag_value.hpp"
#include "ui.hpp"
#include "theme.hpp"
#include <cmath>

using namespace geode::prelude;

static float niceCeil(float value, float minStep) {
    if (!(value > minStep)) return minStep;

    float exponent = std::floor(std::log10(value));
    float base = std::pow(10.f, exponent);
    float normalized = value / base;

    float factor = normalized <= 1.0001f ? 1.f : normalized <= 2.0001f ? 2.f : normalized <= 5.0001f ? 5.f : 10.f;
    float result = factor * base;
    if (!std::isfinite(result)) return std::max(minStep, value);
    return std::max(minStep, result);
}

DragValue* DragValue::create(float width, float value, float min, float max, float step, bool isInt, geode::Function<void(float)> callback) {
    auto ret = new DragValue();
    if (ret->init(width, value, min, max, step, isInt, std::move(callback))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

DragValue::~DragValue() {
    m_exiting = true;
    m_callbackPending = false;
    detachInput();
}

bool DragValue::init(float width, float value, float min, float max, float step, bool isInt, geode::Function<void(float)> callback) {
    if (!CCMenu::init()) return false;

    if (std::isnan(min)) min = 0.f;
    if (std::isnan(max)) max = 0.f;
    if (min > max) std::swap(min, max);
    if (!(step > 0.f) || !std::isfinite(step)) step = 0.01f;

    m_min = min;
    m_max = max;
    m_step = step;
    m_isInt = isInt;
    m_callback = std::move(callback);

    setContentSize({width, 22.f});
    ignoreAnchorPointForPosition(false);
    setAnchorPoint({0.5f, 0.5f});

    m_bg = GDH::UI::rect(GDH::Theme::get().frame, getContentSize());
    m_bg->setAnchorPoint({0.f, 0.f});
    addChild(m_bg);

    m_left = GDH::UI::label("<");
    m_left->setScale(0.45f);
    m_left->setOpacity(120);
    m_left->setPosition({7.f, 11.f});
    addChild(m_left);

    m_right = GDH::UI::label(">");
    m_right->setScale(0.45f);
    m_right->setOpacity(120);
    m_right->setPosition({width - 7.f, 11.f});
    addChild(m_right);

    m_label = GDH::UI::label("");
    m_label->setPosition({width / 2.f, 11.f});
    addChild(m_label);

    m_input = geode::TextInput::create(60.f, "", "GoogleSans.fnt"_spr);
    m_input->setScale(0.7f);
    m_input->setPosition({width / 2.f, 11.f});
    m_input->setCommonFilter(m_isInt
        ? (m_min < 0.f ? geode::CommonFilter::Int : geode::CommonFilter::Uint)
        : (m_min < 0.f ? geode::CommonFilter::Float : geode::CommonFilter::UFloat));
    m_input->setMaxCharCount(12);
    m_input->setNumericMode(true);
    m_input->hideBG();
    m_input->setVisible(false);
    m_input->setEnterCallback([this](std::string const&) {
        if (m_exiting || !m_input || !m_input->isVisible()) return;
        hideInput(true);
    });
    m_input->setFocusCallback([this](geode::TextInput::FocusState state) {
        if (m_exiting || !m_input) return;
        if (state == geode::TextInput::FocusState::Unfocused && m_input->isVisible()) {
            hideInput(true);
        }
    });
    addChild(m_input);

    setValue(value);
    return true;
}

std::string DragValue::valueText() const {
    if (m_isInt) {
        return fmt::format("{}", static_cast<long long>(std::llround(static_cast<double>(m_value))));
    }
    return fmt::format("{:.2f}", m_value);
}

void DragValue::setValue(float value) {
    setValueInternal(value, m_step);
}

void DragValue::setValueInternal(float value, float quantum) {
    float step = (m_step > 0.f && std::isfinite(m_step)) ? m_step : 0.01f;
    if (!(quantum > 0.f) || !std::isfinite(quantum)) quantum = step;

    if (std::isnan(value)) value = m_value;

    float result = value;
    if (m_isInt) {
        result = std::round(result);
    } else {
        float quantized = std::round(result / quantum) * quantum;
        if (std::isfinite(quantized)) {
            // kill floating point noise so the stored value matches the label
            float snapped = std::round(quantized / step) * step;
            result = std::isfinite(snapped) ? snapped : quantized;
        }
    }

    result = std::clamp(result, m_min, m_max);
    if (!std::isfinite(result)) {
        result = std::isfinite(m_value) ? std::clamp(m_value, m_min, m_max) : 0.f;
    }

    m_value = result;

    m_label->setText(valueText());
    m_label->setScale(0.5f);
    float maxWidth = getContentWidth() - 26.f;
    float textWidth = m_label->getScaledContentWidth();
    if (maxWidth > 0.f && textWidth > maxWidth) {
        m_label->setScale(0.5f * maxWidth / textWidth);
    }
}

float DragValue::computeDragSpeed() const {
    float span = m_max - m_min;
    float base = 0.f;

    if (std::isfinite(span) && span > 0.f && span <= 100000.f) {
        // spread the range over a comfortable full drag
        base = span / (m_isInt ? 2000.f : 1000.f);
    } else {
        // huge or endless range: scale with the current value so it stays controllable
        float magnitude = std::isfinite(m_value) ? std::abs(m_value) : 0.f;
        base = std::max(magnitude, m_step * 100.f) * 0.0025f;
    }

    if (!std::isfinite(base) || base <= 0.f) base = m_step;
    return niceCeil(base, m_step);
}

void DragValue::queueCallback() {
    if (m_exiting || !m_callback || m_callbackPending) return;
    m_callbackPending = true;

    geode::queueInMainThread([self = geode::Ref<DragValue>(this)]() mutable {
        if (!self->m_callbackPending) return;
        self->m_callbackPending = false;
        if (self->m_callback) {
            self->m_callback(self->m_value);
        }
    });
}

void DragValue::detachInput() {
    if (!m_input) return;
    m_input->setEnterCallback({});
    m_input->setFocusCallback({});
    if (m_input->isFocused()) m_input->unfocus();
}

void DragValue::onEnter() {
    m_exiting = false;
    CCMenu::onEnter();
}

void DragValue::onExit() {
    m_exiting = true;
    m_dragging = false;
    m_hasCenterTap = false;
    m_callbackPending = false;

    if (m_input && m_input->isVisible()) {
        m_input->setVisible(false);
        m_label->setVisible(true);
        m_left->setVisible(true);
        m_right->setVisible(true);
    }
    if (m_input && m_input->isFocused()) m_input->unfocus();

    CCMenu::onExit();
}

void DragValue::stepValue(float delta) {
    setValue(m_value + delta);
    queueCallback();
}

void DragValue::showInput() {
    if (!m_input || m_input->isVisible()) return;

    m_label->setVisible(false);
    m_left->setVisible(false);
    m_right->setVisible(false);

    m_input->setString(valueText());
    m_input->setSelection(0, -1);
    m_input->setVisible(true);
    m_input->focus();
}

void DragValue::hideInput(bool apply) {
    if (!m_input || !m_input->isVisible() || m_hidingInput) return;

    m_hidingInput = true;

    bool hasValue = false;
    float parsedValue = 0.f;
    if (apply) {
        auto parsed = geode::utils::numFromString<float>(m_input->getString());
        if (parsed && std::isfinite(parsed.unwrap())) {
            parsedValue = parsed.unwrap();
            hasValue = true;
        }
    }

    m_input->setVisible(false);
    m_label->setVisible(true);
    m_left->setVisible(true);
    m_right->setVisible(true);
    if (m_input->isFocused()) m_input->unfocus();

    m_hidingInput = false;

    if (hasValue) {
        setValue(parsedValue);
        queueCallback();
    }
}

bool DragValue::ccTouchBegan(CCTouch* touch, CCEvent*) {
    if (!isVisible() || !isEnabled()) return false;
    if (m_input->isVisible()) return false;
    for (auto node = getParent(); node; node = node->getParent()) {
        if (!node->isVisible()) return false;
    }

    auto pos = convertToNodeSpace(touch->getLocation());
    if (!CCRect(0.f, 0.f, getContentWidth(), getContentHeight()).containsPoint(pos)) return false;

    m_dragging = false;
    m_startX = pos.x;
    m_bg->setColor(GDH::Theme::lighter(GDH::Theme::get().frame));
    return true;
}

void DragValue::ccTouchMoved(CCTouch* touch, CCEvent*) {
    float dx = convertToNodeSpace(touch->getLocation()).x - m_startX;
    if (!m_dragging) {
        if (std::abs(dx) < 4.f) return;
        m_dragging = true;
        m_dragStartValue = m_value;
        m_dragSpeed = computeDragSpeed();
    }

    // small dead zone so the value doesn't jump when the drag starts
    float moved = std::copysign(std::max(0.f, std::abs(dx) - 4.f), dx);
    float raw = m_dragStartValue + moved * m_dragSpeed;
    float quantum = m_isInt ? m_step : (m_dragSpeed >= m_step * 4.f ? m_dragSpeed : m_step);
    setValueInternal(raw, quantum);
}

void DragValue::finishTouch(CCTouch* touch, bool applyTap) {
    m_bg->setColor(GDH::Theme::get().frame);

    bool dragged = m_dragging;
    m_dragging = false;
    if (dragged) {
        m_hasCenterTap = false;
        queueCallback();
        return;
    }
    if (!applyTap) return;

    float x = convertToNodeSpace(touch->getLocation()).x;
    if (x < 14.f) {
        m_hasCenterTap = false;
        stepValue(-m_step);
    } else if (x > getContentWidth() - 14.f) {
        m_hasCenterTap = false;
        stepValue(m_step);
    } else {
        auto now = std::chrono::steady_clock::now();
        if (m_hasCenterTap && now - m_lastCenterTap <= std::chrono::milliseconds(350)) {
            m_hasCenterTap = false;
            showInput();
        } else {
            m_hasCenterTap = true;
            m_lastCenterTap = now;
        }
    }
}

void DragValue::ccTouchEnded(CCTouch* touch, CCEvent*) {
    finishTouch(touch, true);
}

void DragValue::ccTouchCancelled(CCTouch* touch, CCEvent*) {
    finishTouch(touch, false);
}
