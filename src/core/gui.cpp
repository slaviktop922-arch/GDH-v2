#include "gui.hpp"
#include "utils.hpp"
#include "keybinds.hpp"
#include "config.hpp"
#include "../interface/cocos/theme.hpp"
#include "../interface/cocos/ui.hpp"

using namespace GDH;

FLAlertLayer* GDH::MaterialLayer(FLAlertLayer* falert) {
    if (falert == nullptr) return nullptr;

    if (auto* sprite9 = falert->m_mainLayer->getChildByType<cocos2d::extension::CCScale9Sprite>(0)) {
        GDH::UI::drawWindowBg(sprite9);
    }

    if (auto* label = falert->m_mainLayer->getChildByType<cocos2d::CCLabelBMFont>(0)) {
        label->setFntFile("GoogleSans.fnt"_spr);
        label->setColor(GDH::Theme::get().accent);
    }

    if (falert->m_button1 != nullptr) {
        GDH::UI::drawButtonBg(falert->m_button1);
        falert->m_button1->m_label->setFntFile("GoogleSans.fnt"_spr);
    }

    if (falert->m_button2 != nullptr) {
        GDH::UI::drawButtonBg(falert->m_button2);
        falert->m_button2->m_label->setFntFile("GoogleSans.fnt"_spr);
    }

    return falert;
}

Window& Gui::getWindow(const std::string& name) {
    auto it = std::find_if(
        m_windows.begin(),
        m_windows.end(),
        [&name](const Window& w) {
            return w.getName() == name;
        }
    );

    if (it != m_windows.end())
        return *it;

    return m_windows.emplace_back(name);
}

void Window::sortHacksAlphabetically() {
    std::sort(m_hacks.begin(), m_hacks.end(), [](const Hack& a, const Hack& b) {
        return a.getName() < b.getName();
    });
}

void Gui::sortAllHacksAlphabetically() {
    // Keep the original registration order of windows/tabs. Only sort hacks
    // inside each window so the tab layout remains stable for existing users.
    for (auto& window : m_windows) {
        window.sortHacksAlphabetically();
    }
}

std::string Window::formatID(const std::string& windowName, const std::string& hackName) {
    std::string config = fmt::format("{}.{}",
        Utils::String::replaceChar(
            Utils::String::toLowerCase(windowName),
            ' ', '_'
        ),
        Utils::String::replaceChar(
            Utils::String::toLowerCase(hackName),
            ' ', '_'
        )
    );

    return config;
}

Hack& Window::createHack(
    const std::string& name,
    const std::string& desc,
    bool cheating
) {
    auto it = std::find_if(
        m_hacks.begin(),
        m_hacks.end(),
        [&name](const Hack& h) {
            return h.getName() == name;
        }
    );

    if (it != m_hacks.end()) {
        it->setDesc(desc);
        it->setCheating(cheating);

        return *it;
    }
        
    std::string config = formatID(this->m_name, name);
    return m_hacks.emplace_back(config, name, desc, cheating);
}

Hack& Window::findHackByName(const std::string& name) {
    auto it = std::find_if(
        m_hacks.begin(),
        m_hacks.end(),
        [&name](const Hack& h) {
            return h.getName() == name;
        }
    );

    if (it != m_hacks.end())
        return *it;

    std::string config = formatID(this->m_name, name);    
    return m_hacks.emplace_back(config, name, "", false);
}

Hack* Window::findHackByID(const std::string& ID) {
    auto it = std::find_if(
        m_hacks.begin(),
        m_hacks.end(),
        [&ID](const Hack& h) {
            return h.getID() == ID;
        }
    );

    return it != m_hacks.end() ? &(*it) : nullptr;
}

Hack* Gui::findHackByIDGlobal(const std::string& ID) {
    for (auto& window : m_windows) {
        auto& hacks = window.getHacks();
        auto it = std::find_if(hacks.begin(), hacks.end(), [&ID](const Hack& h) {
            return h.getID() == ID;
        });

        if (it != hacks.end()) {
            return &(*it);
        }
    }
    return nullptr;
}

void Gui::rescanActiveCheats() {
    m_activeCheats.clear();
    for (auto& window : m_windows) {
        for (auto& hack : window.getHacks()) {
            if (hack.getEnabled() && hack.isCheating()) { 
                m_activeCheats.insert(hack.getName());
            }
        }
    }
}

void Gui::disableCheats() {
    for (auto& window : m_windows) {
        for (auto& hack : window.getHacks()) {
            if (hack.isCheating() && hack.getEnabled() && !hack.getDisabled()) {
                hack.disable();
            }
        }
    }
    rescanActiveCheats();
}

#include <Geode/modify/MenuLayer.hpp>
class $modify(LateHacksInitMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        
		static bool inited = false;
        if (!inited) {
            inited = true;

            GDH::Utils::checkModUpdate([](bool needUpdate) {
                Config::get().set<bool>("ui.need_update", needUpdate);
            });

            auto& gui = Gui::get();

            gui.sortAllHacksAlphabetically();
            
            auto& windows = gui.getWindows();
            size_t totalHacks = 0;
            for (auto& window : windows) {                
                for (auto& hack : window.getHacks()) {
                    if (!hack.getGameVariable().empty()) {
                        Config::get().set<bool>(hack.getID(), GameManager::get()->getGameVariable(hack.getGameVariable().c_str()));
                    }

                    if (hack.getEnabled()) {
                        hack.callHandler(true);

                        if (hack.isCheating()) {
                            gui.getActiveCheats().insert(hack.getName());
                        }
                    }

                    totalHacks++;
                }
            }

            geode::log::debug("total loaded: {} hacks", totalHacks);

            #if defined(GEODE_IS_DESKTOP) || defined(GEODE_IS_ANDROID)
            auto& kb = GDH::Keybinds::get();
            kb.init();
            #endif
        }

		return true;
    }
};