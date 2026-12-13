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

#ifdef GEODE_IS_WINDOWS
AudioRecorder::WavHeader AudioRecorder::make_wav_header(int channels, int sampleRate, uint32_t dataSize) {
    WavHeader header;
    header.numChannels = static_cast<uint16_t>(channels);
    header.sampleRate = static_cast<uint32_t>(sampleRate);
    header.byteRate = header.sampleRate * header.numChannels * sizeof(float);
    header.blockAlign = static_cast<uint16_t>(header.numChannels * sizeof(float));
    header.subchunk2Size = dataSize;
    header.chunkSize = 36 + dataSize;
    return header;
}
#endif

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
            const size_t offset = recorder.m_data.size();
            recorder.m_data.insert(recorder.m_data.end(), inBuffer, inBuffer + static_cast<size_t>(length) * inChannels);
            if (recorder.m_gain < 1.f) {
                for (size_t i = offset; i < recorder.m_data.size(); ++i) {
                    recorder.m_data[i] *= recorder.m_gain;
                }
            }
            recorder.m_totalSamples += length;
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
#ifdef GEODE_IS_MACOS
        m_previousEffectsVolume = engine->m_sfxVolume;
#else
        m_previousEffectsVolume = engine->getEffectsVolume();
#endif
    }

    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_data.clear();
        m_mixChannels = 0;
        m_frames = 0;
        m_totalSamples = 0;
        m_gain = 1.f;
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

#ifdef GEODE_IS_WINDOWS
    asp::fs::Path folder = Config::get().get<std::string>("recorder::path", (getFolderPath() / "Showcases").string());
    asp::fs::Path path = folder / audio_name;
    (void)asp::fs::remove(path);
    if (auto parent = path.parent()) {
        (void)asp::fs::createDirAll(*parent);
    }
    auto file = asp::fs::File::create(path);
    if (file) {
        m_wav = std::move(file).unwrap();
        m_wavDataSize = 0;
        m_wavHeaderWritten = false;
    } else {
        geode::log::error("failed to create audio file");
    }
#endif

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
    std::vector<float> chunk;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        chunk.swap(m_data);
    }
    write_wav_chunk(chunk);
    finish_wav();
#endif
}

void AudioRecorder::advance(float gain) {
    if (!is_recording || !m_system) return;

    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_gain = std::clamp(gain, 0.f, 1.f);
    }

    ++m_frames;

    const uint64_t target = m_frames * static_cast<uint64_t>(m_sampleRate) / static_cast<uint64_t>(m_fps);

    unsigned int bufferLength = 1024;
    int bufferCount = 2;
    m_system->getDSPBufferSize(&bufferLength, &bufferCount);
    if (bufferLength == 0) bufferLength = 1024;

    const float bufferDt = static_cast<float>(bufferLength) / static_cast<float>(m_sampleRate);
    const int maxUpdates = static_cast<int>(target / bufferLength) + 4;

    for (int i = 0; i < maxUpdates; ++i) {
        {
            std::lock_guard<std::mutex> lock(m_lock);
            if (m_totalSamples >= target) break;
        }

        manual_update = true;
        if (auto engine = FMODAudioEngine::get()) {
            engine->update(bufferDt);
        } else if (m_system->update() != FMOD_OK) {
            manual_update = false;
            geode::log::error("audio update failed");
            break;
        }
        manual_update = false;
    }

#ifdef GEODE_IS_WINDOWS
    std::vector<float> chunk;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        chunk.swap(m_data);
    }
    write_wav_chunk(chunk);
#endif
}

std::vector<float> AudioRecorder::take_data() {
    std::lock_guard<std::mutex> lock(m_lock);
    std::vector<float> result;
    result.swap(m_data);
    return result;
}

#ifdef GEODE_IS_WINDOWS
void AudioRecorder::write_wav_header(int channels, uint32_t dataSize) {
    if (!m_wav) return;

    WavHeader header = make_wav_header(channels, m_sampleRate, dataSize);
    if (m_wav.seek(0).isErr()) return;

    (void)m_wav.writeAll(std::span<const uint8_t>(
        reinterpret_cast<const uint8_t*>(&header), sizeof(header)));
}

void AudioRecorder::write_wav_chunk(const std::vector<float>& samples) {
    if (!m_wav || samples.empty()) return;

    if (!m_wavHeaderWritten) {
        int channels = m_mixChannels.load(std::memory_order_relaxed);
        if (channels <= 0) channels = m_channels;
        write_wav_header(channels, 0);
        m_wavHeaderWritten = true;
    }

    const size_t bytes = samples.size() * sizeof(float);
    if (m_wav.writeAll(std::span<const uint8_t>(
            reinterpret_cast<const uint8_t*>(samples.data()), bytes)).isErr()) {
        geode::log::error("failed to write audio data");
        m_wav.close();
        return;
    }

    m_wavDataSize += static_cast<uint32_t>(bytes);
}

void AudioRecorder::finish_wav() {
    if (!m_wav) return;

    int channels = m_mixChannels.load(std::memory_order_relaxed);
    if (channels <= 0) channels = m_channels;
    write_wav_header(channels, m_wavDataSize);
    m_wav.close();
}
#endif
