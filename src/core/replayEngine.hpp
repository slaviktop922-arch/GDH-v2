#pragma once
#include <Geode/Geode.hpp>
#include <asp/fs/Path.hpp>

enum state { disable, record, play, continue_mode };

struct physic_data
{
    uint64_t frame;
    float x;
    float y;
    double y_accel;
    bool isPlayer2;
};

struct input_data
{
    uint64_t frame;
    bool down;
    int button;
    bool isPlayer2;
};

struct restart_data
{
    uint64_t frame;
};

namespace GDH {
    class ReplayEngine {
    public:
        static ReplayEngine& get() {
            static ReplayEngine instance; 
            return instance;
        }

        ReplayEngine& operator=(const ReplayEngine&) = delete; 
        ReplayEngine(const ReplayEngine&) = delete;

        state mode = state::disable;
        std::string replay_name;
        bool legacyFrame = false;
        bool outOfMacro = false;
        bool intentionalDeath = false; // turns off by itself after the restart
        std::array<bool, 4> directions = {false, false, false, false}; // left and right (P1, P2)

        // replayEngine.cpp
        bool is_playing() { return mode == state::play || mode == state::continue_mode; }
        bool swap_controls();

        uint64_t get_frame();
        uint64_t get_frame_legacy();
        uint64_t get_current_frame() { return m_currentFrame; }
        void set_frame(uint64_t frame) { m_currentFrame = frame; }
        void inc_frame() { m_currentFrame++; }
        void set_legacy_frame(bool enabled);

        void lock_seed();
        int get_seed();
        void setupHacks(state newMode);

        // replay/macro.cpp
        std::string save(const std::string& replay_name);
        std::string load(const std::string& replay_name);
        std::string merge_macros(const std::string& player1, const std::string& player2, const std::string& output, bool removeP2FromP1 = false, bool removeP1FromP2 = false);
        std::string export_text();
        void import_text(const std::string& text);
        void clear();

        size_t get_actions_size() { return m_inputFrames.size(); }
        size_t get_current_index() { return m_inputIndex; }
        std::vector<physic_data>& get_physic_frames() { return m_physicFrames; }
        std::vector<input_data>& get_input_frames() { return m_inputFrames; }
        std::vector<restart_data>& get_restart_frames() { return m_restarts; }

        // replay/inputs.cpp
        void handle_button(bool down, int button, bool isPlayer1);
        void handle_commands(GJBaseGameLayer* self);
        void handle_update(GJBaseGameLayer* self);
        void customHandleButton(GJBaseGameLayer* self, bool down, PlayerButton button, bool player1);

        // replay/release.cpp
        void handle_directions(GJBaseGameLayer* self);
        void handle_release(GJBaseGameLayer* self);

        // replay/erasing.cpp
        void handle_start();
        void handle_respawn(GJBaseGameLayer* self, bool keepClicks);
        void handle_mode(GJBaseGameLayer* self);

        // replay/death.cpp
        bool is_restart();
        bool handle_restart();
        size_t get_restarts(uint64_t frame);
    private:
        struct MacroFile {
            float tps = 240.f;
            bool legacyFrame = true;
            int seed = 0;
            std::vector<physic_data> physic;
            std::vector<input_data> input;
            std::vector<restart_data> restarts;
        };

        ReplayEngine() = default;

        static std::string macroName(std::string name);
        static std::string readMacroFile(const asp::fs::Path& path, MacroFile& macro);
        static bool writeMacroFile(const asp::fs::Path& path, const MacroFile& macro);

        void set_tps(float tps);
        void playButton(GJBaseGameLayer* self, bool down, int button, bool isPlayer2);

        std::array<bool, 6> get_holding();
        std::array<bool, 6> get_pressed(GJBaseGameLayer* self);
        void handle_press(GJBaseGameLayer* self);
        void press_holding(GJBaseGameLayer* self);

        void handle_reset();
        void remove_actions(uint64_t currentFrame);

        std::vector<physic_data> m_physicFrames;
        size_t m_physicIndex = 0;

        std::vector<input_data> m_inputFrames;
        size_t m_inputIndex = 0;

        std::vector<restart_data> m_restarts;

        std::unordered_map<std::string, bool> m_savedHackStates;

        uint64_t m_currentFrame = 0;
        state m_lastMode = state::disable;
        int m_seed = 0;
    };
}