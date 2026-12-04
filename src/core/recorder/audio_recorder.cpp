#include "audio_recorder.hpp"
#include "../config.hpp"
#include <Geode/modify/FMODAudioEngine.hpp>

using namespace GDH;
using namespace geode::prelude;

class $modify(RecorderAudioEngine, FMODAudioEngine) {
    void update(float dt) {
        auto& recorder = GDH::AudioRecorder::get();
        if (recorder.is_recording && !recorder.manual_update) return;
        FMODAudioEngine::update(dt);
    }
};

void AudioRecorder::init() {
    m_system = FMODAudioEngine::sharedEngine()->m_system;
    if (!m_system) return;

    m_system->getMasterChannelGroup(&m_masterGroup);
    m_system->getSoftwareFormat(&m_sampleRate, nullptr, &m_channels);

    FMOD_DSP_DESCRIPTION desc = {};
    std::snprintf(desc.name, sizeof(desc.name), "GDH DSP Recorder");
    desc.numinputbuffers = 1;
    desc.numoutputbuffers = 1;

    desc.read = [](FMOD_DSP_STATE*, float* inBuffer, float* outBuffer, unsigned int length, int inChannels, int* outChannels) -> FMOD_RESULT {
        auto& recorder = AudioRecorder::get();
        const int outCount = *outChannels;

        if (inBuffer != outBuffer) {
            if (inChannels == outCount) {
                std::memcpy(outBuffer, inBuffer, static_cast<size_t>(length) * inChannels * sizeof(float));
            } else {
                std::memset(outBuffer, 0, static_cast<size_t>(length) * outCount * sizeof(float));
            }
        }

        if (!recorder.is_recording) return FMOD_OK;

        {
            std::lock_guard<std::mutex> lock(recorder.m_lock);
            if (recorder.m_mixChannels == 0) {
                recorder.m_mixChannels = inChannels;
            }
            recorder.m_data.insert(recorder.m_data.end(), inBuffer, inBuffer + static_cast<size_t>(length) * inChannels);
        }

        return FMOD_OK;
    };

    m_system->createDSP(&desc, &m_dsp);
}

void AudioRecorder::start(int fps, float musicVolume, float effectsVolume) {
    if (is_recording) return;
    if (!m_dsp) init();
    if (!m_dsp || !m_masterGroup || !m_system) return;

    m_fps = std::max(1, fps);
    musicVolume = std::clamp(musicVolume, 0.f, 1.f);
    effectsVolume = std::clamp(effectsVolume, 0.f, 1.f);

    if (auto engine = FMODAudioEngine::get()) {
        m_previousMusicVolume = engine->getBackgroundMusicVolume();
        m_previousEffectsVolume = engine->getEffectsVolume();
    }

    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_data.clear();
        m_mixChannels = 0;
        m_frames = 0;
    }

    if (m_system->setOutput(FMOD_OUTPUTTYPE_NOSOUND_NRT) != FMOD_OK) {
        geode::log::warn("could not disable realtime audio output");
    }

    m_system->getSoftwareFormat(&m_sampleRate, nullptr, &m_channels);
    if (m_sampleRate <= 0) m_sampleRate = 44100;
    if (m_channels <= 0) m_channels = 2;

    m_masterGroup->setPaused(false);

    int numDsps = 0;
    if (m_masterGroup->getNumDSPs(&numDsps) != FMOD_OK) numDsps = 0;
    if (m_masterGroup->addDSP(numDsps, m_dsp) != FMOD_OK) {
        geode::log::error("could not attach audio recorder DSP");
        m_system->setOutput(FMOD_OUTPUTTYPE_AUTODETECT);
        return;
    }

    if (auto engine = FMODAudioEngine::get()) {
        engine->setBackgroundMusicVolume(musicVolume);
        engine->setEffectsVolume(effectsVolume);
        m_volumesSaved = true;
    }

    is_recording = true;
}

void AudioRecorder::stop() {
    if (!is_recording.exchange(false)) return;

    if (m_masterGroup && m_dsp) {
        m_masterGroup->removeDSP(m_dsp);
        m_masterGroup->setPaused(false);
    }

    if (m_volumesSaved) {
        if (auto engine = FMODAudioEngine::get()) {
            engine->setBackgroundMusicVolume(m_previousMusicVolume);
            engine->setEffectsVolume(m_previousEffectsVolume);
        }
        m_volumesSaved = false;
    }

    if (m_system) {
        m_system->setOutput(FMOD_OUTPUTTYPE_AUTODETECT);
    }

    #ifdef GEODE_IS_WINDOWS
    asp::fs::Path folder = Config::get().get<std::string>("recorder::path", (getFolderPath() / "Showcases").string());
    asp::fs::Path path = folder / audio_name;
    (void)asp::fs::remove(path);
    save_to_wav(path);
    #endif
}

void AudioRecorder::advance() {
    if (!is_recording || !m_system) return;

    ++m_frames;

    const uint64_t target = m_frames * static_cast<uint64_t>(m_sampleRate) / static_cast<uint64_t>(m_fps);
    const int fallbackChannels = m_channels > 0 ? m_channels : 2;

    auto bufferedFrames = [this, fallbackChannels] {
        int channels = m_mixChannels.load(std::memory_order_relaxed);
        if (channels <= 0) channels = fallbackChannels;
        return m_data.size() / static_cast<size_t>(channels);
    };

    unsigned int bufferLength = 1024;
    int bufferCount = 2;
    m_system->getDSPBufferSize(&bufferLength, &bufferCount);
    if (bufferLength == 0) bufferLength = 1024;

    const float bufferDt = static_cast<float>(bufferLength) / static_cast<float>(m_sampleRate);
    const int maxUpdates = static_cast<int>(target / bufferLength) + 4;

    for (int i = 0; i < maxUpdates; ++i) {
        {
            std::lock_guard<std::mutex> lock(m_lock);
            if (bufferedFrames() >= target) return;
        }

        manual_update = true;
        if (auto engine = FMODAudioEngine::get()) {
            engine->update(bufferDt);
        } else if (m_system->update() != FMOD_OK) {
            manual_update = false;
            geode::log::error("audio update failed");
            return;
        }
        manual_update = false;
    }
}

void AudioRecorder::trim_locked() {
    int channels = m_mixChannels.load(std::memory_order_relaxed);
    if (channels <= 0) channels = m_channels;
    if (channels <= 0 || m_fps <= 0) return;

    const size_t target = static_cast<size_t>(m_frames * static_cast<uint64_t>(m_sampleRate) / static_cast<uint64_t>(m_fps)) * channels;
    if (m_data.size() > target) {
        m_data.resize(target);
    }
}

std::vector<float> AudioRecorder::get_data() {
    std::lock_guard<std::mutex> lock(m_lock);
    trim_locked();

    std::vector<float> result;
    result.swap(m_data);
    return result;
}

void AudioRecorder::save_to_wav(asp::fs::PathView filename) {
    std::lock_guard<std::mutex> lock(m_lock);
    trim_locked();
    if (m_data.empty()) return;

    int channels = m_mixChannels.load(std::memory_order_relaxed);
    if (channels <= 0) channels = m_channels;
    if (m_sampleRate <= 0 || channels <= 0) return;

    if (auto parent = filename.parent()) {
        (void)asp::fs::createDirAll(*parent);
    }

    auto fileRes = asp::fs::File::create(filename);
    if (!fileRes) return;
    auto file = std::move(fileRes).unwrap();

    auto writeRaw = [&file](const void* ptr, size_t size) {
        return file.writeAll(std::span<const uint8_t>(static_cast<const uint8_t*>(ptr), size)).isOk();
    };

    struct WavHeader {
        char chunkId[4] = {'R', 'I', 'F', 'F'};
        uint32_t chunkSize;
        char format[4] = {'W', 'A', 'V', 'E'};
        char subchunk1Id[4] = {'f', 'm', 't', ' '};
        uint32_t subchunk1Size = 16;
        uint16_t audioFormat = 3;
        uint16_t numChannels;
        uint32_t sampleRate;
        uint32_t byteRate;
        uint16_t blockAlign;
        uint16_t bitsPerSample = 32;
        char subchunk2Id[4] = {'d', 'a', 't', 'a'};
        uint32_t subchunk2Size;
    };

    WavHeader header;
    header.numChannels = static_cast<uint16_t>(channels);
    header.sampleRate = static_cast<uint32_t>(m_sampleRate);
    header.byteRate = header.sampleRate * header.numChannels * sizeof(float);
    header.blockAlign = header.numChannels * sizeof(float);
    header.subchunk2Size = static_cast<uint32_t>(m_data.size() * sizeof(float));
    header.chunkSize = 36 + header.subchunk2Size;

    writeRaw(&header, sizeof(header));
    writeRaw(m_data.data(), m_data.size() * sizeof(float));
}