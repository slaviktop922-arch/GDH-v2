#include <Geode/Geode.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../core/utils.hpp"

GUI_HACK_CREATE("Invisible", "Speedhack Audio", "", false);

class $modify(SpeedhackAudioFMODAudioEngine, FMODAudioEngine) {
    static void onModify(auto& self) {
        auto& gui = GDH::Gui::get();
        auto& hack = gui.getWindow("Invisible").findHackByName("Speedhack Audio");
        hack.setHandler([](bool enabled) {
            if (!enabled) {
                auto audioEngine = FMODAudioEngine::get();
                FMOD::ChannelGroup* group;

                if (audioEngine->m_system->getMasterChannelGroup(&group) == FMOD_OK) {
                    group->setPitch(1.f);
                }

                auto& config = Config::get();
                bool pitchShifter = config.get<bool>("invisible.pitch_shifter", false);
                GDH::Utils::setPitchShifter(pitchShifter ? config.get<int>("invisible.pitch_shifter::value", 0) : 0);
            }
        });

        hack.addHookPtr(self.getHook("FMODAudioEngine::update"));
    }

    void update(float dt) {
        FMODAudioEngine::update(dt);

        auto& config = Config::get();
        bool syncWithSpeedhack = config.get<bool>("invisible.speedhack_audio::sync", true);
        float speed = syncWithSpeedhack ? GDH::Utils::getSpeedhack() : config.get<float>("invisible.speedhack::value", 1.f);

        FMOD::ChannelGroup* group;
        if (m_system->getMasterChannelGroup(&group) == FMOD_OK) {
            group->setPitch(speed);
        }

        float shift = 0.f;
        if (config.get<bool>("invisible.speedhack_audio::keep_pitch", false) && speed > 0.f)
            shift = -12.f * std::log2(speed);
        if (config.get<bool>("invisible.pitch_shifter", false))
            shift += config.get<int>("invisible.pitch_shifter::value", 0);

        static float lastShift = 0.f;
        static FMOD::ChannelGroup* lastChannel = nullptr;
        if (shift != lastShift || m_backgroundMusicChannel != lastChannel) {
            GDH::Utils::setPitchShifter(shift);
            lastShift = shift;
            lastChannel = m_backgroundMusicChannel;
        }
    }
};