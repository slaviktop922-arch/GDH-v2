#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <string_view>
#include <mutex>
#include "../ringBuffer.hpp"

class LogOverlay {
public:
    static LogOverlay& get() {
        static LogOverlay instance;
        return instance;
    }

    void create() {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_buffer.init(15);
            m_error = false;
        }

        geode::queueInMainThread([]() {
            auto overlay = geode::OverlayManager::get();
            if (!overlay) return;

            overlay->removeChildByID("h264_logs"_spr);

            auto label = geode::Label::create("", "GoogleSans.fnt"_spr);
            if (!label) return;

            label->setScale(0.40f);
            label->setAnchorPoint({0.0f, 0.0f});
            label->setPosition({3.0f, 3.0f});
            label->setOpacity(180);
            label->setID("h264_logs"_spr);
            overlay->addChild(label);
        });
    }

    void destroy() {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            if (m_error) return;
            m_buffer.clear();
        }

        geode::queueInMainThread([]() {
            auto overlay = geode::OverlayManager::get();
            if (!overlay) return;

            overlay->removeChildByID("h264_logs"_spr);
        });
    }

    void add_log(std::string_view line) {
        {
            std::lock_guard<std::mutex> lk(m_mutex);
            m_buffer.push(std::string(line));
            if (line.find("[error]") != std::string_view::npos) {
                m_error = true;
            }
        }

        geode::queueInMainThread([this]() {
            auto overlay = geode::OverlayManager::get();
            if (!overlay) return;

            auto label = geode::cast::typeinfo_cast<geode::Label*>(overlay->getChildByID("h264_logs"_spr));
            if (!label) return;

            geode::utils::StringBuffer<> text;
            {
                std::lock_guard<std::mutex> lk(m_mutex);
                m_buffer.for_each([&text](const std::string& item) {
                    if (text.size()) text.append('\n');
                    text.append(std::string_view(item));
                });
            }
            label->setText(text.str());
        });
    }

    void draw() {
        auto overlay = geode::OverlayManager::get();
        if (!overlay) return;

        if (auto label = overlay->getChildByID("h264_logs"_spr)) {
            label->visit();
        }
    }

private:
    RingBuffer<std::string> m_buffer;
    std::mutex m_mutex;
    bool m_error = false;
};