#pragma once
#include <Geode/Geode.hpp>
#include "render_textute.hpp"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <vector>

namespace GDH {
    class Recorder {
    public:
        static Recorder& get() {
            static Recorder instance;
            return instance;
        }
    
        Recorder(const Recorder&) = delete;
        Recorder& operator=(const Recorder&) = delete;
    
        std::string videoName = "video.mp4";
        
        bool enabled = false;
        bool lock_aspect_ratio = true;
        bool record_audio = true;
        bool no_rewind_on_restart = false;
        bool hide_progress_bar = false;
        bool console = false;
        bool force_stop = false;

        int music_volume = 100;
        int sfx_volume = 100;
    
        int width = 1920;
        int height = 1080;
        int fps = 60;
        
        std::string bitrate = "50M";
        std::string codec = "libx264";
        std::string extra_args = "-pix_fmt yuv420p -preset ultrafast";
        std::string vf_args = "vflip,colorspace=all=bt709:iall=bt470bg:fast=1";
        std::string audio_args = "-c:a aac -b:a 320k -ar 48000";
        
        float after_end_duration = 3.f;
        float fade_in = 1.f;
        float fade_out = 1.f;
        bool play_level_complete = true;

        bool ultrafast = true;

        void start();
        void stop();
        void handle_recording();
        void compile_command();
        void use_record_view();
        void use_window_view();
        void release_view();
        void fit_shader_layer();
        void with_window_view(geode::Function<void()> action);
        void draw_preview() { texture.draw_preview(); }
        void set_tick_rate(float tps) { tick_rate = tps > 0.f ? tps : 60.f; }
        
        bool isRecording() const { return is_recording.load(); }
        uint64_t frames() const { return frame_index; }

    private:
        Recorder() = default;

        std::atomic<bool> is_recording = false;
        bool record_view = false;
        bool shader_fitted = false;
        bool capture_started = false;
        uint64_t tick_index = 0;
        uint64_t frame_index = 0;
        uint64_t after_end_frames = 0;
        uint64_t after_end_frames_max = 0;
        float tick_rate = 60.f;
        
        std::string command;
        RenderTexture texture;
        std::vector<uint8_t> current_frame;
        bool frame_has_data = false;
        float frame_gain = 1.f;

        std::mutex lock;
        std::condition_variable cv;

        cocos2d::CCSize window_frame;

        void capture_frame(float gain);
        float fade_gain(bool ending) const;
        void apply_gain(std::vector<uint8_t>& frame, float gain) const;
        cocos2d::CCSize record_frame() const;
        
        #ifdef GEODE_IS_WINDOWS
        void startWindowsEncoder();
        #endif

        #if defined(GEODE_IS_ANDROID) || defined(GEODE_IS_MACOS)
        void startAndroidEncoder();
        #endif
    };
}