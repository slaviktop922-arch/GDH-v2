#pragma once
#include <Geode/Geode.hpp>
#include <chrono>

class DragValue : public cocos2d::CCMenu {
public:
    static DragValue* create(float width, float value, float min, float max, float step, bool isInt, geode::Function<void(float)> callback);
    void setValue(float value);
    float getValue() const { return m_value; }

private:
    float m_value = 0.f, m_min = 0.f, m_max = 0.f, m_step = 0.01f;
    float m_startX = 0.f, m_dragStartValue = 0.f, m_dragSpeed = 1.f;
    bool m_isInt = false;
    bool m_dragging = false;
    bool m_hasCenterTap = false;
    std::chrono::steady_clock::time_point m_lastCenterTap;
    geode::Function<void(float)> m_callback;
    geode::Label* m_label = nullptr;
    geode::Label* m_left = nullptr;
    geode::Label* m_right = nullptr;
    geode::TextInput* m_input = nullptr;
    geode::NineSlice* m_bg = nullptr;

    bool init(float width, float value, float min, float max, float step, bool isInt, geode::Function<void(float)> callback);
    void setValueInternal(float value, float quantum);
    std::string valueText() const;
    float computeDragSpeed() const;
    void stepValue(float delta);
    void finishTouch(cocos2d::CCTouch* touch, bool applyTap);
    void showInput();
    void hideInput(bool apply);

    bool ccTouchBegan(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchMoved(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchEnded(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
    void ccTouchCancelled(cocos2d::CCTouch* touch, cocos2d::CCEvent* event) override;
};
