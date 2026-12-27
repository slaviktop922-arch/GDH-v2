#ifdef GEODE_IS_ANDROID32

#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "../../../core/config.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/recorder/recorder.hpp"

static float left_over = 0.f;

class $modify(TPSCCScheduler, cocos2d::CCScheduler) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Invisible").findHackByName("TPS");
        hack.setCheating(true);
        hack.addHookPtr(self.getHook("cocos2d::CCScheduler::update"));
    }

    void update(float dt) {
        auto& config = Config::get();
        auto& recorder = GDH::Recorder::get();

        if (recorder.isRecording()) {
            return CCScheduler::update(dt);
        }

        float new_dt = 1.f / config.get<float>("invisible.tps::value", 240.f);

        unsigned times = static_cast<int>((dt + left_over) / new_dt);
        if (dt <= 0.f)
            return CCScheduler::update(dt);

        if (!config.get<bool>("invisible.lock_delta::real_time", true))
            return CCScheduler::update(new_dt);

        auto start = std::chrono::high_resolution_clock::now();
        using namespace std::literals;

        for (unsigned i = 0; i < times; ++i) {
            CCScheduler::update(new_dt);

            if (std::chrono::high_resolution_clock::now() - start > 33.333ms) {
                times = i + 1;
                break;
            }
        }

        left_over = std::max(0.f, left_over + dt - new_dt * times);
    }
};

class $modify(TPSGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& tps = GDH::Gui::get().getWindow("Invisible").findHackByName("TPS");
        tps.addHookPtr(self.getHook("GJBaseGameLayer::getModifiedDelta"));
    }

    double getModifiedDelta(float dt) {
        if (m_resumeTimer > 0) {
            --m_resumeTimer;
            dt = 0.0;
        }

        auto tps = Config::get().get<float>("invisible.tps::value", 240.f);
        auto fixed_dt = 1.0 / static_cast<double>(tps);

        auto timestep = std::min(static_cast<double>(m_gameState.m_timeWarp), 1.0) * fixed_dt;
        auto total_dt = dt + m_extraDelta;
        auto steps = std::round(total_dt / timestep);
        auto new_dt = steps * timestep;
        m_extraDelta = total_dt - new_dt;

        return static_cast<double>(new_dt);
    }
};

class $modify(TPSResetPlayLayer, PlayLayer) {
    void resetLevel() override {
        left_over = 0;
        PlayLayer::resetLevel();
    }
};
#endif
