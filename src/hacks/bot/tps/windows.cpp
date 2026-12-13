#ifdef GEODE_IS_WINDOWS

#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "../../../core/config.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/utils.hpp"

static uint32_t expectedTicks = 0;
static uintptr_t offset = 0;
static geode::Patch* patch = nullptr;

$execute {
    offset = GDH::Utils::PatternScan(geode::base::get(), 0x600000, "F3 0F 10 86 ? ? ? ? F3 44 0F 10 15 ? ? ? ? F3 41 0F 5D C2");
}

class $modify(TPSCCScheduler, cocos2d::CCScheduler) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Invisible").findHackByName("TPS");
        hack.setCheating(true);
        hack.setEarlyInit(false);

        auto& config = Config::get();
        float value = config.get<float>("invisible.tps::value", 240.f);
        config.set<float>("invisible.tps::value", std::clamp(value, 10.f, 10000.f));

        hack.setHandler([](bool enabled) {
            if (offset == 0) {
                geode::log::error("Couldn't find the offset for the TPS bypass");
                return;
            }

            if (!patch) {
                auto addr = reinterpret_cast<uintptr_t>(&expectedTicks);
                std::vector<uint8_t> bytes(0x42, 0x90); // already nopping all array

                // mov rax, &expectedTicks
                bytes[0] = 0x48;
                bytes[1] = 0xB8;
                std::memcpy(&bytes[2], &addr, sizeof(addr));

                // mov edi, [rax]
                bytes[10] = 0x8B;
                bytes[11] = 0x38;

                auto result = geode::Mod::get()->patch(reinterpret_cast<void*>(offset), bytes);
                if (result.isErr()) {
                    geode::log::error("Failed to patch TPS bypass: {}", result.unwrapErr());
                    return;
                }

                patch = result.unwrap();
            }

            (void)patch->toggle(enabled);
        });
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

        if (new_dt > 0.0) {
            float v6 = new_dt * tps;
            expectedTicks = std::max(1.f, std::round(v6 / std::min(m_gameState.m_timeWarp, 1.f)));
        }

        return static_cast<double>(new_dt);
    }
};

#endif
