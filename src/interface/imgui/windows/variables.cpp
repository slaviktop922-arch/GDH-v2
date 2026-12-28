#if defined(GEODE_IS_DESKTOP) || defined(GEODE_IS_ANDROID)
#include "imgui.h"
#include <Geode/Geode.hpp>
#include "../../../core/gui.hpp"
#include "../../../core/variables.hpp"
#include <imgui_stdlib.h>
#include <imgui-cocos.hpp>
#include "../widgetH.hpp"

$execute {
    auto& gui = GDH::Gui::get();
    auto& window = gui.getWindow("Variables");

    window.setCustomWindowImGui([] {
        using Type = GDH::Variables::Type;

        static int type_index = 0;
        static int item_index[3] = {};
        static float action_value = 0.f;

        auto& locked = GDH::Variables::locked;
        const auto& types = GDH::Variables::categories;
        const float width = ImGui::GetContentRegionAvail().x;

        ImGui::SetNextItemWidth(width);
        if (ImGui::BeginCombo("##TypeVars", types[type_index].c_str())) {
            for (int i = 0; i < types.size(); i++) {
                if (ImGui::Selectable(types[i].c_str(), i == type_index)) type_index = i;
            }
            ImGui::EndCombo();
        }

        const auto& items = GDH::Variables::getItems(type_index);
        int& index = item_index[type_index];

        ImGui::SetNextItemWidth(width);
        if (ImGui::BeginCombo("##ItemVars", items[index].name, ImGuiComboFlags_HeightLarge)) {
            for (int i = 0; i < items.size(); i++) {
                std::string name = items[i].name;
                if (locked.contains({type_index, i})) name += " (locked)";
                if (ImGui::Selectable(name.c_str(), i == index)) index = i;
            }
            ImGui::EndCombo();
        }

        const auto& item = items[index];
        const auto key = std::make_pair(type_index, index);

        if (type_index == 0) ImGuiH::Checkbox("Player 2", &GDH::Variables::player2);

        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
        ImGui::TextDisabled("%s", GDH::Variables::getStatus(type_index).c_str());
        ImGui::PopTextWrapPos();

        double value = 0;
        bool available = GDH::Variables::get(type_index, index, value);

        auto apply = [&](double newValue) {
            GDH::Variables::set(type_index, index, newValue);
            if (locked.contains(key)) locked[key] = newValue;
        };

        ImGui::BeginDisabled(!available);
        ImGui::SetNextItemWidth(width);

        switch (item.type) {
            case Type::Float: {
                float v = static_cast<float>(value);
                if (ImGui::InputFloat("##ValueVar", &v, 0.f, 0.f, "%.3f")) apply(v);
                break;
            }
            case Type::Int: {
                int v = static_cast<int>(value);
                if (ImGui::InputInt("##ValueVar", &v)) apply(v);
                break;
            }
            case Type::Bool: {
                bool v = value != 0;
                if (ImGuiH::Checkbox(item.name, &v)) apply(v);
                break;
            }
            case Type::Combo: {
                int v = std::clamp(static_cast<int>(value), 0, static_cast<int>(item.choices.size()) - 1);
                if (ImGui::BeginCombo("##ValueVar", item.choices[v].c_str())) {
                    for (int i = 0; i < item.choices.size(); i++) {
                        if (ImGui::Selectable(item.choices[i].c_str(), i == v)) apply(i);
                    }
                    ImGui::EndCombo();
                }
                break;
            }
            case Type::ReadOnly: {
                std::string text;
                if (available) text = value == std::floor(value) ? std::to_string(static_cast<long long>(value)) : fmt::format("{:.3f}", value);
                ImGui::InputText("##ValueVar", &text, ImGuiInputTextFlags_ReadOnly);
                break;
            }
            case Type::Action: {
                ImGui::SetNextItemWidth(width * 0.6f);
                ImGui::InputFloat("##ValueVar", &action_value, 0.f, 0.f, "%g");
                ImGui::SameLine();
                if (ImGuiH::Button("Apply", {ImGui::GetContentRegionAvail().x, 0.f})) apply(action_value);
                break;
            }
        }

        ImGui::EndDisabled();

        if (type_index != 2 && item.type != Type::ReadOnly && item.type != Type::Action) {
            bool isLocked = locked.contains(key);
            ImGui::BeginDisabled(!available && !isLocked);
            if (ImGuiH::Checkbox("Lock", &isLocked)) {
                if (isLocked) locked[key] = value;
                else locked.erase(key);
            }
            ImGui::EndDisabled();
            ImGuiH::Tooltip("Keep this value every frame", ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled));
        }
        ImGui::SetWindowSize({ImGui::GetWindowSize().x, 0.f});
    });
}
#endif
