#include "hacks.hpp"
#include "config.hpp"
#include "keybinds.hpp"
#include "gui.hpp"

using namespace GDH;

void Hack::callHandler(bool state) {
    if (!m_handlerFunc) return;

    m_handlerFunc(state);

    geode::log::debug("{} - handler called", m_ID);
}

bool Hack::getEnabled() const {
    return Config::get().get<bool>(m_ID, false);
}

void Hack::setDisabled(bool value, bool state) { 
    if (value) setEnabled(state);
    m_disabled = value;
}

bool Hack::getDisabled() const {
    return m_disabled;
}

void Hack::setGameVariableID(const std::string& key) {
    this->m_gameVariable = key;
}

void Hack::setEarlyInit(bool value) {
    m_earlyInit = value;
}

bool Hack::getEarlyInit() const {
    return m_earlyInit;
}

void Hack::setEnabled(bool state) {
    if (getEnabled() == state) return;

    auto& config = Config::get();
    config.set(m_ID, state);
    enableHooks(state);

    if (!m_gameVariable.empty()) 
        GameManager::get()->setGameVariable(this->m_gameVariable.c_str(), state);

    callHandler(state);
    
    if (this->isCheating() && this->getName() != "Auto Safe Mode") {
        auto& activeCheats = Gui::get().getActiveCheats();
        if (state) {
            activeCheats.insert(m_name);
        } else {
            activeCheats.erase(m_name);
        }
    }
}

void Hack::enable() {
    setEnabled(true);
}

void Hack::disable() {
    setEnabled(false);
}

void Hack::toggle() {
    if (m_disabled) return;
    setEnabled(!getEnabled());
}

void Hack::setHandler(geode::Function<void(bool)> func) {
    m_handlerFunc = std::move(func);
} 

void Hack::addHookPtr(geode::Hook* ptr) { 
    auto& config = Config::get();
    m_hooksPtr.insert(ptr);
    (void)ptr->setAutoEnable(config.get(m_ID, false));
}

void Hack::addHookPtr(geode::Result<geode::Hook*> const& hookRes) {
    if (!hookRes) {
        geode::log::error("Failed to initialize hook for {}: {}", m_ID, hookRes.unwrapErr());
        return;
    }
    
    this->addHookPtr(hookRes.unwrap());
}

void Hack::enableHooks(bool state) {
    for (geode::Hook* hookPtr : m_hooksPtr) {
        (void)hookPtr->toggle(state);
    }
}

void GDH::Hack::setKeybind(geode::Keybind const& keybind) {
    m_keybind = keybind;
    GDH::Keybinds::get().rebuildCache();
}

void Hack::setCustomCheatingCheck(geode::Function<bool()> func) {
    m_customCheatingCheck = std::move(func);
}

bool Hack::isCheating() {
    if (m_customCheatingCheck) {
        return m_customCheatingCheck();
    }
    return m_cheating;
}