#include "recorder.hpp"
#include "audio_recorder.hpp"
#include "../config.hpp"
#include "../gui.hpp"

#ifdef GEODE_IS_WINDOWS
#include "subprocess.hpp"
#endif

#ifdef GEODE_IS_DESKTOP
#include "../../interface/imgui/widgetH.hpp"
#endif

#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_MACOS)
#include "h264_encoder.hpp"
#include "log_overlay.hpp"
#endif

using namespace GDH;

void Recorder::start() {
    if (is_recording) return;

    const bool low_bitrate = !bitrate.empty() && bitrate.back() != 'M' && bitrate.back() != 'm';

    #ifdef GEODE_IS_DESKTOP
    if (low_bitrate) {
        ImGuiH::AddPopup("Bitrate is very low, encoder may crash. Use M, e.g. 50M");
    }
    #endif
    
    is_recording = true;

    #ifdef GEODE_IS_WINDOWS
    compile_command();
    #endif
    
    auto& gui = GDH::Gui::get();
    auto& hack = gui.getWindow("Cosmetic").findHackByName("Hide Achievements");
    if (!hack.getEnabled()) hack.enable();

    if (hide_progress_bar) {
        if (auto pl = PlayLayer::get()) {
            if (pl->m_percentageLabel) pl->m_percentageLabel->setVisible(false);
            if (pl->m_progressBar) pl->m_progressBar->setVisible(false);
        }
    }

    music_volume = std::clamp(music_volume, 0, 100);
    sfx_volume = std::clamp(sfx_volume, 0, 100);
    after_end_duration = std::clamp(after_end_duration, 0.f, 600.f);
    fade_in = std::clamp(fade_in, 0.f, 60.f);
    fade_out = std::clamp(fade_out, 0.f, 60.f);

    capture_started = false;
    tick_index = 0;
    frame_index = 0;
    after_end_frames = 0;
    after_end_frames_max = static_cast<uint64_t>(std::llround(std::max(0.f, after_end_duration) * fps));
    const uint64_t fade_frames = static_cast<uint64_t>(std::llround(fade_out * fps));
    if (after_end_frames_max < fade_frames) after_end_frames_max = fade_frames;
    tick_rate = static_cast<float>(fps);
    frame_has_data = false;

    current_frame.resize(width * height * 4, 0);
    texture.init(width, height);

    #ifdef GEODE_IS_WINDOWS
    startWindowsEncoder();
    #elif defined(GEODE_IS_ANDROID) || defined(GEODE_IS_MACOS)
    LogOverlay::get().create();
    #ifdef GEODE_IS_ANDROID
    if (low_bitrate) {
        LogOverlay::get().add_log("[recorder] [warning] bitrate is very low, encoder may crash. Use M, e.g. 50M");
    }
    #endif
    startAndroidEncoder();
    #endif
}

#ifdef GEODE_IS_WINDOWS
void Recorder::startWindowsEncoder() {
    std::thread([this]() {
        auto process = subprocess::Popen(command, !console);
        std::vector<uint8_t> local_frame(width * height * 4, 0);

        while (is_recording || frame_has_data) {
            std::unique_lock<std::mutex> u_lock(lock);
            cv.wait(u_lock, [this] { return frame_has_data || !is_recording; });

            if (frame_has_data) {
                std::swap(local_frame, current_frame);
                const float gain = frame_gain;
                frame_has_data = false;
                u_lock.unlock();
                cv.notify_one();

                if (gain < 1.f) apply_gain(local_frame, gain);

                if (!process.m_stdin.write(local_frame.data(), local_frame.size())) {
                    geode::queueInMainThread([] { Recorder::get().force_stop = true; });
                    geode::log::error("failed to write frame to ffmpeg pipe!");
                }

            } else {
                u_lock.unlock();
            }
        }
        
        int render_code = process.close();

        if (render_code != 0) {
            geode::log::error("render process failed ({})", render_code);
            return;
        }

        if (record_audio) {
            asp::fs::Path folder = Config::get().get<std::string>("recorder::path", (getFolderPath() / "Showcases").string());
            asp::fs::Path video_path = folder / videoName;
            asp::fs::Path audio_path = folder / AudioRecorder::get().audio_name;
            asp::fs::Path temp_video_path = folder / ("temp_" + videoName);

            if (!asp::fs::exists(video_path) || !asp::fs::exists(audio_path)) {
                geode::log::error("video or audio file missing before merge");
                return;
            }

            if (asp::fs::rename(video_path, temp_video_path).isErr()) {
                geode::log::error("failed to rename video for temp processing");
                return;
            }

            std::string merge_cmd = fmt::format(
                "ffmpeg.exe -y -i \"{}\" -i \"{}\" -c:v copy {} -shortest \"{}\"",
                temp_video_path.string(),
                audio_path.string(),
                audio_args,
                video_path.string()
            );

            auto merge_process = subprocess::Popen(merge_cmd, !console);
            int merge_code = merge_process.close();

            if (merge_code == 0 && asp::fs::exists(video_path)) {
                (void)asp::fs::remove(temp_video_path);
                (void)asp::fs::remove(audio_path);
            } else {
                geode::log::error("merge process failed ({}), restoring original video", merge_code);
                (void)asp::fs::rename(temp_video_path, video_path);
            }
        }
    }).detach();
}
#endif

#if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_MACOS)
void Recorder::startAndroidEncoder() {
    std::thread([this]() {
        asp::fs::Path folder = Config::get().get<std::string>("recorder::path", (getFolderPath() / "Showcases").string());
        auto encoder = new H264Encoder(width, height, fps, bitrate, ultrafast ? "ultrafast" : "medium");

        if (!encoder->is_valid() || !encoder->start((folder / videoName).string())) {
            delete encoder;
            geode::queueInMainThread([] {
                Recorder::get().force_stop = true;
                GDH::MaterialLayer(FLAlertLayer::create("Encoder Error", "Recorder failure during startup, check the logs", "OK")
                )->show();
            });
            return;
        }

        geode::queueInMainThread([folder = std::move(folder)] {
            auto& recorder = Recorder::get();
            GDH::MaterialLayer(FLAlertLayer::create("Recorder", 
                fmt::format("Recording started: {}\n\nRestart level to start recording", folder / recorder.videoName), "OK")
            )->show();
        });

        std::vector<uint8_t> local_frame(width * height * 4, 0);

        while (is_recording || frame_has_data) {
            std::unique_lock<std::mutex> u_lock(lock);
            cv.wait(u_lock, [this] { return frame_has_data || !is_recording; });

            if (frame_has_data) {
                std::swap(local_frame, current_frame);
                const float gain = frame_gain;
                frame_has_data = false;
                u_lock.unlock();
                cv.notify_one();

                if (gain < 1.f) apply_gain(local_frame, gain);

                encoder->encode_frame(local_frame);
                if (record_audio) {
                    encoder->encode_audio(AudioRecorder::get().take_data());
                }
            } else {
                u_lock.unlock();
            }
        }
        
        if (record_audio) {
            encoder->encode_audio(AudioRecorder::get().take_data());
        }

        encoder->stop();

        geode::queueInMainThread([] {
            if (!Recorder::get().isRecording()) {
                LogOverlay::get().destroy();
            }
            GDH::MaterialLayer(FLAlertLayer::create("Encoder", "Recorder has finished working", "OK")
            )->show();
        });
        delete encoder;
    }).detach();
}
#endif

void Recorder::stop() {
    if (!is_recording) return;

    texture.cleanup();

    force_stop = false;

    AudioRecorder::get().stop();

    {
        std::lock_guard<std::mutex> u_lock(lock);
        is_recording = false;
        enabled = false;
    }
    cv.notify_all();
}

void Recorder::capture_frame(float gain) {
    std::unique_lock<std::mutex> u_lock(lock);
    cv.wait(u_lock, [this] { return !frame_has_data; });
    frame_gain = gain;
    u_lock.unlock();

    texture.capture(PlayLayer::get(), lock, cv, current_frame, frame_has_data);
}

void Recorder::handle_recording() {
    if (!is_recording) return;

    if (force_stop) {
        stop();
        return;
    }

    auto playLayer = PlayLayer::get();
    if (!playLayer || playLayer->m_isPaused) return;

    if (playLayer->m_hasCompletedLevel) {
        if (after_end_frames >= after_end_frames_max) {
            stop();
            return;
        }
    } else {
        const bool running = playLayer->m_started && playLayer->m_resumeTimer < 1 && !playLayer->m_playerDied;

        if (!capture_started) {
            if (!running) return;
            capture_started = true;
        } else if (!running && !no_rewind_on_restart) {
            return;
        }
    }

    ++tick_index;

    const double frame_tick = (static_cast<double>(frame_index) + 1.0) *
        static_cast<double>(tick_rate) / static_cast<double>(fps);
    if (static_cast<double>(tick_index) < frame_tick) return;

    const float gain = fade_gain(playLayer->m_hasCompletedLevel);

    if (record_audio) {
        auto& audio = AudioRecorder::get();
        if (!audio.is_recording) {
            audio.start(fps, music_volume / 100.f, sfx_volume / 100.f);
        }
        audio.advance(gain);
    }

    capture_frame(gain);
    ++frame_index;

    if (playLayer->m_hasCompletedLevel) {
        ++after_end_frames;
    }
}

float Recorder::fade_gain(bool ending) const {
    float gain = 1.f;

    if (fade_in > 0.f) {
        gain = std::min(gain, static_cast<float>(frame_index) / (fade_in * static_cast<float>(fps)));
    }

    if (ending && fade_out > 0.f && after_end_frames_max > 0) {
        const float fade_seconds = std::min(fade_out, static_cast<float>(after_end_frames_max) / static_cast<float>(fps));
        const uint64_t left = after_end_frames < after_end_frames_max ? after_end_frames_max - after_end_frames : 0;
        const float left_frames = left > 0 ? static_cast<float>(left - 1) : 0.f;
        gain = std::min(gain, left_frames / (fade_seconds * static_cast<float>(fps)));
    }

    return std::clamp(gain, 0.f, 1.f);
}

void Recorder::apply_gain(std::vector<uint8_t>& frame, float gain) const {
    uint8_t lut[256];
    for (int i = 0; i < 256; ++i) {
        lut[i] = static_cast<uint8_t>(static_cast<float>(i) * gain);
    }

    for (size_t i = 0; i + 3 < frame.size(); i += 4) {
        frame[i] = lut[frame[i]];
        frame[i + 1] = lut[frame[i + 1]];
        frame[i + 2] = lut[frame[i + 2]];
    }
}

void Recorder::compile_command() {
    command = fmt::format("ffmpeg.exe -y -f rawvideo -pix_fmt rgba -s {}x{} -r {} -i -", width, height, fps);

    if (!codec.empty()) command += fmt::format(" -c:v {}", codec);
    if (!bitrate.empty()) command += fmt::format(" -b:v {}", bitrate);
    
    if (!extra_args.empty()) {
        command += fmt::format(" {}", extra_args);
    } else {
        command += " -pix_fmt yuv420p";
    }
    
    if (!vf_args.empty()) command += fmt::format(" -vf {}", vf_args);

    asp::fs::Path folder = Config::get().get<std::string>("recorder::path", (getFolderPath() / "Showcases").string());
    command += fmt::format(" -an \"{}\\{}\"", folder.string(), videoName);
}

static void set_frame_size(cocos2d::CCSize size) {
    auto director = cocos2d::CCDirector::get();

    cocos2d::CCEGLView::get()->CCEGLViewProtocol::setFrameSize(size.width, size.height);
    director->updateScreenScale(size);
    director->setViewport();
    director->setProjection(cocos2d::kCCDirectorProjection2D);
}

static void resize_shader_layer(ShaderLayer* layer, cocos2d::CCSize size) {
    auto director = cocos2d::CCDirector::get();
    auto win_size = director->getWinSize();

    layer->m_screenSize = size;
    layer->m_scaleFactor = size.height / win_size.height;
    layer->m_aspectRatio = size.width / size.height;

    float content_scale = director->getContentScaleFactor();
    director->setContentScaleFactor(1.f);
    auto render_texture = cocos2d::CCRenderTexture::create(size.width, size.height, cocos2d::kCCTexture2DPixelFormat_RGBA8888);
    director->setContentScaleFactor(content_scale);

    layer->m_renderTexture->release();
    layer->m_renderTexture = render_texture;
    layer->m_renderTexture->retain();

    auto texture = render_texture->getSprite()->getTexture();
    layer->m_sprite->setTexture(texture);
    layer->m_sprite->setTextureRect({-1.f, -1.f, size.width + 2.f, size.height + 2.f});

    layer->m_textureContentSize = texture->getContentSize();
    layer->m_targetTextureSize = size;
    layer->m_targetTextureSizeExtra = cocos2d::CCSize(0.f, 0.f);
    layer->m_state.m_textureScaleX = size.width / win_size.width;
    layer->m_state.m_textureScaleY = size.height / win_size.height;
}

cocos2d::CCSize Recorder::record_frame() const {
    float factor = geode::utils::getDisplayFactor();
    return cocos2d::CCSize(static_cast<float>(width) / factor, static_cast<float>(height) / factor);
}

void Recorder::use_record_view() {
    if (record_view) return;

    window_frame = cocos2d::CCEGLView::get()->getFrameSize();
    set_frame_size(record_frame());
    record_view = true;
}

void Recorder::use_window_view() {
    if (!record_view) return;

    set_frame_size(window_frame);
    record_view = false;
}

void Recorder::with_window_view(geode::Function<void()> action) {
    if (!record_view) {
        action();
        return;
    }

    set_frame_size(window_frame);
    action();
    set_frame_size(record_frame());
}

void Recorder::fit_shader_layer() {
    auto layer = GJBaseGameLayer::get();
    if (!layer || !layer->m_shaderLayer) return;

    auto shader = layer->m_shaderLayer;
    cocos2d::CCSize size(static_cast<float>(width), static_cast<float>(height));
    shader_fitted = true;

    if (shader->m_screenSize.equals(size) && shader->m_targetTextureSize.equals(size)) return;
    resize_shader_layer(shader, size);
}

void Recorder::release_view() {
    use_window_view();

    if (!shader_fitted) return;
    shader_fitted = false;

    auto layer = GJBaseGameLayer::get();
    if (!layer || !layer->m_shaderLayer) return;

    float factor = geode::utils::getDisplayFactor();
    resize_shader_layer(layer->m_shaderLayer, cocos2d::CCSize(window_frame.width * factor, window_frame.height * factor));
}