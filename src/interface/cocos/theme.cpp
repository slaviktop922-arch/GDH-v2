#include "theme.hpp"
#include "../../core/config.hpp"
#include <json.hpp>

using namespace GDH;
using cocos2d::ccColor3B;

Theme& Theme::get() {
    static Theme instance;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        instance.load();
    }
    return instance;
}

ccColor3B Theme::mix(ccColor3B a, ccColor3B b, float t) {
    return {
        static_cast<GLubyte>(a.r + (b.r - a.r) * t),
        static_cast<GLubyte>(a.g + (b.g - a.g) * t),
        static_cast<GLubyte>(a.b + (b.b - a.b) * t)
    };
}

void Theme::load() {
    auto fileRes = geode::utils::file::readString(getThemeDataPath());
    if (!fileRes) return;

    nlohmann::json json = nlohmann::json::parse(*fileRes, nullptr, false);
    if (json.is_discarded()) return;

    auto read = [&json](const char* section, const char* name, ccColor3B& color) {
        if (!json.contains(section) || !json[section].contains(name)) return;

        auto& value = json[section][name];
        if (!value.is_array() || value.size() < 3) return;
        if (!value[0].is_number() || !value[1].is_number() || !value[2].is_number()) return;

        color.r = static_cast<GLubyte>(std::clamp(value[0].get<float>(), 0.f, 1.f) * 255.f);
        color.g = static_cast<GLubyte>(std::clamp(value[1].get<float>(), 0.f, 1.f) * 255.f);
        color.b = static_cast<GLubyte>(std::clamp(value[2].get<float>(), 0.f, 1.f) * 255.f);
    };

    read("native", "WindowBg", background);
    read("native", "TitleBg", panel);
    read("native", "FrameBg", frame);
    read("custom", "Button Background", accent);
    read("custom", "Button Foreground", accentText);
    read("native", "Text", text);
}

void Theme::save() const {
    nlohmann::json json = nlohmann::json::object();

    if (auto fileRes = geode::utils::file::readString(getThemeDataPath())) {
        auto old = nlohmann::json::parse(*fileRes, nullptr, false);
        if (old.is_object()) json = old;
    }

    auto native = [&json](const char* name, ccColor3B color, float alpha = 1.f) {
        json["native"][name] = { color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha };
    };
    auto custom = [&json](const char* name, ccColor3B color, float alpha = 1.f) {
        json["custom"][name] = { color.r / 255.f, color.g / 255.f, color.b / 255.f, alpha };
    };

    native("Text", text);
    native("TextDisabled", mix(text, frame, 0.4f));
    native("WindowBg", background);
    native("PopupBg", background);
    native("Border", darker(frame));
    native("TitleBg", panel);
    native("TitleBgActive", panel);
    native("TitleBgCollapsed", panel);
    native("ScrollbarBg", background, 0.f);
    native("ScrollbarGrab", text, 0.6f);
    native("ScrollbarGrabHovered", text, 0.6f);
    native("ScrollbarGrabActive", text, 0.6f);
    native("FrameBg", frame);
    native("FrameBgHovered", lighter(frame));
    native("FrameBgActive", darker(frame));
    native("ResizeGrip", frame);
    native("ResizeGripHovered", lighter(frame));
    native("ResizeGripActive", accent);
    native("Button", frame);
    native("ButtonHovered", lighter(frame));
    native("ButtonActive", darker(frame));
    native("Header", frame);
    native("HeaderHovered", lighter(frame));
    native("HeaderActive", darker(frame));
    native("Tab", darker(frame));
    native("TabHovered", frame);
    native("TabSelected", lighter(frame));
    native("TableHeaderBg", panel);
    native("TableBorderStrong", frame);
    native("TableBorderLight", darker(frame));
    native("TableRowBg", background);
    native("TableRowBgAlt", mix(background, panel, 0.5f));
    native("Separator", lighter(frame));

    custom("Button Background", accent);
    custom("Button Background Hover", lighter(accent));
    custom("Button Background Active", darker(accent));
    custom("Button Foreground", accentText);
    custom("Button Foreground Hover", lighter(accentText));
    custom("Button Foreground Active", darker(accentText));

    custom("Checkbox Background Off", frame);
    custom("Checkbox Background Off Hover", lighter(frame));
    custom("Checkbox Background Off Active", darker(frame));
    custom("Checkbox Background On", accent);
    custom("Checkbox Background On Hover", lighter(accent));
    custom("Checkbox Background On Active", darker(accent));
    custom("Checkbox Knob Off", text);
    custom("Checkbox Knob Off Hover", lighter(text));
    custom("Checkbox Knob Off Active", darker(text));
    custom("Checkbox Knob On", accentText);
    custom("Checkbox Knob On Hover", lighter(accentText));
    custom("Checkbox Knob On Active", darker(accentText));

    custom("Radio Ring Off", lighter(frame));
    custom("Radio Ring Off Hover", lighter(lighter(frame)));
    custom("Radio Ring Off Active", frame);
    custom("Radio Ring On", accent);
    custom("Radio Ring On Hover", lighter(accent));
    custom("Radio Ring On Active", darker(accent));
    custom("Radio Dot On", accent);
    custom("Radio Dot On Hover", lighter(accent));
    custom("Radio Dot On Active", darker(accent));
    custom("Radio Layer Off Hover", text, 0.08f);
    custom("Radio Layer Off Active", text, 0.12f);
    custom("Radio Layer On Hover", accent, 0.08f);
    custom("Radio Layer On Active", accent, 0.12f);

    custom("Tooltip Background", background);
    custom("Tooltip Foreground", accent);
    custom("Tooltip Border", accent);

    custom("Drag Background", frame);
    custom("Drag Background Hover", lighter(frame));
    custom("Drag Background Active", accent);
    custom("Drag Middleground", mix(frame, accent, 0.4f));
    custom("Drag Middleground Hover", mix(frame, accent, 0.6f));
    custom("Drag Middleground Active", darker(accent));
    custom("Drag Foreground", text);
    custom("Drag Foreground Hover", lighter(text));
    custom("Drag Foreground Active", accentText);

    custom("Glow Popup In", accent, 0.4f);
    custom("Glow Popup Out", accent, 0.f);

    (void)geode::utils::file::writeString(getThemeDataPath(), json.dump(4));
}
