#if defined(GEODE_IS_DESKTOP) || defined(GEODE_IS_ANDROID)
#include "imgui.h"
#include <Geode/Geode.hpp>
#include <imgui-cocos.hpp>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include "layout.hpp"

#include "widgetH.hpp"
#include "widget_helper.hpp"
#include "font.hpp"

#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../core/utils.hpp"
#include "../../core/labels.hpp"
#include "../../core/keybinds.hpp"
#include "../../core/replayEngine.hpp"
#include "../../core/recorder/recorder.hpp"

#include "windows/replayEngine.hpp"
#ifdef GEODE_IS_ANDROID
#include "../cocos/hacks_layer.hpp"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

static bool g_show = false;

static bool g_showThemeEditor = false;
static bool g_reopenAfterTheme = false;
static bool g_showUpdatePopup = false;
static bool g_openRipPopup = false;

static bool g_resetLayoutCalled = false;
static bool g_hardRecalculation = false;
static bool g_reopenAfterRecalc = false;
#ifdef GEODE_IS_ANDROID
static bool g_openMobileAfterClose = false;
#endif

static bool g_isAnimating = false;
static bool g_isFadingIn = false;
static float g_animTime = 0.0f;

static bool g_inited = false;
static std::string g_search_text = "";

static std::vector<std::vector<std::string>> g_layout = {
    {"Core", "Bypass", "Variables"},
    {"Cosmetic"},
    {"Level"},
    {"Creator", "Labels"},
    {"Replay Engine", "Keybinds"},
    {"Framerate"},
    {"Shortcuts"},
    {"GDH Settings"}
};

static std::vector<GDH::Layout::WindowInfo> g_fixedWindowSizes = {
    {"Cosmetic", 0.f, 1100.f},
    {"Level", 0.f, 1100.f},
    // {"Labels", 240.f, 380.f},
    {"Replay Engine", 300.f, 225.f},
    {"Keybinds", 0.f, 205.f},
    {"Level", 0.f, 1080.f},
    {"Shortcuts", 180.f, 0.f},
    {"GDH Settings", 225.f, 0.f},
};

void onOpen() {
#ifdef GEODE_IS_DESKTOP
    GDH::Utils::updateCursorState(g_show);
#endif

    auto& config = Config::get();
    if (config.get<bool>("ui.need_update", false) && config.get<bool>("ui.notify_updates", true)) {
        g_showUpdatePopup = true;
        config.set<bool>("ui.need_update", false);
    }
}

void onClose() {
#ifdef GEODE_IS_DESKTOP
    GDH::Utils::updateCursorState(g_show);
#endif
    Config::get().save(getFileDataPath());
    GDH::Labels::Manager::get().save();
    GDH::Keybinds::get().save();
    ImGuiH::SaveTheme();
    g_search_text = "";
}

#ifdef GEODE_IS_ANDROID
static void UpdatePCViewInputMode() {
    auto& imgui = ImGuiCocos::get();
    if (!imgui.isInitialized()) return;
    imgui.setInputMode(g_show
        ? ImGuiCocos::InputMode::Blocking
        : ImGuiCocos::InputMode::Default);
}
#endif

void ToggleUI()
{
    if (g_isAnimating)
        return;

    g_isFadingIn = !g_show;
    g_isAnimating = true;
    g_animTime = 0.0f;

    if (g_isFadingIn) {
        g_show = true;
        onOpen();
    }
    GDH::Layout::Manager::get().setWindowAnimation(g_isFadingIn, 0.0f);
#ifdef GEODE_IS_ANDROID
    // Capture screen touches only while the PC menu is open. This prevents
    // the game from receiving taps behind the menu without blocking gameplay
    // while the menu is closed.
    UpdatePCViewInputMode();
#endif
}

namespace GDH::ImGuiView {
    void open() {
        auto& config = Config::get();
        (void)config.get<bool>("gui::pc_view", false); // Load existing settings before persisting the mode.
        config.set<bool>("gui::pc_view", true);
        config.save(getFileDataPath());
        if (!g_show && !g_isAnimating) ToggleUI();
    }

    void toggle() {
        ToggleUI();
    }
}

void animateAlpha()
{
    if (!g_isAnimating)
        return;

    ImGuiStyle& style = ImGui::GetStyle();
    float deltaTime = std::min(ImGui::GetIO().DeltaTime, 0.033f);

    float duration = std::max(0.05f, Config::get().get<int>("gui::anim_durr", 300) / 1000.0f);
    g_animTime += deltaTime;

    float t = std::clamp(g_animTime / duration, 0.0f, 1.0f);
    GDH::Layout::Manager::get().setWindowAnimation(g_isFadingIn, t);
    if (t >= 1.0f)
    {
        style.Alpha = g_isFadingIn ? 1.0f : 0.0f;
        g_isAnimating = false;
        GDH::Layout::Manager::get().finishWindowAnimation();

        if (!g_isFadingIn)
        {
            g_show = false;
            onClose();

#ifdef GEODE_IS_ANDROID
            UpdatePCViewInputMode();
            if (g_openMobileAfterClose) {
                g_openMobileAfterClose = false;
                if (!HacksLayer::isOpened()) HacksLayer::get()->show();
            }
#endif

            if (g_reopenAfterRecalc || g_reopenAfterTheme) {
                if (g_reopenAfterRecalc) {
                    g_reopenAfterRecalc = false;
                    g_hardRecalculation = true;
                }
                if (g_reopenAfterTheme) {
                    g_reopenAfterTheme = false;
                    g_showThemeEditor = !g_showThemeEditor;
                }
                ToggleUI();
            }
        }

        return;
    }

    style.Alpha = g_isFadingIn ? t : 1.0f - t;
}

void PushAnimateFoundColor(const std::string& hackName) {
    static std::unordered_map<std::string, float> anim;

    std::string search_name = hackName;
    std::string search_item = g_search_text;

    std::transform(search_item.begin(), search_item.end(), search_item.begin(), ::tolower);
    std::transform(search_name.begin(), search_name.end(), search_name.begin(), ::tolower);

    bool founded = search_item.empty() ? true : (search_name.find(search_item) != std::string::npos);

    float& t = anim[hackName];
    
    float dt = std::min(ImGui::GetIO().DeltaTime, 0.033f);
    float speed = 16.0f;
    float target = founded ? 1.0f : 0.20f;

    float factor = std::clamp(dt * speed, 0.f, 1.f);
    t = ImLerp(t, target, factor);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * t);
}

void SettingsRender() {
    auto& layoutManager = GDH::Layout::Manager::get();
    auto& config = Config::get();

    std::string windowName = "GDH Settings";
    layoutManager.applyWindowTransform(windowName);

    if (g_showThemeEditor) {
        ImGui::SetNextWindowPos({layoutManager.multipleScale(10.f), layoutManager.multipleScale(10.f)});
    }

    ImGui::Begin(windowName.c_str());

    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::InputTextWithHint("##Search", "Search:", &g_search_text);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);

#ifdef GEODE_IS_ANDROID
    ImGui::TextUnformatted("Interface Mode");
    bool pc_view = config.get<bool>("gui::pc_view", false);
    if (ImGui::RadioButton("Mobile UI", !pc_view)) {
        config.set<bool>("gui::pc_view", false);
        config.save(getFileDataPath());
        g_openMobileAfterClose = true;
        ToggleUI();
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("PC UI", pc_view)) {
        config.set<bool>("gui::pc_view", true);
        config.save(getFileDataPath());
    }
#endif
    
    int duration = config.get<int>("gui::anim_durr", 100);
    if (ImGuiH::DragInt("##gui_anim_durr", &duration, 50.f, 0, 500, "Duration Anim: %dms")) {
        config.set<int>("gui::anim_durr", duration);
    }

    bool horizontal_center = config.get<bool>("gui::horizontal_center", false);
    if (ImGuiH::Checkbox("Horizontal Center", &horizontal_center)) {
        config.set<bool>("gui::horizontal_center", horizontal_center);
        g_reopenAfterRecalc = true;
        ToggleUI();
    }

    bool lock_windows = config.get<bool>("gui::lock_windows", true);
    if (ImGuiH::Checkbox("Lock Windows", &lock_windows)) {
        config.set<bool>("gui::lock_windows", lock_windows);
        layoutManager.setLocked(lock_windows);
    }

    bool notify_updates = config.get<bool>("ui.notify_updates", true);
    if (ImGuiH::Checkbox("Notify about updates", &notify_updates)) {
        config.set<bool>("ui.notify_updates", notify_updates);
    }

    if (ImGuiH::Button("Show Cheat Hack List", {ImGui::GetContentRegionAvail().x, 0})) {
        auto& activeCheats = GDH::Gui::get().getActiveCheats();
        bool replay_engine = (GDH::ReplayEngine::get().mode != state::disable);
        
        std::string text = "";
        for (const auto& hackID : activeCheats)
            text += hackID + "\n";

        if (replay_engine)
            text += "Replay Engine\n";

        if (text.empty())
            text += "No cheat hacks enabled";

        ImGuiH::AddPopup(text);
    }

    if (ImGuiH::Button("Disable cheating hacks", {ImGui::GetContentRegionAvail().x, 0})) {
        ImGui::OpenPopup("Disable cheating hacks##Confirm");
    }

    if (ImGui::BeginPopupModal("Disable cheating hacks##Confirm", 0, ImGuiWindowFlags_AlwaysAutoResize)) {
        auto& layout = GDH::Layout::Manager::get();
        auto glow_in = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Warning_In]);
        auto glow_out = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Warning_Out]);

        ImGuiH::GlowWindow(glow_in, glow_out, layout.multipleScale(500.f));
        ImGui::Text("Are you sure you want to turn off cheating hacks?");

        if (ImGuiH::Button("Cancel", {ImGui::GetContentRegionAvail().x, 0})) {
            ImGui::CloseCurrentPopup();
        }

        if (ImGuiH::Button("OK", {ImGui::GetContentRegionAvail().x, 0})) {
            GDH::Gui::get().disableCheats();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }

    ImGuiH::SpaceSeparator();

    if (ImGuiH::Button("Refresh Layout", {ImGui::GetContentRegionAvail().x, 0})) {
        g_resetLayoutCalled = true;
    }

    if (ImGuiH::Button(g_showThemeEditor ? "Disable Theme Editor" : "Theme Editor", {ImGui::GetContentRegionAvail().x, 0})) {
        g_reopenAfterTheme = true;
        if (g_showThemeEditor) g_reopenAfterRecalc = true;
        ToggleUI();
    }

    ImGuiH::SpaceSeparator();

    if (ImGuiH::Button("In Memory of Eleonora", {ImGui::GetContentRegionAvail().x, 0})) {
        g_openRipPopup = true;
    }

    if (layoutManager.isCollecting()) {
        auto size = ImGui::GetWindowSize();
        layoutManager.addWindowInfo(windowName, size.x, size.y);
    }

    ImGui::End();
}

void KeybindsRender() {
    auto& layoutManager = GDH::Layout::Manager::get();
    auto& config = Config::get();
    auto& kb = GDH::Keybinds::get();

    std::string windowName = "Keybinds";
    layoutManager.applyWindowTransform(windowName);

    ImGui::Begin(windowName.c_str());

    ImGuiH::Checkbox("Keybinds Mode", &kb.m_isKeybindsMode);
    
    ImGuiWidgetConfig::Checkbox("Shortcuts", "shortcuts::enable", false);
    ImGui::SameLine();
    if (ImGuiH::ArrowButton("##Shortcuts Keys", ImGuiDir_Right)) {
        ImGui::OpenPopup("Shortcuts Keys");
    }

    if (ImGui::BeginPopup("Shortcuts Keys")) {
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::options", "Options");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::graphics", "Graphics Settings");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::quests", "Quests Page");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::mobile_ui", "Open Mobile UI");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::reset_level", "Reset Level");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::practice_mode", "Practice Mode");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::reset_volume", "Reset Volume");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::uncomplete_level", "Uncomplete Level");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::resources", "Resources");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::appdata", "AppData");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::gdh_appdata", "GDH AppData");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::crash_game", "Crash Game");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::restart_game", "Restart Game");
        ImGuiWidgetConfig::DrawCustomKeybindButton("shortcut::disable_cheat_hacks", "Disable cheat hacks");
        ImGui::EndPopup();
    }

    ImGuiWidgetConfig::Checkbox("Framerate", "framerate::enable", false);
    ImGui::SameLine();
    if (ImGuiH::ArrowButton("##Framerate Keys", ImGuiDir_Right)) {
        ImGui::OpenPopup("Framerate Keys");
    }

    if (ImGui::BeginPopup("Framerate Keys")) {
        ImGui::Text("Speedhack:");
        ImGuiWidgetConfig::DrawCustomKeybindButton("keybinds::speedhack", "Speedhack");
        ImGuiWidgetConfig::DrawCustomKeybindButton("keybinds::speedhack_inc", "Speedhack +0.05x");
        ImGuiWidgetConfig::DrawCustomKeybindButton("keybinds::speedhack_dec", "Speedhack -0.05x");
        ImGui::EndPopup();
    }

    ImGuiWidgetConfig::Checkbox("Replay Engine", "keybinds::engine", false);
    ImGui::SameLine();
    if (ImGuiH::ArrowButton("##Engine Keys", ImGuiDir_Right)) {
        ImGui::OpenPopup("Engine Keys");
    }

    if (ImGui::BeginPopup("Engine Keys")) {
        ImGuiWidgetConfig::DrawCustomKeybindButton("re::record", "Disable/Record");
        ImGuiWidgetConfig::DrawCustomKeybindButton("re::playback", "Disable/Playback");
        ImGuiWidgetConfig::DrawCustomKeybindButton("re::intentional_death", "Intentional Death");
        ImGuiWidgetConfig::DrawCustomKeybindButton("re::save_macro_by_name", "Save Macro by Current Level Name");
        ImGuiWidgetConfig::DrawCustomKeybindButton("re::load_macro_by_name", "Load Macro by Current Level Name");
        ImGui::EndPopup();
    }

    ImGuiWidgetConfig::Checkbox("Disable in Editor", "keybinds::disable_editor", true);

    ImGuiWidgetConfig::DrawCustomKeybindButton("gui::toggle_ui", "Toggle UI");

    if (layoutManager.isCollecting()) {
        auto size = ImGui::GetWindowSize();
        layoutManager.addWindowInfo(windowName, size.x, size.y);
    }

    ImGui::End();
}

void RenderRecordingBadge() {
    ImGuiIO& io = ImGui::GetIO();
    auto& layout = GDH::Layout::Manager::get();
    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    
    float fontSize = layout.multipleScale(32.0f); 

    const char* recText = "Recording";
    ImVec2 recSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, recText);

    float dotRadius = layout.multipleScale(8.0f);
    float dotPadding = layout.multipleScale(10.0f);
    float sidePadding = layout.multipleScale(12.0f);
    
    float totalWidth = sidePadding + dotRadius * 2.0f + dotPadding + recSize.x + sidePadding;
    float pillHeight = recSize.y + layout.multipleScale(10.0f);
    float totalHeight = pillHeight + layout.multipleScale(16.0f);

    float screenPadding = layout.multipleScale(10.0f);
    ImVec2 badgePosMin = ImVec2(screenPadding, io.DisplaySize.y - totalHeight - screenPadding);
    ImVec2 badgePosMax = ImVec2(screenPadding + totalWidth, io.DisplaySize.y - screenPadding);
    
    drawList->AddRectFilled(badgePosMin, badgePosMax, IM_COL32(0, 0, 0, 125), 999.0f);
    
    ImVec2 dotCenter = ImVec2(
        badgePosMin.x + sidePadding + dotRadius,
        badgePosMin.y + (totalHeight / 2.0f)
    );
    drawList->AddCircleFilled(dotCenter, dotRadius, IM_COL32(255, 0, 0, 255));

    ImVec2 recTextPos = ImVec2(dotCenter.x + dotRadius + dotPadding, badgePosMin.y + layout.multipleScale(13.0f));
    drawList->AddText(font, fontSize, recTextPos, IM_COL32(255, 255, 255, 255), recText);
}

void RenderVersionBadge() {
    ImGuiIO& io = ImGui::GetIO();
    auto& layout = GDH::Layout::Manager::get();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();

    float fontSize = layout.multipleScale(32);
    std::string versionText = geode::Mod::get()->getVersion().toVString();
    ImVec2 versionSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, versionText.c_str());

    float pawSize = versionSize.y + layout.multipleScale(6.0f);
    float sidePadding = layout.multipleScale(14.0f);
    float gap = layout.multipleScale(12.0f);
    float screenPadding = layout.multipleScale(10.0f);

    float totalWidth = sidePadding + pawSize * 1.1f + gap + versionSize.x + sidePadding;
    float totalHeight = pawSize + layout.multipleScale(16.0f);

    ImVec2 badgeMin = ImVec2(io.DisplaySize.x - totalWidth - screenPadding, io.DisplaySize.y - totalHeight - screenPadding);
    ImVec2 badgeMax = ImVec2(io.DisplaySize.x - screenPadding, io.DisplaySize.y - screenPadding);
    dl->AddRectFilled(badgeMin, badgeMax, ImGui::GetColorU32(IM_COL32(0, 0, 0, 125)), 999.f);

    ImU32 pawColor = ImGui::GetColorU32(IM_COL32(213, 196, 255, 225));
    float cx = badgeMin.x + sidePadding + pawSize * 0.55f;
    float top = badgeMin.y + (totalHeight - pawSize) / 2;

    auto pt = [&](float x, float y) {
        return ImVec2(cx + x * pawSize, top + y * pawSize);
    };

    auto toe = [&](float x, float y, float angle, float rxScale, float ryScale) {
        float rx = pawSize * rxScale, ry = pawSize * ryScale;
        ImVec2 c = pt(x, y);
        for (int i = 0; i < 32; i++) {
            float a = i * 2.0f * IM_PI / 32;
            float ex = cosf(a) * rx, ey = sinf(a) * ry;
            dl->PathLineTo(ImVec2(c.x + ex * cosf(angle) - ey * sinf(angle),
                                  c.y + ex * sinf(angle) + ey * cosf(angle)));
        }
        dl->PathFillConvex(pawColor);
    };

    toe(-0.385f, 0.425f, -0.22f, 0.110f, 0.160f);
    toe(-0.170f, 0.190f, -0.08f, 0.115f, 0.175f);
    toe( 0.170f, 0.190f,  0.08f, 0.115f, 0.175f);
    toe( 0.385f, 0.425f,  0.22f, 0.110f, 0.160f);

    dl->PathLineTo(pt(0.0f, 0.40f));
    dl->PathBezierCubicCurveTo(pt( 0.11f, 0.40f), pt( 0.18f, 0.52f), pt( 0.26f, 0.62f));
    dl->PathBezierCubicCurveTo(pt( 0.39f, 0.72f), pt( 0.35f, 0.98f), pt( 0.21f, 0.98f));
    dl->PathBezierCubicCurveTo(pt( 0.12f, 0.98f), pt( 0.07f, 0.92f), pt( 0.00f, 0.92f));
    dl->PathBezierCubicCurveTo(pt(-0.07f, 0.92f), pt(-0.12f, 0.98f), pt(-0.21f, 0.98f));
    dl->PathBezierCubicCurveTo(pt(-0.35f, 0.98f), pt(-0.39f, 0.72f), pt(-0.26f, 0.62f));
    dl->PathBezierCubicCurveTo(pt(-0.18f, 0.52f), pt(-0.11f, 0.40f), pt( 0.00f, 0.40f));
    dl->PathFillConcave(pawColor);

    ImVec2 versionPos = ImVec2(cx + pawSize * 0.55f + gap, badgeMin.y + (totalHeight - versionSize.y) / 2);
    dl->AddText(font, fontSize, versionPos, pawColor, versionText.c_str());
}

void RenderRipPopup() {
    struct Image { GLuint id = 0; int width = 0, height = 0; };

    if (g_openRipPopup) {
        g_openRipPopup = false;
        ImGui::OpenPopup("Eleonora (2021–2026)");
    }

    static Image image = [] {
        Image img;
        std::string path = (geode::Mod::get()->getResourcesDir() / "eleonora.jpg").string();
        unsigned char* pixels = stbi_load(path.c_str(), &img.width, &img.height, nullptr, 4);
        if (!pixels) return img;

        glGenTextures(1, &img.id);
        cocos2d::ccGLBindTexture2D(img.id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

        stbi_image_free(pixels);
        return img;
    }();

    auto& config = Config::get();
    static bool ripOnce = config.get<bool>("rest_in_peace", false);
    if (!ripOnce) {
        ripOnce = true;
        ImGui::OpenPopup("Eleonora (2021–2026)");
    }

    auto& layout = GDH::Layout::Manager::get();

    if (ImGui::IsPopupOpen("Eleonora (2021–2026)")) {
        ImGui::SetNextWindowSize(ImVec2(layout.multipleScale(520.0f), 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    }

    if (ImGui::BeginPopupModal("Eleonora (2021–2026)", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        auto glow_in = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_In]);
        auto glow_out = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Out]);
        ImGuiH::GlowWindow(glow_in, glow_out);

        if (image.id) {
            float size = layout.multipleScale(240.0f);
            float imgWidth = size * image.width / image.height;
            float availWidth = ImGui::GetContentRegionAvail().x;
            if (availWidth > imgWidth) {
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availWidth - imgWidth) * 0.5f);
            }
            ImGui::Image((ImTextureID)(intptr_t)image.id, ImVec2(imgWidth, size));
        }

        float oldScale = ImGui::GetFont()->Scale;
        ImGui::GetFont()->Scale = layout.multipleScale(22.0f) / ImGui::GetFontSize();
        ImGui::PushFont(ImGui::GetFont());

        ImGui::TextWrapped("this is probably the most tragic moment that could happen in my life. i have a cat, my beloved pet for 5 years, she was always calm, caring, always purring next to me and just living her best life. for the past six months she's had digestive issues and threw up from time to time, but even after that she'd still stay close and purr next to me. this morning, following her usual schedule, i gave her the meds the vet prescribed for what she's been dealing with over the past half year. she was running around and happy. unfortunately, i wasn't with her during those first crucial minutes and i can't really tell what actually happened, whether she was just being goofy and hit her head on the floor like my family told me, or if she suddenly felt sick and fell through no fault of her own. it's really hard to process all of this considering how much positivity and love she gave me all this time.\n\nrest in peace Eleonora (2021-2026)");

        ImGui::GetFont()->Scale = oldScale;
        ImGui::PopFont();

        if (ImGuiH::Button("Rest in peace", {ImGui::GetContentRegionAvail().x, layout.multipleScale(24.0f)})) {
            config.set<bool>("rest_in_peace", true);
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

void notifyUpdate() {
    if (ImGui::IsPopupOpen("Eleonora (2021–2026)")) return;

    if (g_showUpdatePopup) {
        ImGui::OpenPopup("Update Available##Popup");
        g_showUpdatePopup = false;
    }

    if (ImGui::BeginPopupModal("Update Available##Popup", 0, ImGuiWindowFlags_AlwaysAutoResize)) {
        auto& layout = GDH::Layout::Manager::get();
        auto& config = Config::get();
        bool dont_show_again = !config.get<bool>("ui.notify_updates", true);
        
        auto glow_in = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Update_In]);
        auto glow_out = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Update_Out]);
        ImGuiH::GlowWindow(glow_in, glow_out, layout.multipleScale(500.f));
        
        float oldScale = ImGui::GetFont()->Scale;
        ImGui::GetFont()->Scale = layout.multipleScale(32.0f) / ImGui::GetFontSize();
        ImGui::PushFont(ImGui::GetFont());

        ImGui::Text("A new update is available!\nPlease open the Geode menu and download the latest GDH update to get new features and bug fixes");
        if (dont_show_again) {
            ImGui::TextColored(ImColor(255, 128, 128).Value, "\nEven if you turn off this popup, please keep GDH updated\nIt's still in beta, so updating helps avoid bugs and issues from older versions :(");
        }

        ImGui::GetFont()->Scale = oldScale;
        ImGui::PopFont();
        
        if (ImGuiH::Checkbox("Don't show again", &dont_show_again)) {
            config.set<bool>("ui.notify_updates", !dont_show_again);
        }

        if (ImGuiH::Button("OK", {ImGui::GetContentRegionAvail().x, 0})) {
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

#ifdef GEODE_IS_ANDROID
void RenderCloseButton(const ImGuiIO& io) {
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 54.f, 10.f), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(44.f, 44.f), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(3.f, 3.f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.13f, 0.12f, 0.20f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.34f, 0.18f, 0.35f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.48f, 0.25f, 0.48f, 1.f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.58f, 0.31f, 0.55f, 1.f));

    constexpr ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing;

    if (ImGui::Begin("##GDHCloseControl", nullptr, flags)) {
        if (ImGui::Button("X", ImGui::GetContentRegionAvail())) {
            ToggleUI();
        }
    }
    ImGui::End();

    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
}
#endif

void RenderMain() {
    auto& gui = GDH::Gui::get();
    auto& windows = gui.getWindows();
    auto& config = Config::get();
    auto& layoutManager = GDH::Layout::Manager::get();
    auto& kb = GDH::Keybinds::get();
    ImGuiIO &io = ImGui::GetIO();
    
    animateAlpha();

#ifdef GEODE_IS_DESKTOP
    if (config.get<bool>("re::show_editor", false)) {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.f);

        ImVec2 window_size = ImVec2(layoutManager.multipleScale(700.0f), layoutManager.multipleScale(500.0f));
        ImVec2 display_size = ImGui::GetIO().DisplaySize;

        ImVec2 window_pos = ImVec2(
            display_size.x - window_size.x,
            display_size.y - window_size.y
        );

        ImGui::SetNextWindowPos(window_pos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(window_size, ImGuiCond_Once);

        if (ImGui::Begin("Macro Editor##Window")) {
            GDH::UI::drawMacroEditor();
        }
        ImGui::End();
        ImGui::PopStyleVar();
    }
#endif

    ImGuiH::RenderPopups();
    if (GDH::Recorder::get().isRecording()) RenderRecordingBadge();
    
    if (!g_show) return;

    static bool lastRightPressed = false;
    bool isRightPressed = GDH::Keybinds::get().isMouseButtonDown(geode::MouseInputData::Button::Right);

    if (isRightPressed != lastRightPressed) {
        io.AddMouseButtonEvent(1, isRightPressed);
        lastRightPressed = isRightPressed;
    }

    RenderVersionBadge();
    RenderRipPopup(); 
    SettingsRender();
    notifyUpdate();

    if (g_showThemeEditor) {
        ImGuiH::DrawColorEditor();
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.f);
    }

    KeybindsRender();

    for (auto& window : windows) {
        std::string windowName = window.getName();
        if (windowName == "Invisible" || windowName == "Settings" || windowName == "Search") continue;
        
        layoutManager.applyWindowTransform(windowName);

        (windowName == "Framerate" || windowName == "Replay Engine") ? ImGui::Begin(windowName.c_str()) : ImGuiH::BeginSmoothScroll(windowName.c_str());
        
#ifdef GEODE_IS_ANDROID
        const bool cocosOnlyPanel =
            (windowName == "Replay Engine" || windowName == "Labels") &&
            !window.avaibleCustomWindowImGui();
        if (cocosOnlyPanel) {
            ImGui::TextWrapped("This panel currently has its full controls in Mobile UI.");
            ImGui::Spacing();
            if (ImGuiH::Button("Open Mobile UI", {ImGui::GetContentRegionAvail().x, 0})) {
                config.set<bool>("gui::pc_view", false);
                config.save(getFileDataPath());
                g_openMobileAfterClose = true;
                ToggleUI();
            }
        } else
#endif
        if (window.avaibleCustomWindowImGui()) window.callCustomWindowImGui();

        for (auto& hack : window.getHacks()) {
            if (kb.m_isKeybindsMode) {
                ImGuiWidgetConfig::DrawKeybindButton(windowName, hack);
                continue;
            }

            std::string id = hack.getID();
            std::string hackName = hack.getName();

            bool state = config.get(id, false);

            PushAnimateFoundColor(hackName);
            if (hack.isCheating()) ImGui::PushStyleColor(ImGuiCol_Text, ImColor(255, 128, 128).Value);

            ImGui::BeginDisabled(hack.getDisabled());
            if (ImGuiH::Checkbox(hackName.c_str(), &state)) {
                hack.toggle();
            }
            ImGui::EndDisabled();

            if (hack.isCheating()) ImGui::PopStyleColor();

            ImGuiH::Tooltip(hack.getDesc().c_str(), !hack.getDesc().empty() && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled));

            if (hack.avaibleCustomWindowImGui()) {
                ImGui::SameLine();
                if (ImGuiH::ArrowButton(fmt::format("{} Settings", hackName).c_str(), ImGuiDir_Right)) {
                    ImGui::OpenPopup(fmt::format("{} Settings##Popup", hackName).c_str());
                }

                if (ImGui::BeginPopup(fmt::format("{} Settings##Popup", hackName).c_str(), 0)) {
                    hack.callCustomWindowImGui();
                    ImGui::EndPopup();
                }
            }
            ImGui::PopStyleVar();
        }

        if (layoutManager.isCollecting()) {
            auto size = ImGui::GetWindowSize();
            layoutManager.addWindowInfo(windowName, size.x, size.y);
        }
        
        ImGuiH::EndSmoothScroll();
    }

    if (g_showThemeEditor) ImGui::PopStyleVar();

    if (layoutManager.isCollecting()) layoutManager.finishCollecting();
    else if (layoutManager.isApplying()) layoutManager.finishApplying();
    
    static bool g_inited = false;
    
    if (g_inited) {
        static ImVec2 lastSize = ImVec2(0, 0);
        ImVec2 currentSize = io.DisplaySize;
    
        if (g_hardRecalculation || currentSize.x != lastSize.x || currentSize.y != lastSize.y) {
            g_hardRecalculation = false;
            layoutManager.startCollecting(); 
            lastSize = currentSize;
        }
    
        if (g_resetLayoutCalled) {
            g_resetLayoutCalled = false;
            layoutManager.startApplying();
        }
    }
    else {
        layoutManager.setLayout(g_layout);
        layoutManager.setFixedWindowSizeInfo(g_fixedWindowSizes);
        layoutManager.setLocked(config.get<bool>("gui::lock_windows", true));

        layoutManager.startCollecting();
        g_inited = true;
    }

#ifdef GEODE_IS_ANDROID
    // PC UI always keeps its own close control visible, independently of the
    // Mobile UI's Hide Close Button preference.
    RenderCloseButton(io);
#endif
}

class $modify(ImGuiInitMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        
		static bool inited = false;
        if (!inited) {
            inited = true;
            GDH::Keybinds::get().addCallback("gui::toggle_ui", geode::Keybind(cocos2d::KEY_Tab, geode::KeyboardModifier::None),
                [](bool repeat) {
                    ToggleUI();
                }, true
            );

            auto mod = geode::Mod::get();
            
            ImGuiCocos::get().setForceLegacy(mod->getSettingValue<bool>("legacy-render"));

            ImGuiCocos::get().setup([] {
                auto& config = Config::get();
                ImGuiIO &io = ImGui::GetIO();
#ifdef GEODE_IS_ANDROID
                ImGuiCocos::get().setInputMode(ImGuiCocos::InputMode::Default);
#endif
                io.IniFilename = 0;

                // backuping and applying original theme
                ImGuiH::ProccessOriginalTheme(true);
                ImGuiH::ApplyNativeGuiColors();
                ImGuiH::ApplyStyle(1.f);

#ifdef GEODE_IS_ANDROID
                // Make the desktop-style windows practical to operate with fingers.
                io.ConfigWindowsMoveFromTitleBarOnly = true;
                io.ConfigWindowsResizeFromEdges = false;
                ImGui::GetStyle().TouchExtraPadding = ImVec2(6.f, 6.f);
#endif
                
                // applying custom theme (if it exists)
                ImGuiH::LoadTheme();

                io.Fonts->AddFontFromMemoryCompressedTTF(roboto_font_data, roboto_font_size, 18.f, nullptr, io.Fonts->GetGlyphRangesCyrillic());
            }).draw([] {
                RenderMain();
            });

// The saved interface mode selects which UI the floating button opens.
            // Never open the menu automatically when Geometry Dash starts.
        }

		return true;
    }
};


#endif // GEODE_IS_DESKTOP || GEODE_IS_ANDROID
