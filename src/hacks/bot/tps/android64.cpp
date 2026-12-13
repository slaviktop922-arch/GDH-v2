#ifdef GEODE_IS_ANDROID64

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
    offset = GDH::Utils::PatternScan(geode::base::get(), 0xC00000, "? ? ? 1E ? 10 62 1E ? 10 2E 1E ? ? ? 1E ? ? 62 1E ? ? 26 1E ? ? ? 1E ? ? ? 54 ? ? 38 1E 00 00 62 1E");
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
                auto push_u32 = [](std::vector<uint8_t>& bytes, uint32_t insn) {
                    bytes.push_back(insn & 0xFF);
                    bytes.push_back((insn >> 8) & 0xFF);
                    bytes.push_back((insn >> 16) & 0xFF);
                    bytes.push_back((insn >> 24) & 0xFF);
                };

                uint64_t addr = reinterpret_cast<uint64_t>(&expectedTicks);
                uint16_t u0 = (addr >> 0) & 0xFFFF;
                uint16_t u1 = (addr >> 16) & 0xFFFF;
                uint16_t u2 = (addr >> 32) & 0xFFFF;
                uint16_t u3 = (addr >> 48) & 0xFFFF;

                std::vector<uint8_t> bytes;

                // mov x9, &expectedTicks
                push_u32(bytes, 0xD2800009 | (u0 << 5));
                push_u32(bytes, 0xF2A00009 | (u1 << 5));
                push_u32(bytes, 0xF2C00009 | (u2 << 5));
                push_u32(bytes, 0xF2E00009 | (u3 << 5));

                // ldr w0, [x9]
                push_u32(bytes, 0xB9400120);

                // b +0x10
                push_u32(bytes, 0x14000004);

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
