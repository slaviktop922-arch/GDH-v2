#include <Geode/Geode.hpp>
#include "../../core/gui.hpp"

GUI_HACK_CREATE("Cosmetic", "Disable Gravity Effect", "Disables the effect that happens upon changing gravity", false);

$execute {
    auto& gui = GDH::Gui::get();
    auto& hack = gui.getWindow("Cosmetic").findHackByName("Disable Gravity Effect");   
    hack.setGameVariableID(GameVar::DisableGravityEffect);
}   