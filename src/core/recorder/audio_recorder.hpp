#pragma once
#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#include <fmod.hpp>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace GDH {
    class AudioRecorder {
    public:
        static AudioRecorder& get() {
            static AudioRecorder instance;
            return instance;
        }

        void init();
        void start(int fps, float musicVolume, float effectsVolume);
        void stop();
        void advance();
        std::vector<float> get_data();

        void save_to_wav(asp::fs::PathView filename);

        std::atomic<bool> is_recording{false};
        std::atomic<bool> manual_update{false};
        std::string audio_name = "audio.wav";

    private:
        AudioRecorder() = default;

        void trim_locked();

        std::vector<float> m_data;
        std::mutex m_lock;

        FMOD::System* m_system = nullptr;
        FMOD::DSP* m_dsp = nullptr;
        FMOD::ChannelGroup* m_masterGroup = nullptr;

        std::atomic<int> m_mixChannels{0};

        int m_sampleRate = 44100;
        int m_channels = 2;
        int m_fps = 60;
        uint64_t m_frames = 0;

        float m_previousMusicVolume = 0.f;
        float m_previousEffectsVolume = 0.f;
        bool m_volumesSaved = false;
    };
}
