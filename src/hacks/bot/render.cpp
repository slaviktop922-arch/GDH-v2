#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/FMODAudioEngine.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/EditLevelLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/modify/CCDirector.hpp>
#include "../../core/recorder/recorder.hpp"
#include "../../core/recorder/log_overlay.hpp"

class $modify(PlayLayer) {
    struct Fields {
        ~Fields() {
            GDH::Recorder::get().stop();
        }
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        auto& recorder = GDH::Recorder::get();

        if (recorder.isRecording()) recorder.use_record_view();
        bool result = PlayLayer::init(level, dontCreateObjects);
        recorder.use_window_view();

        if (!result) return false;
        m_fields.self();

        if (!recorder.isRecording()) {
            auto time = geode::localtime(std::time(nullptr));
            recorder.videoName = fmt::format("{} {:%Y-%m-%d_%H-%M-%S}.mp4", m_level->m_levelName, time);
        }

        return true;
    }

    void setupHasCompleted() {
        auto& recorder = GDH::Recorder::get();

        if (recorder.isRecording()) recorder.use_record_view();
        PlayLayer::setupHasCompleted();
        recorder.use_window_view();

        if (recorder.isRecording() && recorder.hide_progress_bar) {
            if (m_percentageLabel) m_percentageLabel->setVisible(false);
            if (m_progressBar) m_progressBar->setVisible(false);
        }
    }

    void levelComplete() {
        auto& recorder = GDH::Recorder::get();
        bool testmode = m_isTestMode;
        if (recorder.isRecording()) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = testmode;
    }
};

class $modify(LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        auto& recorder = GDH::Recorder::get();
        
        if (!recorder.isRecording()) {
            auto time = geode::localtime(std::time(nullptr));
            recorder.videoName = fmt::format("{} {:%Y-%m-%d_%H-%M-%S}.mp4", m_level->m_levelName, time);
        }

        return true;
    }
};

class $modify(RenderEditLevelLayer, EditLevelLayer) {
    bool init(GJGameLevel *level) {
        if (!EditLevelLayer::init(level)) return false;

        auto& recorder = GDH::Recorder::get();
        
        if (!recorder.isRecording()) {
            auto time = geode::localtime(std::time(nullptr));
            recorder.videoName = fmt::format("{} {:%Y-%m-%d_%H-%M-%S}.mp4", m_level->m_levelName, time);
        }

        return true;
    }
};

class $modify(GJBaseGameLayer) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("GJBaseGameLayer::update", geode::Priority::Last); 
    }

    void update(float dt) {       
        auto& recorder = GDH::Recorder::get();
        recorder.handle_recording();

        GJBaseGameLayer::update(dt);

        if (recorder.isRecording() && recorder.hide_progress_bar) {
            if (auto pl = PlayLayer::get()) {
                if (pl->m_percentageLabel) pl->m_percentageLabel->setVisible(false);
                if (pl->m_progressBar) pl->m_progressBar->setVisible(false);
            }
        }
    }

    void createBackground(int background) {
        GDH::Recorder::get().with_window_view([this, background] {
            GJBaseGameLayer::createBackground(background);
        });
    }
};

class $modify(RecorderCCDirector, cocos2d::CCDirector) {
    void drawScene() {
        auto& recorder = GDH::Recorder::get();
        auto pl = PlayLayer::get();

        if (!recorder.isRecording() || !pl || pl->m_isPaused || !pl->m_started) {
            recorder.release_view();
            CCDirector::drawScene();
            return;
        }

        calculateDeltaTime();

        recorder.use_record_view();
        recorder.fit_shader_layer();

        if (!m_bPaused) m_pScheduler->update(m_fDeltaTime);
        if (m_pNextScene) setNextScene();

        recorder.use_window_view();
        recorder.draw_preview();
        LogOverlay::get().draw();

        m_pobOpenGLView->swapBuffers();
    }
};

class $modify(FMODAudioEngine) {
    int playEffect(std::string path, float speed, float unknown, float volume) {
        auto& recorder = GDH::Recorder::get();
        if (recorder.isRecording()) {
            if (path == "playSound_01.ogg")
                path = "";

            if (!recorder.play_level_complete && path == "endStart_02.ogg")
                path = "";
        }

        return FMODAudioEngine::playEffect(path, speed, unknown, volume);
    }
};

class $modify(UILayer) {
    void toggleMenuVisibility(bool visible) {        
        UILayer::toggleMenuVisibility(visible);

        if (GDH::Recorder::get().isRecording()) {
            this->m_pauseBtn->getNormalImage()->setVisible(false);

            for (auto child : this->getChildrenExt()) {                    
                if (geode::cast::typeinfo_cast<GJUINode*>(child)) {
                    static_cast<cocos2d::CCNode*>(child)->setVisible(false);
                }
            }
        }
    }
};