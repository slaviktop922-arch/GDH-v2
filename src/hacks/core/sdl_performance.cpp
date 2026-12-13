#ifdef GEODE_IS_MACOS

#include <Geode/Geode.hpp>
#include "../../core/gui.hpp"
#include "../../core/config.hpp"
#include "../../interface/imgui/widgetH.hpp"

GUI_HACK_CREATE("Invisible", "FPS", "Controls the SDL Mod framerate limit", false);
GUI_HACK_CREATE("Invisible", "Vertical Sync", "Controls the SDL Mod VSync setting", false);
GUI_HACK_CREATE("Core", "Free Window Resize", "Allows free window resizing (requires a game restart)", false);

$execute {
    auto& gui = GDH::Gui::get();
    auto& config = Config::get();

    auto& fps = gui.getWindow("Invisible").findHackByName("FPS");
    fps.setEarlyInit(false);
    auto valueKey = fps.formatAdditionalSetting("value");

    fps.setHandler([&gui, &config, valueKey](bool enabled) {
        static auto sdl = geode::Loader::get()->getLoadedMod("zmx.sdl");
        if (!sdl) return;

        auto& vsync = gui.getWindow("Invisible").findHackByName("Vertical Sync");
        if (enabled) vsync.disable();

        auto value = std::clamp(config.get<float>(valueKey, 60.f), 10.f, 10000.f);
        sdl->setSettingValue<bool>("uncap-framerate", false);
        sdl->setSettingValue<int>("framerate-limit", static_cast<int>(std::round(value)));
        sdl->setSettingValue<bool>("disable-vsync", enabled || !vsync.getEnabled());
    });

    auto& vsync = gui.getWindow("Invisible").findHackByName("Vertical Sync");
    vsync.setEarlyInit(false);
    vsync.setHandler([&gui](bool enabled) {
        static auto sdl = geode::Loader::get()->getLoadedMod("zmx.sdl");
        if (!sdl) return;

        if (enabled) {
            auto& fps = gui.getWindow("Invisible").findHackByName("FPS");
            if (fps.getEnabled()) fps.disable();
        }

        sdl->setSettingValue<bool>("disable-vsync", !enabled);
    });

    auto& freeResize = gui.getWindow("Core").findHackByName("Free Window Resize");
    freeResize.setEarlyInit(false);
    freeResize.setHandler([](bool enabled) {
        static auto sdl = geode::Loader::get()->getLoadedMod("zmx.sdl");
        if (!sdl) return;

        sdl->setSettingValue<bool>("unlock-aspect-ratio", enabled);
        ImGuiH::AddPopup("Restart the game to apply window resize changes");
    });
}

$on_game(ModsLoaded) {
    static auto sdl = geode::Loader::get()->getLoadedMod("zmx.sdl");

    auto& gui = GDH::Gui::get();
    auto& fps = gui.getWindow("Invisible").findHackByName("FPS");
    auto& vsync = gui.getWindow("Invisible").findHackByName("Vertical Sync");
    auto& freeResize = gui.getWindow("Core").findHackByName("Free Window Resize");

    if (!sdl) {
        fps.setDisabled(true);
        vsync.setDisabled(true);
        freeResize.setDisabled(true);
        freeResize.setDesc("Requires SDL Mod (zmx.sdl) to be installed");
        return;
    }

    bool manual = sdl->getSettingValue<bool>("disable-vsync");
    bool uncap = sdl->getSettingValue<bool>("uncap-framerate");
    Config::get().set<float>(fps.formatAdditionalSetting("value"), static_cast<float>(sdl->getSettingValue<int>("framerate-limit")));
    Config::get().set<bool>(freeResize.getID(), sdl->getSettingValue<bool>("unlock-aspect-ratio"));

    fps.setEnabled(manual && !uncap);
    vsync.setEnabled(!manual);
}

#endif
