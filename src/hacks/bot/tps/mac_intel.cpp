#ifdef GEODE_IS_INTEL_MAC

#include <Geode/Geode.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "../../../core/config.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/utils.hpp"

static float expectedTicks = 0.f;
static uintptr_t offset = 0;
static uintptr_t deltaOffset = 0;
static geode::Patch* patch = nullptr;
static geode::Patch* deltaPatch = nullptr;

$execute {
    offset = GDH::Utils::PatternScan(geode::base::get(), 0x1600000, "0F 28 ? F3 0F 5D 83 ? ? ? ? F3 0F ? ? F2 0F 10");
    deltaOffset = GDH::Utils::PatternScan(geode::base::get(), 0x1600000, "11 11 11 11 11 11 71 3F");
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
            if (offset == 0 || deltaOffset == 0) {
                geode::log::error("Couldn't find the offsets for the TPS bypass");
                return;
            }

            if (!patch) {
                auto addr = reinterpret_cast<uintptr_t>(&expectedTicks);
                std::vector<uint8_t> bytes;

                // movabs rax, &expectedTicks
                bytes.push_back(0x48);
                bytes.push_back(0xB8);
                for (int i = 0; i < 8; i++) {
                    bytes.push_back((addr >> (i * 8)) & 0xFF);
                }

                // movss xmm0, [rax]
                bytes.push_back(0xF3);
                bytes.push_back(0x0F);
                bytes.push_back(0x10);
                bytes.push_back(0x00);

                // jmp +0x49
                bytes.push_back(0xE9);
                int32_t rel = 0x36;
                bytes.push_back(rel & 0xFF);
                bytes.push_back((rel >> 8) & 0xFF);
                bytes.push_back((rel >> 16) & 0xFF);
                bytes.push_back((rel >> 24) & 0xFF);

                for (int i = 0; i < 54; i++) {
                    bytes.push_back(0x90);
                }

                auto result = geode::Mod::get()->patch(reinterpret_cast<void*>(offset), bytes);
                if (result.isErr()) {
                    geode::log::error("Failed to patch TPS bypass: {}", result.unwrapErr());
                    return;
                }

                patch = result.unwrap();
            }

            if (enabled) {
                float tps = Config::get().get<float>("invisible.tps::value", 240.f);
                double value = 1.0 / static_cast<double>(tps);

                std::vector<uint8_t> bytes(sizeof(double));
                std::memcpy(bytes.data(), &value, sizeof(double));

                if (!deltaPatch) {
                    auto result = geode::Mod::get()->patch(reinterpret_cast<void*>(deltaOffset), bytes);
                    if (result.isErr()) {
                        geode::log::error("Failed to patch TPS delta: {}", result.unwrapErr());
                        return;
                    }

                    deltaPatch = result.unwrap();
                } else {
                    (void)deltaPatch->updateBytes(bytes);
                }

                (void)patch->enable();
                (void)deltaPatch->enable();
            } else {
                (void)patch->disable();
                if (deltaPatch) (void)deltaPatch->disable();
            }
        });
    }
};

class $modify(TPSGJBaseGameLayer, GJBaseGameLayer) {
    static void onModify(auto& self) {
        auto& tps = GDH::Gui::get().getWindow("Invisible").findHackByName("TPS");
        tps.addHookPtr(self.getHook("GJBaseGameLayer::update"));
    }

    double calculateModifiedDelta(float dt) {
        if (m_resumeTimer > 0) {
            return 0.0;
        }

        auto tps = Config::get().get<float>("invisible.tps::value", 240.f);
        auto fixed_dt = 1.0 / static_cast<double>(tps);
        auto timestep = std::min(static_cast<double>(m_gameState.m_timeWarp), 1.0) * fixed_dt;
        auto total_dt = dt + m_extraDelta;
        auto steps = std::round(total_dt / timestep);
        auto new_dt = steps * timestep;

        if (new_dt > 0.0) {
            float v6 = new_dt * tps;
            expectedTicks = std::max(1.f, std::round(v6 / std::min(m_gameState.m_timeWarp, 1.f)));
        }

        return new_dt;
    }

    void update(float dt) {
        calculateModifiedDelta(dt);
        GJBaseGameLayer::update(dt);
    }
};

#endif
