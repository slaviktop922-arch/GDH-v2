#include <Geode/Geode.hpp>
#include "../hacks_tab.hpp"
#include "../ui.hpp"
#include "../theme.hpp"
#include "../../../core/config.hpp"
#include "../../../core/gui.hpp"
#include "../../../core/replayEngine.hpp"
#include "../../../core/recorder/recorder.hpp"

class LabelInfoScheduler : public geode::Label {
public:
    void customUpdate(float dt) {
        auto& engine = GDH::ReplayEngine::get();
        
        this->setText(fmt::format(
            "Frame: {}{}\nReplay Size: {}/{}", 
            engine.get_frame(), 
            engine.legacyFrame ? " (legacy)" : "", 
            engine.get_current_index(), 
            engine.get_actions_size()
        ));
    }
};

class RecorderLayer : public geode::Popup {
protected:
    geode::TextInput* nameInput;
    geode::TextInput* widthInput;
    geode::TextInput* heightInput;
    geode::TextInput* fpsInput;
    geode::TextInput* bitrateInput;

    bool tryStartRecorder(asp::fs::PathView path) {
        auto& recorder = GDH::Recorder::get();
        Config::get().set<std::string>("recorder::path", path.string());
        recorder.start();
        return true;
    }

    bool init() {
        if (!geode::Popup::init(360.f, 300.f)) return false;
        GDH::UI::drawWindowBg(m_bgSprite);

        auto& recorder = GDH::Recorder::get();
        auto winSize = m_mainLayer->getContentSize();

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        auto title = GDH::UI::label("Recorder Settings");
        title->setPosition({winSize.width / 2, winSize.height - 16.f});
        title->setScale(0.7f);
        m_mainLayer->addChild(title);

        auto closeBtn = GDH::UI::iconButton("GDH_closeBtn.png"_spr, "GDH_closeGlyph.png"_spr);
        closeBtn->setScale(0.75f);
        this->setCloseButtonSpr(closeBtn);

        auto createLabel = [&menu](const std::string& text, const cocos2d::CCPoint& position, float scale = 0.6f) {
            auto label = GDH::UI::label(text);
            label->setAnchorPoint({0.f, 0.5f});
            label->setPosition(position);
            label->setScale(scale);
            menu->addChild(label);
            return label;
        };

        auto recordToggle = GDH::UI::toggler(0.8f,
            [this, &recorder](CCMenuItemToggler* sender) {
            auto pl = PlayLayer::get();
            recorder.enabled = !sender->isOn();

            if (pl && pl->m_hasCompletedLevel) {
                GDH::MaterialLayer(FLAlertLayer::create("Recorder", "Restart level to start recording", "OK"))->show();
                recorder.enabled = false;
                sender->toggle(true);
                return;
            }

            if (!recorder.enabled) {
                recorder.stop();
                return;
            }
            
            auto showError = [](const char* msg) {
                GDH::MaterialLayer(FLAlertLayer::create("Recorder", msg, "OK"))->show();
            };

            std::string question =
                "Do you want to set a custom directory to save the showcase?\n\n"
                "Yes - Select folder manually\n"
                "No  - Keep the default directory";

            auto popup = geode::createQuickPopup(
                "Recorder",
                question,
                "No", "Yes",
                [&](auto, bool btn2) {
                    if (btn2) {
                        geode::async::spawn(
                            geode::utils::file::pick(
                                geode::utils::file::PickMode::OpenFolder, {}
                            ),
                            [&](geode::utils::file::PickResult res) {
                                if (!res) return;
                                auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                                if (!pathOpt) return;
                                tryStartRecorder(*pathOpt);
                            }
                        );
                    } else {
                        tryStartRecorder(getFolderShowcasesPath());
                    }
                }
            );

            GDH::MaterialLayer(popup);
        });
        
        recordToggle->toggle(recorder.enabled);
        recordToggle->setPosition({45.f, 250.f});
        menu->addChild(recordToggle);
        
        createLabel("Record", {recordToggle->getPositionX() - 10.f + recordToggle->getScaledContentWidth(), recordToggle->getPositionY()}, 0.7f);

        auto includeAudioToggle = GDH::UI::toggler(0.8f,
            [this, &recorder](CCMenuItemToggler* sender) {
                recorder.record_audio = !sender->isOn();
            });
        
        includeAudioToggle->toggle(recorder.record_audio);
        includeAudioToggle->setPosition({153.f, 250.f});
        menu->addChild(includeAudioToggle);
        
        createLabel("Audio", {includeAudioToggle->getPositionX() - 10.f + includeAudioToggle->getScaledContentWidth(), includeAudioToggle->getPositionY()}, 0.7f);

        auto hideProgressToggle = GDH::UI::toggler(0.8f,
            [this, &recorder](CCMenuItemToggler* sender) {
                GDH::Recorder::get().hide_progress_bar = !sender->isOn();
            });
        hideProgressToggle->toggle(recorder.ultrafast);
        hideProgressToggle->setPosition({75.f, 225.f});
        menu->addChild(hideProgressToggle);

        createLabel("Hide Progress", {hideProgressToggle->getPositionX() - 10.f + hideProgressToggle->getScaledContentWidth(), hideProgressToggle->getPositionY()}, 0.7f);

        auto ultraFastToggle = GDH::UI::toggler(0.8f,
            [this, &recorder](CCMenuItemToggler* sender) {
            recorder.ultrafast = !sender->isOn();
        });
        ultraFastToggle->toggle(recorder.ultrafast);
        ultraFastToggle->setPosition({260.f, 250.f});
        menu->addChild(ultraFastToggle);
        
        createLabel("Ultrafast", {ultraFastToggle->getPositionX() - 10.f + ultraFastToggle->getScaledContentWidth(), ultraFastToggle->getPositionY()}, 0.7f);

        auto noRewindToggle = GDH::UI::toggler(0.8f,
            [&recorder](CCMenuItemToggler* sender) {
                recorder.no_rewind_on_restart = !sender->isOn();
            });
        noRewindToggle->toggle(recorder.no_rewind_on_restart);
        noRewindToggle->setPosition({220.f, 225.f});
        menu->addChild(noRewindToggle);
        createLabel("No Rewind", {noRewindToggle->getPositionX() - 10.f + noRewindToggle->getScaledContentWidth(), noRewindToggle->getPositionY()}, 0.7f);

        createLabel("Video Name:", {30.f, 195.f});
        nameInput = geode::TextInput::create(170.f, "video_name", "GoogleSans.fnt"_spr);
        nameInput->setPosition({245.f, 195.f});
        nameInput->setString(recorder.videoName);
        nameInput->setFilter("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.");
        nameInput->setCallback([&recorder](const std::string& text) { recorder.videoName = text; });
        menu->addChild(nameInput);

        createLabel("Resolution / FPS:", {30.f, 160.f});

        widthInput = geode::TextInput::create(45.f, "W", "GoogleSans.fnt"_spr);
        widthInput->setPosition({182.f, 160.f});
        widthInput->setString(std::to_string(recorder.width));
        widthInput->setFilter("1234567890");
        widthInput->setCallback([&recorder](const std::string& text) { 
            auto value = geode::utils::numFromString<int>(text);
            if (!value.isErr()) recorder.width = value.unwrap();
        });
        menu->addChild(widthInput);

        createLabel("x", {210.f, 160.f}, 0.5f);

        heightInput = geode::TextInput::create(45.f, "H", "GoogleSans.fnt"_spr);
        heightInput->setPosition({240.f, 160.f});
        heightInput->setString(std::to_string(recorder.height));
        heightInput->setFilter("1234567890");
        heightInput->setCallback([&recorder](const std::string& text) { 
            auto value = geode::utils::numFromString<int>(text);
            if (!value.isErr()) recorder.height = value.unwrap();
        });
        menu->addChild(heightInput);

        createLabel("@", {267.f, 160.f}, 0.5f);

        fpsInput = geode::TextInput::create(40.f, "FPS", "GoogleSans.fnt"_spr);
        fpsInput->setPosition({300.f, 160.f});
        fpsInput->setString(std::to_string(recorder.fps));
        fpsInput->setFilter("1234567890");
        fpsInput->setCallback([&recorder](const std::string& text) { 
            auto value = geode::utils::numFromString<int>(text);
            if (!value.isErr()) recorder.fps = value.unwrap();
        });
        menu->addChild(fpsInput);

        createLabel("Bitrate:", {30.f, 125.f});
        bitrateInput = geode::TextInput::create(80.f, "e.g. 50M", "GoogleSans.fnt"_spr);
        bitrateInput->setPosition({200.f, 125.f});
        bitrateInput->setFilter("0123456789MKmk");
        bitrateInput->setString(recorder.bitrate);
        bitrateInput->setCallback([&recorder](const std::string& text) { recorder.bitrate = text; });
        menu->addChild(bitrateInput);

        createLabel("Music %:", {30.f, 90.f});
        auto musicVolumeInput = geode::TextInput::create(45.f, "100", "GoogleSans.fnt"_spr);
        musicVolumeInput->setPosition({105.f, 90.f});
        musicVolumeInput->setString(std::to_string(recorder.music_volume));
        musicVolumeInput->setFilter("0123456789");
        musicVolumeInput->setCallback([&recorder](const std::string& text) {
            auto value = geode::utils::numFromString<int>(text);
            if (!value.isErr()) recorder.music_volume = std::clamp(value.unwrap(), 0, 100);
        });
        menu->addChild(musicVolumeInput);

        createLabel("SFX %:", {140.f, 90.f});
        auto sfxVolumeInput = geode::TextInput::create(45.f, "100", "GoogleSans.fnt"_spr);
        sfxVolumeInput->setPosition({210.f, 90.f});
        sfxVolumeInput->setString(std::to_string(recorder.sfx_volume));
        sfxVolumeInput->setFilter("0123456789");
        sfxVolumeInput->setCallback([&recorder](const std::string& text) {
            auto value = geode::utils::numFromString<int>(text);
            if (!value.isErr()) recorder.sfx_volume = std::clamp(value.unwrap(), 0, 100);
        });
        menu->addChild(sfxVolumeInput);

        createLabel("After sec:", {240.f, 90.f});
        auto afterEndInput = geode::TextInput::create(40.f, "3", "GoogleSans.fnt"_spr);
        afterEndInput->setPosition({322.f, 90.f});
        afterEndInput->setString(fmt::format("{:.1f}", recorder.after_end_duration));
        afterEndInput->setFilter("0123456789.");
        afterEndInput->setCallback([&recorder](const std::string& text) {
            auto value = geode::utils::numFromString<float>(text);
            if (!value.isErr()) recorder.after_end_duration = std::clamp(value.unwrap(), 0.f, 600.f);
        });
        menu->addChild(afterEndInput);

        createLabel("Fade In:", {25.f, 57.f}, 0.5f);
        auto fadeInInput = geode::TextInput::create(40.f, "0", "GoogleSans.fnt"_spr);
        fadeInInput->setPosition({95.f, 57.f});
        fadeInInput->setString(fmt::format("{:.1f}", recorder.fade_in));
        fadeInInput->setFilter("0123456789.");
        fadeInInput->setCallback([&recorder](const std::string& text) {
            auto value = geode::utils::numFromString<float>(text);
            if (!value.isErr()) recorder.fade_in = std::clamp(value.unwrap(), 0.f, 60.f);
        });
        menu->addChild(fadeInInput);

        createLabel("Fade Out:", {140.f, 57.f}, 0.5f);
        auto fadeOutInput = geode::TextInput::create(40.f, "0", "GoogleSans.fnt"_spr);
        fadeOutInput->setPosition({210.f, 57.f});
        fadeOutInput->setString(fmt::format("{:.1f}", recorder.fade_out));
        fadeOutInput->setFilter("0123456789.");
        fadeOutInput->setCallback([&recorder](const std::string& text) {
            auto value = geode::utils::numFromString<float>(text);
            if (!value.isErr()) recorder.fade_out = std::clamp(value.unwrap(), 0.f, 60.f);
        });
        menu->addChild(fadeOutInput);

        createLabel("Win Sound", {250.f, 57.f}, 0.5f);
        auto levelSoundToggle = GDH::UI::toggler(0.7f,
            [&recorder](CCMenuItemToggler* sender) {
                recorder.play_level_complete = !sender->isOn();
            });
        levelSoundToggle->toggle(recorder.play_level_complete);
        levelSoundToggle->setPosition({320.f, 57.f});
        menu->addChild(levelSoundToggle);

        auto createPresetBtn = [this, &recorder](const std::string& text, float x, int w, int h, int fps, const std::string& bitrate) {
            auto spr = RoundButton::create(text.c_str(), 45, 25.f, 0.4f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [this, &recorder, w, h, fps, bitrate](auto) {
                recorder.width = w;
                recorder.height = h;
                recorder.fps = fps;
                recorder.bitrate = bitrate;

                widthInput->setString(std::to_string(w));
                heightInput->setString(std::to_string(h));
                fpsInput->setString(std::to_string(fps));
                bitrateInput->setString(bitrate);
            });
            btn->setPosition({x, 27.f});
            return btn;
        };

        menu->addChild(createPresetBtn("HD", 60.f, 1280, 720, 60, "25M"));
        menu->addChild(createPresetBtn("FULL HD", 140.f, 1920, 1080, 60, "50M"));
        menu->addChild(createPresetBtn("2K", 220.f, 2560, 1440, 60, "70M"));
        menu->addChild(createPresetBtn("4K", 300.f, 3840, 2160, 60, "80M"));

        GDH::UI::drawInputBg(nameInput);
        GDH::UI::drawInputBg(widthInput);
        GDH::UI::drawInputBg(heightInput);
        GDH::UI::drawInputBg(fpsInput);
        GDH::UI::drawInputBg(bitrateInput);
        GDH::UI::drawInputBg(musicVolumeInput);
        GDH::UI::drawInputBg(sfxVolumeInput);
        GDH::UI::drawInputBg(afterEndInput);
        GDH::UI::drawInputBg(fadeInInput);
        GDH::UI::drawInputBg(fadeOutInput);

        return true;
    }
public:
    static RecorderLayer* create() {
        auto ret = new RecorderLayer();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class ReplaySelectLayer : public geode::Popup {
protected:
    geode::TextInput* input = nullptr;
    geode::Function<void(const std::string&)> m_callback;
    ScrollLayer* m_scroll = nullptr;
    std::vector<asp::fs::Path> m_macros;

    void refreshList(const std::string& search) {
        auto content = m_scroll->m_contentLayer;
        content->removeAllChildren();

        content->addChild(CCNode::create());

        auto query = geode::utils::string::toLower(search);

        for (const auto& macroPath : m_macros) {
            auto macroName = std::string(macroPath.stem().value_or(""));
            if (!query.empty() && !geode::utils::string::contains(geode::utils::string::toLower(macroName), query)) {
                continue;
            }

            auto menu = CCMenu::create();
            menu->setContentSize({600.f, 25.f});

            auto btnSprite = RoundButton::create(macroName.c_str(), 180, 26.f, 0.5f);
            auto btn = CCMenuItemExt::createSpriteExtra(btnSprite, [this, macroPath](auto) {
                auto name = std::string(macroPath.stem().value_or(""));

                if (m_callback) {
                    m_callback(name);
                } else {
                    auto& engine = GDH::ReplayEngine::get();
                    engine.replay_name = name;
                    if (input) input->setString(name);
                }

                this->m_closeBtn->activate();
            });

            btn->setPosition({300.f, 12.5f});
            menu->addChild(btn);
            content->addChild(menu);
        }

        content->addChild(CCNode::create());

        content->updateLayout();
        m_scroll->updateLayout();
        m_scroll->moveToTop();
    }

    bool init() {
        if (!geode::Popup::init(300.f, 280.f)) return false;
        GDH::UI::drawWindowBg(m_bgSprite);

        auto winSize = m_mainLayer->getContentSize();

        auto title = GDH::UI::label("Select Replay");
        title->setPosition({winSize.width / 2, winSize.height - 18.f});
        title->setScale(0.7f);
        m_mainLayer->addChild(title);

        auto closeBtn = GDH::UI::iconButton("GDH_closeBtn.png"_spr, "GDH_closeGlyph.png"_spr);
        closeBtn->setScale(0.75f);
        this->setCloseButtonSpr(closeBtn);

        auto search = geode::TextInput::create({220.f, 32.f}, "Search macros...", "GoogleSans.fnt"_spr);
        GDH::UI::drawInputBg(search);
        search->setPosition({winSize.width / 2, winSize.height - 55.f});
        search->setCallback([this](const std::string& text) {
            this->refreshList(text);
        });
        m_mainLayer->addChild(search);

        m_scroll = ScrollLayer::create({600.f, 190.f});
        m_scroll->setPosition({winSize.width / 2, winSize.height / 2 - 35.f});
        m_scroll->m_contentLayer->setLayout(
            ColumnLayout::create()
                ->setAutoScale(false)
                ->setAxisReverse(true)
                ->setAutoGrowAxis(true)
                ->setGap(5.f)
        );
        m_mainLayer->addChild(m_scroll);

        if (Config::get().get<bool>("ui.show_scrollbars", true)) {
            auto scrollbar = geode::Scrollbar::create(m_scroll, geode::Scrollbar::Style::Geode);
            scrollbar->setAnchorPoint({0.5f, 0.5f});
            scrollbar->setPosition({winSize.width - 8.f, m_scroll->getPositionY()});
            m_mainLayer->addChild(scrollbar);
        }

        if (auto it = asp::fs::iterDir(getFolderMacroPath())) {
            for (auto entry : it.unwrap()) {
                if (entry.isErr()) continue;
                const auto& file = entry.unwrap();
                if (file.isFile() && file.path.extension() == "re4") {
                    m_macros.push_back(file.path);
                }
            }
        }

        refreshList("");
        return true;
    }
public:
    static ReplaySelectLayer* create(geode::TextInput* textInput) {
        auto ret = new ReplaySelectLayer();
        if (ret->init()) { ret->autorelease(); ret->input = textInput; return ret; }
        delete ret;
        return nullptr;
    }

    static ReplaySelectLayer* create(geode::Function<void(const std::string&)> callback) {
        auto ret = new ReplaySelectLayer();
        if (ret->init()) { ret->autorelease(); ret->m_callback = std::move(callback); return ret; }
        delete ret;
        return nullptr;
    }
};

class MergeMacroLayer : public geode::Popup {
protected:
    geode::TextInput* p1Input = nullptr;
    geode::TextInput* p2Input = nullptr;
    geode::TextInput* outputInput = nullptr;
    bool m_cleanP2FromP1 = false;
    bool m_cleanP1FromP2 = false;

    bool init() {
        if (!geode::Popup::init(360.f, 200.f)) return false;
        GDH::UI::drawWindowBg(m_bgSprite);

        auto winSize = m_mainLayer->getContentSize();

        auto title = GDH::UI::label("Merge Macros");
        title->setPosition({winSize.width / 2, winSize.height - 16.f});
        title->setScale(0.7f);
        m_mainLayer->addChild(title);

        auto closeBtn = GDH::UI::iconButton("GDH_closeBtn.png"_spr, "GDH_closeGlyph.png"_spr);
        closeBtn->setScale(0.75f);
        this->setCloseButtonSpr(closeBtn);

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_mainLayer->addChild(menu);

        auto createLabel = [&menu](const std::string& text, const cocos2d::CCPoint& position, float scale = 0.6f) {
            auto label = GDH::UI::label(text);
            label->setAnchorPoint({0.f, 0.5f});
            label->setPosition(position);
            label->setScale(scale);
            menu->addChild(label);
        };

        auto createInput = [&menu](float width, const std::string& placeholder, float x, float y) {
            auto input = geode::TextInput::create(width, placeholder, "GoogleSans.fnt"_spr);
            input->setPosition({x, y});
            GDH::UI::drawInputBg(input);
            menu->addChild(input);
            return input;
        };

        createLabel("P1:", {15.f, 150.f}, 0.5f);
        p1Input = createInput(130.f, "player 1 macro", 105.f, 150.f);

        auto cleanP2Toggle = GDH::UI::toggler(0.7f,
            [this](CCMenuItemToggler* sender) {
                m_cleanP2FromP1 = !sender->isOn();
            });
        cleanP2Toggle->toggle(m_cleanP2FromP1);
        cleanP2Toggle->setPosition({255.f, 150.f});
        menu->addChild(cleanP2Toggle);
        createLabel("Force clean P2", {275.f, 150.f}, 0.45f);

        createLabel("P2:", {15.f, 115.f}, 0.5f);
        p2Input = createInput(130.f, "player 2 macro", 105.f, 115.f);

        auto cleanP1Toggle = GDH::UI::toggler(0.7f,
            [this](CCMenuItemToggler* sender) {
                m_cleanP1FromP2 = !sender->isOn();
            });
        cleanP1Toggle->toggle(m_cleanP1FromP2);
        cleanP1Toggle->setPosition({255.f, 115.f});
        menu->addChild(cleanP1Toggle);
        createLabel("Force clean P1", {275.f, 115.f}, 0.45f);

        createLabel("Output:", {15.f, 78.f}, 0.5f);
        outputInput = createInput(220.f, "merged macro", 180.f, 78.f);

        auto pickP1 = RoundButton::create("Pick", 40, 22.f, 0.4f);
        auto pickP1Btn = CCMenuItemExt::createSpriteExtra(pickP1, [this](auto) {
            if (auto picker = ReplaySelectLayer::create([this](const std::string& name) {
                p1Input->setString(name);
            })) {
                picker->show();
            }
        });
        pickP1Btn->setPosition({205.f, 150.f});
        menu->addChild(pickP1Btn);

        auto pickP2 = RoundButton::create("Pick", 40, 22.f, 0.4f);
        auto pickP2Btn = CCMenuItemExt::createSpriteExtra(pickP2, [this](auto) {
            if (auto picker = ReplaySelectLayer::create([this](const std::string& name) {
                p2Input->setString(name);
            })) {
                picker->show();
            }
        });
        pickP2Btn->setPosition({205.f, 115.f});
        menu->addChild(pickP2Btn);

        auto hint = GDH::UI::label("P1 must be P1-only, P2 must be P2-only. Force clean or clean in the editor");
        hint->setPosition({winSize.width / 2, 55.f});
        hint->setScale(0.28f);
        hint->setOpacity(150);
        menu->addChild(hint);

        auto mergeSpr = RoundButton::create("Merge", 80, 26.f, 0.5f);
        auto mergeBtn = CCMenuItemExt::createSpriteExtra(mergeSpr, [this](auto) {
            auto result = GDH::ReplayEngine::get().merge_macros(
                p1Input->getString(),
                p2Input->getString(),
                outputInput->getString(),
                m_cleanP2FromP1,
                m_cleanP1FromP2
            );

            GDH::MaterialLayer(FLAlertLayer::create("Merge Macros", result.c_str(), "OK"))->show();

            if (result.rfind("Merged", 0) == 0) {
                this->m_closeBtn->activate();
            }
        });
        mergeBtn->setPosition({winSize.width / 2, 30.f});
        menu->addChild(mergeBtn);

        return true;
    }

public:
    static MergeMacroLayer* create() {
        auto ret = new MergeMacroLayer();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

class MacroEditorLayer : public geode::Popup {
protected:
    static const int page_size = 6;

    struct SavedState {
        int tab = 1;
        int page = 0;
        uint64_t frame = 0;
        bool hasFrame = false;
    };

    static SavedState& savedState() {
        static SavedState state;
        return state;
    }

    int m_frameType = 1;
    int m_selectedIndex = -1;
    int m_page = 0;
    uint64_t m_restoreFrame = 0;
    bool m_restoreSelection = false;
    bool m_toolsOpen = false;
    std::string m_shiftValue = "0";
    std::string m_goToValue = "";
    cocos2d::CCNode* m_contentLayer = nullptr;

    bool init() {
        if (!geode::Popup::init(410.f, 300.f)) return false;
        GDH::UI::drawWindowBg(m_bgSprite);

        auto closeBtn = GDH::UI::iconButton("GDH_closeBtn.png"_spr, "GDH_closeGlyph.png"_spr);
        closeBtn->setScale(0.75f);
        this->setCloseButtonSpr(closeBtn);

        m_contentLayer = cocos2d::CCNode::create();
        m_contentLayer->setContentSize(m_mainLayer->getContentSize());
        m_mainLayer->addChild(m_contentLayer);

        auto& state = savedState();
        m_frameType = state.tab;
        m_page = state.page;
        m_restoreFrame = state.frame;
        m_restoreSelection = state.hasFrame;

        auto frame = GDH::ReplayEngine::get().get_frame();
        if (frame > 0) m_goToValue = std::to_string(frame);

        refresh();
        return true;
    }

    template <typename Frames>
    static int pageCount(const Frames& frames) {
        return std::max(1, (int)((frames.size() + page_size - 1) / page_size));
    }

    template <typename Frames>
    void insertAtCurrentFrame(Frames& frames, typename Frames::value_type action) {
        action.frame = GDH::ReplayEngine::get().get_frame();

        if (m_selectedIndex >= 0 && m_selectedIndex < (int)frames.size()) {
            action.isPlayer2 = frames[m_selectedIndex].isPlayer2;
        }

        auto pos = std::upper_bound(frames.begin(), frames.end(), action.frame, [](uint64_t frame, const auto& item) {
            return frame < item.frame;
        });

        m_selectedIndex = static_cast<int>(pos - frames.begin());
        frames.insert(pos, action);
        m_page = m_selectedIndex / page_size;
    }

    template <typename Frames>
    void restoreSavedFrame(Frames& frames) {
        if (!m_restoreSelection) return;

        m_restoreSelection = false;
        if (frames.empty()) return;

        auto it = std::lower_bound(frames.begin(), frames.end(), m_restoreFrame, [](const auto& item, uint64_t frame) {
            return item.frame < frame;
        });

        if (it == frames.end()) --it;

        m_selectedIndex = static_cast<int>(it - frames.begin());
        m_page = m_selectedIndex / page_size;
    }

    template <typename Frames>
    void saveState(const Frames& frames) {
        auto& state = savedState();
        state.tab = m_frameType;
        state.page = m_page;

        if (m_selectedIndex >= 0 && m_selectedIndex < (int)frames.size()) {
            state.frame = frames[m_selectedIndex].frame;
            state.hasFrame = true;
        } else {
            state.hasFrame = false;
        }
    }

    template <typename Func>
    void forPlayerFrames(Func&& func) {
        auto& engine = GDH::ReplayEngine::get();
        if (m_frameType == 0) {
            func(engine.get_physic_frames());
        } else {
            func(engine.get_input_frames());
        }
    }

    template <typename Func>
    void forCurrentFrames(Func&& func) {
        if (m_frameType == 2) func(GDH::ReplayEngine::get().get_restart_frames());
        else forPlayerFrames(func);
    }

    void refresh() {
        m_contentLayer->removeAllChildren();

        auto& engine = GDH::ReplayEngine::get();

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        m_contentLayer->addChild(menu);

        const char* typeNames[] = { "Physic Frames", "Input Frames", "Restarts" };

        auto typeLeftArrow = GDH::UI::icon("GDH_arrow.png"_spr, GDH::Theme::get().accent);
        typeLeftArrow->setScale(0.55f);
        auto typeLeftBtn = CCMenuItemExt::createSpriteExtra(typeLeftArrow, [this](auto) {
            m_frameType = (m_frameType + 2) % 3;
            m_selectedIndex = -1;
            m_page = 0;
            refresh();
        });
        typeLeftBtn->setPosition({25.f, 275.f});
        menu->addChild(typeLeftBtn);

        auto typeLabel = GDH::UI::label(typeNames[m_frameType]);
        typeLabel->setScale(0.5f);
        typeLabel->setPosition({100.f, 275.f});
        menu->addChild(typeLabel);

        auto typeRightArrow = GDH::UI::icon("GDH_arrow.png"_spr, GDH::Theme::get().accent);
        typeRightArrow->setScale(0.55f);
        typeRightArrow->setFlipX(true);
        auto typeRightBtn = CCMenuItemExt::createSpriteExtra(typeRightArrow, [this](auto) {
            m_frameType = (m_frameType + 1) % 3;
            m_selectedIndex = -1;
            m_page = 0;
            refresh();
        });
        typeRightBtn->setPosition({175.f, 275.f});
        menu->addChild(typeRightBtn);

        auto toolsSpr = RoundButton::create(m_toolsOpen ? "Back" : "Tools", 50, 22.f, 0.4f);
        auto toolsBtn = CCMenuItemExt::createSpriteExtra(toolsSpr, [this](auto) {
            m_toolsOpen = !m_toolsOpen;
            refresh();
        });
        toolsBtn->setPosition({245.f, 275.f});
        menu->addChild(toolsBtn);

        savedState().tab = m_frameType;
        savedState().page = m_page;

        if (m_toolsOpen) {
            buildToolsPage(menu);
        } else if (m_frameType == 0) {
            buildPhysicPage(menu, engine);
        } else if (m_frameType == 1) {
            buildInputPage(menu, engine);
        } else {
            buildRestartPage(menu, engine);
        }
    }

    geode::TextInput* createStyledInput(float width, const std::string& placeholder, const std::string& value, const std::string& filter, float x, float y, geode::Function<void(const std::string&)> cb) {
        auto input = geode::TextInput::create(width, placeholder, "GoogleSans.fnt"_spr);
        GDH::UI::drawInputBg(input);
        input->setPosition({x, y});
        input->setString(value);
        if (!filter.empty()) input->setFilter(filter);
        input->setCallback(std::move(cb));
        m_contentLayer->addChild(input);
        return input;
    }

    void buildToolsPage(CCMenu* menu) {
        auto addButton = [&](const std::string& text, float x, float y, float width, geode::Function<void()> action) {
            auto spr = RoundButton::create(text.c_str(), width, 24.f, 0.45f);
            auto btn = CCMenuItemExt::createSpriteExtra(spr, [action = std::move(action)](auto) mutable {
                action();
            });
            btn->setPosition({x, y});
            menu->addChild(btn);
        };

        addButton("Sort by Frame", 105.f, 235.f, 130.f, [this] {
            forCurrentFrames([](auto& frames) {
                std::stable_sort(frames.begin(), frames.end(), [](const auto& left, const auto& right) {
                    return left.frame < right.frame;
                });
            });
            m_selectedIndex = -1;
            refresh();
        });

        if (m_frameType != 2) {
            addButton("Flip P1/P2", 275.f, 235.f, 120.f, [this] {
                forPlayerFrames([](auto& frames) {
                    for (auto& frame : frames) frame.isPlayer2 = !frame.isPlayer2;
                });
                m_selectedIndex = -1;
                refresh();
            });

            addButton("Delete P1", 105.f, 205.f, 120.f, [this] {
                forPlayerFrames([](auto& frames) {
                    std::erase_if(frames, [](const auto& frame) { return !frame.isPlayer2; });
                });
                m_selectedIndex = -1;
                refresh();
            });

            addButton("Delete P2", 275.f, 205.f, 120.f, [this] {
                forPlayerFrames([](auto& frames) {
                    std::erase_if(frames, [](const auto& frame) { return frame.isPlayer2; });
                });
                m_selectedIndex = -1;
                refresh();
            });
        }

        if (m_frameType == 1) {
            addButton("Import Plain Text", 105.f, 25.f, 130.f, [this] {
                geode::async::spawn(
                    geode::utils::file::pick(
                        geode::utils::file::PickMode::OpenFile,
                        geode::utils::file::FilePickOptions{
                            .filters = { { "Text File", { "*.txt" } } }
                        }
                    ),
                    [this](geode::utils::file::PickResult res) {
                        if (!res) return;
                        auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                        if (!pathOpt) return;

                        auto fileRes = geode::utils::file::readString(*pathOpt);
                        if (!fileRes) {
                            GDH::MaterialLayer(FLAlertLayer::create("Import", "Failed to open file", "OK"))->show();
                            return;
                        }

                        GDH::ReplayEngine::get().import_text(*fileRes);

                        m_frameType = 1;
                        m_toolsOpen = false;
                        m_selectedIndex = -1;
                        m_page = 0;
                        refresh();

                        GDH::MaterialLayer(FLAlertLayer::create("Import", "Macro imported successfully!", "OK"))->show();
                    }
                );
            });

            addButton("Export Plain Text", 275.f, 25.f, 120.f, [] {
                geode::async::spawn(
                    geode::utils::file::pick(
                        geode::utils::file::PickMode::SaveFile,
                        geode::utils::file::FilePickOptions{
                            .defaultPath = getFolderMacroPath() / "macro.txt",
                            .filters = { { "Text File", { "*.txt" } } }
                        }
                    ),
                    [](geode::utils::file::PickResult res) {
                        if (!res) return;
                        auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                        if (!pathOpt) return;

                        if (!geode::utils::file::writeString(*pathOpt, GDH::ReplayEngine::get().export_text())) {
                            GDH::MaterialLayer(FLAlertLayer::create("Export", "Failed to write file", "OK"))->show();
                            return;
                        }

                        GDH::MaterialLayer(FLAlertLayer::create("Export", "Macro exported successfully!", "OK"))->show();
                    }
                );
            });

            addButton("Flip Push/Release", 190.f, 60.f, 150.f, [this] {
                for (auto& frame : GDH::ReplayEngine::get().get_input_frames()) {
                    frame.down = !frame.down;
                }
                refresh();
            });
        }

        auto shiftLabel = GDH::UI::label("Shift:");
        shiftLabel->setAnchorPoint({0.f, 0.5f});
        shiftLabel->setScale(0.5f);
        shiftLabel->setPosition({90.f, 130.f});
        menu->addChild(shiftLabel);

        createStyledInput(90.f, "0", m_shiftValue, "-0123456789", 175.f, 130.f, [this](const std::string& text) {
            m_shiftValue = text;
        });

        addButton("Apply", 275.f, 130.f, 80.f, [this] {
            auto offset = geode::utils::numFromString<int>(m_shiftValue);
            if (offset.isErr()) return;

            int64_t delta = offset.unwrap();
            forCurrentFrames([delta](auto& frames) {
                for (auto& frame : frames) {
                    int64_t shifted = static_cast<int64_t>(frame.frame) + delta;
                    frame.frame = static_cast<uint64_t>(std::max<int64_t>(0, shifted));
                }
            });

            m_selectedIndex = -1;
            refresh();
        });
    }

    void buildPhysicPage(CCMenu* menu, GDH::ReplayEngine& engine) {
        auto& frames = engine.get_physic_frames();
        restoreSavedFrame(frames);

        if (frames.empty()) m_selectedIndex = -1;
        else if (m_selectedIndex >= (int)frames.size()) m_selectedIndex = (int)frames.size() - 1;

        int totalPages = pageCount(frames);
        m_page = std::clamp(m_page, 0, totalPages - 1);

        if (!frames.empty()) {
            auto headerLabel = GDH::UI::label("Sel                    Frame                    Player                          X                                       Y                             YAccel");
            headerLabel->setAnchorPoint({0.f, 0.5f});
            headerLabel->setScale(0.4f);
            headerLabel->setPosition({25.f, 253.f});
            headerLabel->setColor(GDH::Theme::mix(GDH::Theme::get().text, GDH::Theme::get().frame, 0.3f));
            menu->addChild(headerLabel);
        }

        int base = m_page * page_size;

        for (int row = 0; row < page_size; row++) {
            int idx = base + row;
            if (idx >= (int)frames.size()) break;
            auto& frame = frames[idx];
            bool isSel = (idx == m_selectedIndex);

            float rowY = 230.f - (row * 35.f);

            auto rowMenu = CCMenu::create();
            rowMenu->setContentSize({430.f, 30.f});
            rowMenu->setPosition({15.f, rowY});
            rowMenu->setAnchorPoint({0.f, 0.5f});
            rowMenu->setLayout(
                RowLayout::create()
                    ->setAxisAlignment(AxisAlignment::Start)
                    ->setCrossAxisAlignment(AxisAlignment::Center)
                    ->setGap(8.f)
            );

            auto selSpr = RoundButton::create(">", 18, 22.f, 0.4f, isSel);
            auto selBtn = CCMenuItemExt::createSpriteExtra(selSpr, [this, idx](auto) {
                m_selectedIndex = idx;
                refresh();
            });
            rowMenu->addChild(selBtn);

            auto frameInput = createStyledInput(55.f, "Frame", std::to_string(frame.frame), "0123456789", 0, 0, [&frame](const std::string& text) {
                if (auto val = geode::utils::numFromString<int>(text)) frame.frame = static_cast<uint64_t>(val.unwrap());
            });

            frameInput->removeFromParent();
            rowMenu->addChild(frameInput);

            auto pBtnSpr = RoundButton::create(frame.isPlayer2 ? "P2" : "P1", 24, 22.f, 0.4f);
            auto pBtn = CCMenuItemExt::createSpriteExtra(pBtnSpr, [this, &frame](auto) {
                frame.isPlayer2 = !frame.isPlayer2;
                refresh();
            });
            rowMenu->addChild(pBtn);

            auto xInput = createStyledInput(70.f, "X", fmt::format("{:.6f}", frame.x), "-0123456789.", 0, 0, [&frame](const std::string& text) {
                if (auto val = geode::utils::numFromString<float>(text)) frame.x = val.unwrap();
            });
            xInput->removeFromParent();
            rowMenu->addChild(xInput);

            auto yInput = createStyledInput(70.f, "Y", fmt::format("{:.6f}", frame.y), "-0123456789.", 0, 0, [&frame](const std::string& text) {
                if (auto val = geode::utils::numFromString<float>(text)) frame.y = val.unwrap();
            });
            yInput->removeFromParent();
            rowMenu->addChild(yInput);

            auto yAccelInput = createStyledInput(70.f, "YAccel", fmt::format("{:.6f}", frame.y_accel), "-0123456789.", 0, 0, [&frame](const std::string& text) {
                if (auto val = geode::utils::numFromString<double>(text)) frame.y_accel = static_cast<double>(val.unwrap());
            });
            yAccelInput->removeFromParent();
            rowMenu->addChild(yAccelInput);

            rowMenu->updateLayout();
            m_contentLayer->addChild(rowMenu);
        }

        if (frames.empty()) {
            auto emptyLabel = GDH::UI::label("No physic frames");
            emptyLabel->setScale(0.45f);
            emptyLabel->setOpacity(120);
            emptyLabel->setPosition({205.f, 150.f});
            menu->addChild(emptyLabel);
        }

        buildBottomControls(menu, frames, [this, &frames]() {
            physic_data newFrame{};
            insertAtCurrentFrame(frames, newFrame);
        });

        saveState(frames);
    }

    void buildInputPage(CCMenu* menu, GDH::ReplayEngine& engine) {
        auto& frames = engine.get_input_frames();
        restoreSavedFrame(frames);

        if (frames.empty()) m_selectedIndex = -1;
        else if (m_selectedIndex >= (int)frames.size()) m_selectedIndex = (int)frames.size() - 1;

        int totalPages = pageCount(frames);
        m_page = std::clamp(m_page, 0, totalPages - 1);

        if (!frames.empty()) {
            auto headerLabel = GDH::UI::label("Sel                         Frame                         Player                            Button                               Action");
            headerLabel->setAnchorPoint({0.f, 0.5f});
            headerLabel->setScale(0.4f);
            headerLabel->setPosition({25.f, 253.f});
            headerLabel->setColor(GDH::Theme::mix(GDH::Theme::get().text, GDH::Theme::get().frame, 0.3f));
            menu->addChild(headerLabel);
        }

        int base = m_page * page_size;

        for (int row = 0; row < page_size; row++) {
            int idx = base + row;
            if (idx >= (int)frames.size()) break;
            auto& frame = frames[idx];
            bool isSel = (idx == m_selectedIndex);

            float rowY = 230.f - (row * 35.f);

            auto rowMenu = CCMenu::create();
            rowMenu->setContentSize({400.f, 30.f});
            rowMenu->setPosition({15.f, rowY});
            rowMenu->setAnchorPoint({0.f, 0.5f});
            rowMenu->setLayout(
                RowLayout::create()
                    ->setAxisAlignment(AxisAlignment::Start)
                    ->setCrossAxisAlignment(AxisAlignment::Center)
                    ->setGap(12.f)
            );

            auto selSpr = RoundButton::create(">", 18, 22.f, 0.4f, isSel);
            auto selBtn = CCMenuItemExt::createSpriteExtra(selSpr, [this, idx](auto) {
                m_selectedIndex = idx;
                refresh();
            });
            rowMenu->addChild(selBtn);

            auto frameInput = createStyledInput(65.f, "Frame", std::to_string(frame.frame), "0123456789", 0, 0, [&frame](const std::string& text) {
                if (auto val = geode::utils::numFromString<int>(text)) frame.frame = static_cast<uint64_t>(val.unwrap());
            });
            frameInput->removeFromParent();
            rowMenu->addChild(frameInput);

            auto pBtnSpr = RoundButton::create(frame.isPlayer2 ? "P2" : "P1", 28, 22.f, 0.4f);
            auto pBtn = CCMenuItemExt::createSpriteExtra(pBtnSpr, [this, &frame](auto) {
                frame.isPlayer2 = !frame.isPlayer2;
                refresh();
            });
            rowMenu->addChild(pBtn);

            const char* btnName = frame.button == 1 ? "Jump" : frame.button == 2 ? "Left" : frame.button == 3 ? "Right" : frame.button == 5 ? "L+R" : "Unknown";
            auto btnSpr = RoundButton::create(btnName, 60, 22.f, 0.4f);
            auto btnItem = CCMenuItemExt::createSpriteExtra(btnSpr, [this, &frame](auto) {
                frame.button = frame.button < 3 ? frame.button + 1 : 1;
                refresh();
            });
            rowMenu->addChild(btnItem);

            auto actSpr = RoundButton::create(frame.down ? "Push" : "Release", 60, 22.f, 0.4f);
            auto actBtn = CCMenuItemExt::createSpriteExtra(actSpr, [this, &frame](auto) {
                frame.down = !frame.down;
                refresh();
            });
            rowMenu->addChild(actBtn);

            rowMenu->updateLayout();
            m_contentLayer->addChild(rowMenu);
        }

        if (frames.empty()) {
            auto emptyLabel = GDH::UI::label("No input frames");
            emptyLabel->setScale(0.45f);
            emptyLabel->setOpacity(120);
            emptyLabel->setPosition({205.f, 150.f});
            menu->addChild(emptyLabel);
        }

        buildBottomControls(menu, frames, [this, &frames]() {
            input_data newFrame{};
            newFrame.button = 1;
            insertAtCurrentFrame(frames, newFrame);
        });

        saveState(frames);
    }

    void buildRestartPage(CCMenu* menu, GDH::ReplayEngine& engine) {
        auto& restarts = engine.get_restart_frames();
        restoreSavedFrame(restarts);

        m_selectedIndex = std::min(m_selectedIndex, (int)restarts.size() - 1);
        m_page = std::clamp(m_page, 0, pageCount(restarts) - 1);

        for (int row = 0; row < page_size; row++) {
            int idx = m_page * page_size + row;
            if (idx >= (int)restarts.size()) break;
            auto& restart = restarts[idx];
            float rowY = 230.f - (row * 35.f);

            auto selSpr = RoundButton::create(">", 18, 22.f, 0.4f, idx == m_selectedIndex);
            auto selBtn = CCMenuItemExt::createSpriteExtra(selSpr, [this, idx](auto) {
                m_selectedIndex = idx;
                refresh();
            });
            selBtn->setPosition({30.f, rowY});
            menu->addChild(selBtn);

            createStyledInput(65.f, "Frame", std::to_string(restart.frame), "0123456789", 90.f, rowY, [&restart](const std::string& text) {
                if (auto val = geode::utils::numFromString<int>(text)) restart.frame = static_cast<uint64_t>(val.unwrap());
            });

            auto attemptLabel = GDH::UI::label(fmt::format("Attempt {}", engine.get_restarts(restart.frame) + 2));
            attemptLabel->setAnchorPoint({0.f, 0.5f});
            attemptLabel->setScale(0.45f);
            attemptLabel->setPosition({140.f, rowY});
            menu->addChild(attemptLabel);
        }

        if (restarts.empty()) {
            auto emptyLabel = GDH::UI::label("No restarts");
            emptyLabel->setScale(0.45f);
            emptyLabel->setOpacity(120);
            emptyLabel->setPosition({205.f, 150.f});
            menu->addChild(emptyLabel);
        }

        buildBottomControls(menu, restarts, [this, &restarts, &engine]() {
            restarts.push_back({engine.get_frame()});
            m_selectedIndex = (int)restarts.size() - 1;
            m_page = m_selectedIndex / page_size;
        });

        saveState(restarts);
    }

    template <typename Frames>
    void buildBottomControls(CCMenu* menu, Frames& frames, geode::Function<void()> makeNew) {
        int totalPages = pageCount(frames);

        auto prevArrow = GDH::UI::icon("GDH_arrow.png"_spr, GDH::Theme::get().accent);
        prevArrow->setScale(0.45f);
        auto prevBtn = CCMenuItemExt::createSpriteExtra(prevArrow, [this](auto) {
            if (m_page > 0) { m_page--; m_selectedIndex = -1; refresh(); }
        });
        prevBtn->setPosition({20.f, 18.f});
        prevBtn->setEnabled(m_page > 0);
        if (m_page <= 0) prevBtn->setOpacity(100);
        menu->addChild(prevBtn);

        auto pageLabel = GDH::UI::label(fmt::format("{}/{}", m_page + 1, totalPages));
        pageLabel->setScale(0.4f);
        pageLabel->setPosition({50.f, 18.f});
        menu->addChild(pageLabel);

        auto nextArrow = GDH::UI::icon("GDH_arrow.png"_spr, GDH::Theme::get().accent);
        nextArrow->setScale(0.45f);
        nextArrow->setFlipX(true);
        auto nextBtn = CCMenuItemExt::createSpriteExtra(nextArrow, [this, totalPages](auto) {
            if (m_page < totalPages - 1) { m_page++; m_selectedIndex = -1; refresh(); }
        });
        nextBtn->setPosition({80.f, 18.f});
        nextBtn->setEnabled(m_page < totalPages - 1);
        if (m_page >= totalPages - 1) nextBtn->setOpacity(100);
        menu->addChild(nextBtn);

        createStyledInput(60.f, "Go Frame", m_goToValue, "0123456789", 315.f, 275.f, [this](const std::string& text) {
            m_goToValue = text;
        });

        auto goBtnSpr = RoundButton::create("Go", 35, 22.f, 0.4f);
        auto goBtn = CCMenuItemExt::createSpriteExtra(goBtnSpr, [this, &frames](auto) {
            if (auto val = geode::utils::numFromString<uint64_t>(m_goToValue)) {
                uint64_t target = val.unwrap();
                for (size_t i = 0; i < frames.size(); i++) {
                    if (frames[i].frame >= target) {
                        m_selectedIndex = (int)i;
                        m_page = (int)(i / page_size);
                        refresh();
                        break;
                    }
                }
            }
        });
        goBtn->setPosition({375.f, 275.f});
        menu->addChild(goBtn);

        auto addSpr = RoundButton::create("Add", 55, 22.f, 0.4f);
        auto addBtn = CCMenuItemExt::createSpriteExtra(addSpr, [this, makeNew = std::move(makeNew)](auto) mutable {
            makeNew();
            refresh();
        });
        addBtn->setPosition({140.f, 18.f});
        menu->addChild(addBtn);

        bool hasSel = !frames.empty() && m_selectedIndex >= 0 && m_selectedIndex < (int)frames.size();

        auto remSpr = RoundButton::create("Remove", 65, 22.f, 0.4f);
        if (!hasSel) remSpr->setColor({150, 150, 150});
        auto remBtn = CCMenuItemExt::createSpriteExtra(remSpr, [this, &frames](auto) {
            frames.erase(frames.begin() + m_selectedIndex);
            if (frames.empty()) m_selectedIndex = -1;
            else if (m_selectedIndex >= (int)frames.size()) m_selectedIndex = (int)frames.size() - 1;
            refresh();
        });
        remBtn->setPosition({220.f, 18.f});
        remBtn->setEnabled(hasSel);
        menu->addChild(remBtn);

        auto upSpr = RoundButton::create("Up", 45, 22.f, 0.4f);
        if (!hasSel || m_selectedIndex <= 0) upSpr->setColor({150, 150, 150});
        auto upBtn = CCMenuItemExt::createSpriteExtra(upSpr, [this, &frames](auto) {
            if (m_selectedIndex > 0) {
                std::swap(frames[m_selectedIndex], frames[m_selectedIndex - 1]);
                m_selectedIndex--;
                m_page = m_selectedIndex / page_size;
                refresh();
            }
        });
        upBtn->setPosition({295.f, 18.f});
        upBtn->setEnabled(hasSel && m_selectedIndex > 0);
        menu->addChild(upBtn);

        auto downSpr = RoundButton::create("Down", 55, 22.f, 0.4f);
        if (!hasSel || m_selectedIndex >= (int)frames.size() - 1) downSpr->setColor({150, 150, 150});
        auto downBtn = CCMenuItemExt::createSpriteExtra(downSpr, [this, &frames](auto) {
            if (m_selectedIndex < (int)frames.size() - 1) {
                std::swap(frames[m_selectedIndex], frames[m_selectedIndex + 1]);
                m_selectedIndex++;
                m_page = m_selectedIndex / page_size;
                refresh();
            }
        });
        downBtn->setPosition({365.f, 18.f});
        downBtn->setEnabled(hasSel && m_selectedIndex < (int)frames.size() - 1);
        menu->addChild(downBtn);
    }

public:
    static MacroEditorLayer* create() {
        auto ret = new MacroEditorLayer();
        if (ret->init()) { ret->autorelease(); return ret; }
        delete ret;
        return nullptr;
    }
};

$execute {
    auto& gui = GDH::Gui::get();
    auto& window = gui.getWindow("Replay Engine");
    auto& engine = GDH::ReplayEngine::get();
    auto& config = Config::get();

    window.setCustomWindowCocos([&gui, &engine, &config](cocos2d::CCNode* node) {
        auto tab = static_cast<HacksTab*>(node);
        auto engineTab = CCMenu::create();
        engineTab->setContentSize({500.f, 250.f});

        // Info Label
        auto infoLabel = LabelInfoScheduler::create("", "GoogleSans.fnt"_spr);
        infoLabel->setAnchorPoint({0.f, 0.5f});
        infoLabel->setPosition({8, 15});
        infoLabel->setScale(0.5f);
        infoLabel->schedule(schedule_selector(LabelInfoScheduler::customUpdate), 0.0f);
        engineTab->addChild(infoLabel);

        auto turnOffOthers = [engineTab](int currentTag) {
            int tags[] = {6767, 6969, 5252};
            for (int tag : tags) {
                if (tag == currentTag) continue;
                if (auto* other = static_cast<CCMenuItemToggler*>(engineTab->getChildByTag(tag))) {
                    if (other->isOn()) {
                        other->toggle(false);
                    }
                }
            }
        };

        // Record Toggle
        auto recordToggle = GDH::UI::toggler(0.8f,
            [&engine, turnOffOthers](CCMenuItemToggler* sender) {
                if (!sender->isOn()) {
                    if (engine.get_actions_size() > 0) {
                        auto reset = geode::cocos::CallFuncExt::create([sender, &engine] {
                            if (engine.mode != state::record)
                                sender->toggle(false);
                        });
                        sender->runAction(CCSequence::create(
                            CCDelayTime::create(0.f),
                            reset,
                            nullptr
                        ));

                        auto popup = geode::createQuickPopup(
                            "Record Macro",
                            "You currently have actions stored in the buffer.\n"
                            "Starting a new recording will clear your current unsaved macro.\n\n"
                            "Are you sure you want to proceed?",
                            "No", "Yes",
                            [&engine, turnOffOthers, sender](auto, bool yes) {
                                if (yes) {
                                    sender->toggle(true);
                                    turnOffOthers(6767);
                                    engine.clear();
                                    engine.mode = state::record;
                                    engine.setupHacks(engine.mode);
                                }
                            }
                        );
                        GDH::MaterialLayer(popup);
                        return;
                    }

                    turnOffOthers(6767);
                    engine.clear();
                    engine.mode = state::record;
                } else {
                    engine.mode = state::disable;
                }
                engine.setupHacks(engine.mode);
            });
        
        recordToggle->setPosition({25.f, 235.f});
        recordToggle->setTag(6767);
        if (engine.mode == state::record) recordToggle->toggle(true);
        engineTab->addChild(recordToggle);
        engineTab->addChild(tab->AddTextToToggle("Record", recordToggle));

        // Play Toggle
        auto playToggle = GDH::UI::toggler(0.8f,
            [&engine, turnOffOthers](CCMenuItemToggler* sender) {
                if (!sender->isOn()) {
                    turnOffOthers(6969);
                    engine.mode = state::play;
                } else {
                    engine.mode = state::disable;
                }
                engine.setupHacks(engine.mode);
            });

        playToggle->setPosition({123.f, 235.f});
        playToggle->setTag(6969);
        if (engine.mode == state::play) playToggle->toggle(true);
        engineTab->addChild(playToggle);
        engineTab->addChild(tab->AddTextToToggle("Play", playToggle));

        // Continue Toggle
        auto continueToggle = GDH::UI::toggler(0.8f,
            [&engine, turnOffOthers](CCMenuItemToggler* sender) {
                if (!sender->isOn()) {
                    turnOffOthers(5252);
                    engine.mode = state::continue_mode;
                    GDH::MaterialLayer(FLAlertLayer::create(
                        "Replay Engine", 
                        "Don't forget to <cr>load the replay</c> to continue the recording. "
                        "The level will automatically switch to <cg>practice mode</c> "
                        "(and don't forget to <cy>place checkpoints!!</c>), "
                        "it'll play what you recorded and then switch back to recording mode.", 
                        "OK"
                    ))->show();
                } else {
                    engine.mode = state::disable;
                }
                engine.setupHacks(engine.mode);
            });

        continueToggle->setPosition({200.f, 235.f});
        continueToggle->setTag(5252);
        if (engine.mode == state::continue_mode) continueToggle->toggle(true);
        engineTab->addChild(continueToggle);
        engineTab->addChild(tab->AddTextToToggle("Continue", continueToggle));
        
        // Replay Name Input
        auto replayNameInput = geode::TextInput::create(220.f, "Replay Name", "GoogleSans.fnt"_spr);
        GDH::UI::drawInputBg(replayNameInput);
        replayNameInput->setPosition({118.f, 200.f});
        replayNameInput->setString(engine.replay_name);
        replayNameInput->setCallback([&engine](const std::string& text) { engine.replay_name = text; });
        engineTab->addChild(replayNameInput);

        auto replayList = GDH::UI::icon("GDH_arrow.png"_spr, GDH::Theme::get().accent);
        replayList->setScale(0.65f);
        replayList->setRotation(-90.f);
        auto replayListClick = CCMenuItemExt::createSpriteExtra(replayList, [replayNameInput](CCMenuItemSpriteExtra* sender) {
            ReplaySelectLayer::create(replayNameInput)->show();
        });
        replayListClick->setPosition({245.f, 200.f});
        engineTab->addChild(replayListClick);

        auto saveButton = RoundButton::create("Save", 65, 30.f, 0.7f);
        auto saveButtonClick = CCMenuItemExt::createSpriteExtra(saveButton, [&engine](CCMenuItemSpriteExtra* sender) {
            auto path = getFolderMacroPath() / (engine.replay_name + ".re4");

            if (asp::fs::exists(path)) {
                auto popup = geode::createQuickPopup(
                    "Save Macro",
                    fmt::format("A macro named <cy>{}.re4</c> already exists.\n"
                                "Are you sure you want to overwrite it?", engine.replay_name),
                    "No", "Yes",
                    [&engine](auto, bool yes) {
                        if (yes)
                            GDH::MaterialLayer(FLAlertLayer::create("Info", engine.save(engine.replay_name).c_str(), "OK"))->show();
                    }
                );
                GDH::MaterialLayer(popup);
                return;
            }

            GDH::MaterialLayer(FLAlertLayer::create("Info", engine.save(engine.replay_name).c_str(), "OK"))->show();
        });
        saveButtonClick->setPosition({48, 163});
        engineTab->addChild(saveButtonClick);

        auto loadButton = RoundButton::create("Load", 65, 30.f, 0.7f);
        auto loadButtonClick = CCMenuItemExt::createSpriteExtra(loadButton, [&engine](CCMenuItemSpriteExtra* sender) {
            if (engine.get_actions_size() > 0) {
                auto popup = geode::createQuickPopup(
                    "Load Macro",
                    "You currently have recorded actions loaded.\n"
                    "Loading this macro will clear your unsaved progress.\n\n"
                    "Are you sure you want to proceed?",
                    "No", "Yes",
                    [&engine](auto, bool yes) {
                        if (yes)
                            GDH::MaterialLayer(FLAlertLayer::create("Info", engine.load(engine.replay_name).c_str(), "OK"))->show();
                    }
                );
                GDH::MaterialLayer(popup);
                return;
            }

            GDH::MaterialLayer(FLAlertLayer::create("Info", engine.load(engine.replay_name).c_str(), "OK"))->show();
        });
        loadButtonClick->setPosition({135, 163});
        engineTab->addChild(loadButtonClick);

        auto cleanButton = RoundButton::create("Clear", 65, 30.f, 0.7f);
        auto cleanButtonClick = CCMenuItemExt::createSpriteExtra(cleanButton, [&engine](CCMenuItemSpriteExtra* sender) {
            if (engine.get_actions_size() > 0) {
                auto popup = geode::createQuickPopup(
                    "Clear Macro",
                    "Are you sure you want to completely clear the current macro?\n"
                    "This action cannot be undone.",
                    "No", "Yes",
                    [&engine](auto, bool yes) {
                        if (yes) {
                            engine.clear();
                            GDH::MaterialLayer(FLAlertLayer::create("Info", "Replay has been cleared", "OK"))->show();
                        }
                    }
                );
                GDH::MaterialLayer(popup);
                return;
            }

            engine.clear();
            GDH::MaterialLayer(FLAlertLayer::create("Info", "Replay has been cleared", "OK"))->show();
        });
        cleanButtonClick->setPosition({222, 163});
        engineTab->addChild(cleanButtonClick);

        auto importButton = GDH::UI::icon("GDH_importBtn.png"_spr, GDH::Theme::get().accent);
        importButton->setScale(0.65f);

        auto importButtonClick = CCMenuItemExt::createSpriteExtra(importButton, [&engine](CCMenuItemSpriteExtra* sender) {
            geode::async::spawn(
                geode::utils::file::pick(
                    geode::utils::file::PickMode::OpenFile,
                    geode::utils::file::FilePickOptions{
                        .filters = { { "Replay Engine v4 Format", { "*.re4" } } }
                    }
                ),
                [&engine](geode::utils::file::PickResult res) {
                    if (!res) return;
                    auto pathOpt = std::move(res).unwrapOr(std::nullopt);
                    if (!pathOpt) return;
                    
                    auto selectedPath = *pathOpt;

                    if (selectedPath.extension() != "re4") {
                        GDH::MaterialLayer(FLAlertLayer::create("Import", "Invalid file format. Only .re4 files are allowed", "OK"))->show();
                        return;
                    }

                    asp::fs::PathView destFolder = getFolderMacroPath();

                    (void)asp::fs::createDir(destFolder);
                    auto destPath = destFolder / selectedPath.filename().value();

                    if (asp::fs::copy(selectedPath, destPath).isErr()) {
                        GDH::MaterialLayer(FLAlertLayer::create("Import", "Failed to copy file", "OK"))->show();
                        return;
                    }

                    GDH::MaterialLayer(FLAlertLayer::create("Import", fmt::format("Imported successfully! {}", destPath.string()).c_str(), "OK"))->show();
                }
            );
        });
        importButtonClick->setPosition({315.f, 200.f});
        engineTab->addChild(importButtonClick);

        auto deleteButton = GDH::UI::icon("GDH_removeBtn.png"_spr, GDH::Theme::get().accent);
        deleteButton->setScale(0.65f);
        
        auto deleteButtonClick = CCMenuItemExt::createSpriteExtra(deleteButton, [&engine, replayNameInput](CCMenuItemSpriteExtra* sender) {
            if (engine.replay_name.empty()) {
                GDH::MaterialLayer(FLAlertLayer::create("Delete Macro", "No macro name specified.", "OK"))->show();
                return;
            }

            auto popup = geode::createQuickPopup(
                "Delete Macro",
                fmt::format("Are you sure you want to delete <cy>{}</c>?\n<cr>This action cannot be undone!</c>", engine.replay_name),
                "No", "Yes",
                [&engine](auto, bool btn2) {
                    if (btn2) {
                        auto fileToDelete = getFolderMacroPath() / (engine.replay_name + ".re4");
                        if (asp::fs::exists(fileToDelete) && asp::fs::removeFile(fileToDelete)) {
                            GDH::MaterialLayer(FLAlertLayer::create("Delete Macro", "Macro successfully deleted", "OK"))->show();
                        } else {
                            GDH::MaterialLayer(FLAlertLayer::create("Delete Macro", "Failed to delete macro file", "OK"))->show();
                        }
                    }
                }
            );
            GDH::MaterialLayer(popup);
        });
        deleteButtonClick->setPosition({280.f, 200.f});
        engineTab->addChild(deleteButtonClick);

        auto editorButton = RoundButton::create("Editor", 65, 30.f, 0.7f);
        auto editorButtonClick = CCMenuItemExt::createSpriteExtra(editorButton, [](CCMenuItemSpriteExtra* sender) {
            MacroEditorLayer::create()->show();
        });
        editorButtonClick->setPosition({300.f, 55.f});
        engineTab->addChild(editorButtonClick);

        auto mergeButton = RoundButton::create("Merge", 65, 30.f, 0.7f);
        auto mergeButtonClick = CCMenuItemExt::createSpriteExtra(mergeButton, [](CCMenuItemSpriteExtra* sender) {
            MergeMacroLayer::create()->show();
        });
        mergeButtonClick->setPosition({300.f, 90.f});
        engineTab->addChild(mergeButtonClick);

        auto recorderButton = RoundButton::create("Recorder", 65, 30.f, 0.7f);
        auto recorderButtonClick = CCMenuItemExt::createSpriteExtra(recorderButton, [&engine, infoLabel](CCMenuItemSpriteExtra* sender) {
            RecorderLayer::create()->show();
        });
        recorderButtonClick->setPosition({300.f, 20.f});
        engineTab->addChild(recorderButtonClick);

        auto accuracy_fix_toggle = GDH::UI::toggler(0.8f, [&config](CCMenuItemToggler* sender) {
            config.set<bool>("engine::accuracy_fix", !sender->isOn());
        });
        accuracy_fix_toggle->toggle(config.get<bool>("engine::accuracy_fix", true));
        accuracy_fix_toggle->setPosition({25.f, 130.f});
        engineTab->addChild(accuracy_fix_toggle);
        engineTab->addChild(tab->AddTextToToggle("Accuracy Fix", accuracy_fix_toggle));

        auto y_velocity_toggle = GDH::UI::toggler(0.8f, [&config](CCMenuItemToggler* sender) {
            config.set<bool>("engine::velocity_fix", !sender->isOn());
        });
        y_velocity_toggle->toggle(config.get<bool>("engine::velocity_fix", false));
        y_velocity_toggle->setPosition({145.f, 130.f});
        engineTab->addChild(y_velocity_toggle);
        engineTab->addChild(tab->AddTextToToggle("Y Velocity Fix", y_velocity_toggle));

        auto ignore_inputs_toggle = GDH::UI::toggler(0.8f, [&config](CCMenuItemToggler* sender) {
            config.set<bool>("engine::ignore_inputs", !sender->isOn());
        });
        ignore_inputs_toggle->toggle(config.get<bool>("engine::ignore_inputs", true));
        ignore_inputs_toggle->setPosition({25.f, 100.f});
        engineTab->addChild(ignore_inputs_toggle);
        engineTab->addChild(tab->AddTextToToggle("Ignore Input on Playback", ignore_inputs_toggle));

        auto legacy_frame_toggle = GDH::UI::toggler(0.8f, [&engine](CCMenuItemToggler* sender) {
            engine.set_legacy_frame(!sender->isOn());
            if (engine.get_actions_size() > 0)
                GDH::MaterialLayer(FLAlertLayer::create("Info", "Current macro keeps its own frame counter, the next one will use the selected", "OK"))->show();
        });
        legacy_frame_toggle->toggle(config.get<bool>("engine::legacy_frame", false));
        legacy_frame_toggle->setPosition({25.f, 70.f});
        engineTab->addChild(legacy_frame_toggle);
        engineTab->addChild(tab->AddTextToToggle("Legacy Frame Counter (RE 4.0)", legacy_frame_toggle));

        auto intentional_death_toggle = GDH::UI::toggler(0.8f, [&engine](CCMenuItemToggler* sender) {
            engine.intentionalDeath = !sender->isOn();
        });
        intentional_death_toggle->toggle(engine.intentionalDeath);
        intentional_death_toggle->setPosition({25.f, 40.f});
        engineTab->addChild(intentional_death_toggle);
        engineTab->addChild(tab->AddTextToToggle("Intentional Death", intentional_death_toggle));

        tab->m_scrollLayer->m_contentLayer->addChild(engineTab);
    });
}