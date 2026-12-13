#pragma once
#include <Geode/Geode.hpp>

class EleonoraPopup : public geode::Popup {
protected:
    bool init() override;

public:
    static EleonoraPopup* create();

    void onClose(CCObject* sender) override;
};
