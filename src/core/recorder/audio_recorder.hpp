#pragma once
#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>
#ifdef GEODE_IS_WINDOWS
#include <asp/fs/File.hpp>
#endif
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
        void advance(float gain);
        std::vector<float> take_data();

        std::atomic<bool> is_recording{false};
        std::atomic<bool> manual_update{false};
        std::string audio_name = "audio.wav";

    private:
        AudioRecorder() = default;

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
        uint64_t m_totalSamples = 0;
        float m_gain = 1.f;

        float m_previousMusicVolume = 0.f;
        float m_previousEffectsVolume = 0.f;
        bool m_volumesSaved = false;

#ifdef GEODE_IS_WINDOWS
        struct WavHeader {
            char chunkId[4] = {'R', 'I', 'F', 'F'};
            uint32_t chunkSize = 36;
            char format[4] = {'W', 'A', 'V', 'E'};
            char subchunk1Id[4] = {'f', 'm', 't', ' '};
            uint32_t subchunk1Size = 16;
            uint16_t audioFormat = 3;
            uint16_t numChannels = 0;
            uint32_t sampleRate = 0;
            uint32_t byteRate = 0;
            uint16_t blockAlign = 0;
            uint16_t bitsPerSample = 32;
            char subchunk2Id[4] = {'d', 'a', 't', 'a'};
            uint32_t subchunk2Size = 0;
        };

        static WavHeader make_wav_header(int channels, int sampleRate, uint32_t dataSize);

        asp::fs::File m_wav;
        uint32_t m_wavDataSize = 0;
        bool m_wavHeaderWritten = false;

        void write_wav_header(int channels, uint32_t dataSize);
        void write_wav_chunk(const std::vector<float>& samples);
        void finish_wav();
#endif
    };
}
