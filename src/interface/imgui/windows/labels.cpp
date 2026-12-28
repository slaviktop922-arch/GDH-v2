#if defined(GEODE_IS_DESKTOP) || defined(GEODE_IS_ANDROID)
#include "imgui.h"
#include <imgui_internal.h>
#include <imgui-cocos.hpp>
#include <imgui_stdlib.h>
#include "../../../core/gui.hpp"
#include "../../../core/config.hpp"
#include "../../../core/labels.hpp"
#include "../widget_helper.hpp"
#include "../widgetH.hpp"
#include "../layout.hpp"

GDH::Labels::Corner g_editCorner = GDH::Labels::Corner::Top_Left;
GDH::Labels::Corner g_popupCorner;
int g_popupId = 0;
bool g_openPopup = false;
bool g_openEmojiPopup = false;
bool g_editPopup = false;
bool g_updateSize = false;

float g_newLabelSize = 0.35f;
std::array<float, 4> g_newLabelColor = { 1.0f, 1.0f, 1.0f, 0.30f };

// hate imgui and cocos, but it's actually real to load cocos sprites into imgui
static bool emojiButton(char const* tag) {
    auto frame = cocos2d::CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName(GDH::Labels::getEmojiFrame(tag));

    ImGui::PushID(tag);

    float rowHeight = ImGui::GetFrameHeight();
    bool clicked = ImGuiH::Button("##emoji", {ImGui::GetContentRegionAvail().x, rowHeight});

    auto min = ImGui::GetItemRectMin();
    auto* drawList = ImGui::GetWindowDrawList();
    float iconSize = rowHeight - 6.f;
    float iconX = min.x + ImGui::GetStyle().FramePadding.x + 2.f;
    float iconY = min.y + 3.f;
    float textX = iconX;

    if (frame) {
        auto* texture = frame->getTexture();
        auto rect = frame->getRectInPixels();
        float texWidth = static_cast<float>(texture->getPixelsWide());
        float texHeight = static_cast<float>(texture->getPixelsHigh());

        float left = rect.origin.x / texWidth;
        float top = rect.origin.y / texHeight;
        std::array<ImVec2, 4> uv;

        if (frame->isRotated()) {
            float right = (rect.origin.x + rect.size.height) / texWidth;
            float bottom = (rect.origin.y + rect.size.width) / texHeight;
            uv = {{{right, top}, {right, bottom}, {left, bottom}, {left, top}}};
        } else {
            float right = (rect.origin.x + rect.size.width) / texWidth;
            float bottom = (rect.origin.y + rect.size.height) / texHeight;
            uv = {{{left, top}, {right, top}, {right, bottom}, {left, bottom}}};
        }

        float drawW = iconSize;
        float drawH = iconSize;
        float aspect = rect.size.width / rect.size.height;
        if (aspect > 1.f) drawH /= aspect;
        else drawW *= aspect;

        ImVec2 p1 = {iconX + (iconSize - drawW) * 0.5f, iconY + (iconSize - drawH) * 0.5f};
        ImVec2 p2 = {p1.x + drawW, p1.y};
        ImVec2 p3 = {p2.x, p1.y + drawH};

        drawList->AddImageQuad(
            (ImTextureID)(std::uintptr_t)texture->getName(),
            p1, p2, p3, {p1.x, p3.y},
            uv[0], uv[1], uv[2], uv[3]
        );
        textX = iconX + iconSize + 8.f;
    }

    ImVec4 textColor = ImGuiH::colorTable[
        ImGui::IsItemActive() ? ImGuiH::Button_Foreground_Active :
        ImGui::IsItemHovered() ? ImGuiH::Button_Foreground_Hover :
        ImGuiH::Button_Foreground
    ];
    drawList->AddText(
        {textX, min.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f},
        ImGui::ColorConvertFloat4ToU32(textColor),
        tag
    );

    ImGui::PopID();
    return clicked;
}

void drawLabelCornerControls(GDH::Labels::Corner corner) {  
    if (g_updateSize) {
        g_updateSize = false;
        ImGui::SetWindowSize({ImGui::GetWindowSize().x, 0});
    } 

    ImGui::PushID(static_cast<int>(corner));
    ImGui::Spacing();
    
    if (ImGuiH::Button("Add a label")) {
        g_popupCorner = corner;
        g_openPopup = true;
    } ImGui::SameLine();

    if (ImGuiH::Button("Add Emoji")) {
        g_popupCorner = corner;
        g_openEmojiPopup = true;
    } ImGui::SameLine();

    ImGui::TextDisabled("?");
    ImGuiH::Tooltip("Labels are shown top-to-bottom in their corners as added here.\n"
                    "Text labels support variables that get substituted to different things like current date, level progress, etc.\n"
                    "Spacing labels add pixel spacing between text labels.\n"
                    "'Add a label' button adds a label with a pre-set text, there can be any number of any type of labels.\n"
                    "Every label has its own color and size.\n"
                    "A single text label may contain any number of variables. Add a few examples and change them around to get the feel for it.", ImGui::IsItemHovered());
    
    auto& manager = GDH::Labels::Manager::get();
    auto& currentLabels = manager.labels[corner];

    if (currentLabels.empty()) {
        ImGui::Spacing();
        ImGui::TextDisabled("No labels in this corner");
    } else {
        int id = 0;
        for (auto &label : currentLabels) {
            ImGui::PushID(id++);
            if (ImGuiH::Button("E")) {
                g_editPopup = true;
                g_popupCorner = corner;
                g_popupId = id - 1;
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            
            if (!label.enabled) ImGui::BeginDisabled(true);
            if (label.type == GDH::Labels::LabelType::Text) {
                ImGui::InputText("##TextInput", &label.text);
            } else if (label.type == GDH::Labels::LabelType::CheatIndicator) {
                ImGuiH::DragFloat("##CISize", &label.size, 1.0f, 1.0f, 256.0f, "Indicator Size: %.1fpx");
            } else if (label.type == GDH::Labels::LabelType::Spacing) {
                ImGuiH::DragFloat("##Spacing", &label.size, 1.0f, 1.0f, 256.0f, "Spacing: %.1fpx");
            }
            if (!label.enabled) ImGui::EndDisabled();
            
            ImGui::PopID();
        }
    }
    
    ImGui::PopID();
}

$execute {
    auto& gui = GDH::Gui::get();
    auto& config = Config::get();
    auto& window = gui.getWindow("Labels");
    auto& layout = GDH::Layout::Manager::get();

    window.setCustomWindowImGui([&config, &gui, &layout] {
        auto& manager = GDH::Labels::Manager::get();
        ImGuiWidgetConfig::Checkbox("Disable All", "labels::disable_all", false);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGuiH::DragFloat("##LabelCorPadDrag", &manager.cornerPadding, 1.0f, 0.0f, 256.0f, "Corner Padding: %.1fpx");
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
        ImGuiH::DragFloat("##LabelMidPadDrag", &manager.midPadding, 1.0f, 0.0f, 256.0f, "Mid-label Padding: %.1fpx");

        static const char* cornerNames[] = {
            "Top Left", "Top Center", "Top Right",
            "Center Left", "Center Center", "Center Right",
            "Bottom Left", "Bottom Center", "Bottom Right"
        };

        int currentCorner = static_cast<int>(g_editCorner);
        if (ImGui::Combo("Corner", &currentCorner, cornerNames, IM_ARRAYSIZE(cornerNames))) {
            g_editCorner = static_cast<GDH::Labels::Corner>(currentCorner);
        }

        ImGui::Separator();
        drawLabelCornerControls(g_editCorner);
        
        if (g_openPopup) {
            ImGui::OpenPopup("Add a label##Modal");
            g_openPopup = false;
        }

        ImVec4 bgColor = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
        bgColor.w = 1.0f;
        ImGui::PushStyleColor(ImGuiCol_WindowBg, bgColor);
        
        if (ImGui::BeginPopupModal("Add a label##Modal", 0, ImGuiWindowFlags_AlwaysAutoResize)) {
            auto glow_in = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_In]);
            auto glow_out = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Out]);
            ImGuiH::GlowWindow(glow_in, glow_out);
            
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGui::ColorEdit4("##Color", g_newLabelColor.data());
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
            ImGuiH::DragFloat("##Size", &g_newLabelSize, 0.1f, 0.1f, 4.0f, "Size: %.1f");
            
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            auto addTemplate = [&](GDH::Labels::LabelTemplate const& tpl) {
                std::string_view name(tpl.name);
                if (name == "Spacing") {
                    manager.labels[g_popupCorner].push_back(GDH::Labels::Label(g_newLabelSize));
                } else if (name == "Cheat Indicator") {
                    manager.labels[g_popupCorner].push_back(GDH::Labels::Label(1.f, GDH::Labels::LabelType::CheatIndicator));

                    auto& hack = gui.getWindow("Level").findHackByName("Cheat Indicator");
                    if (!hack.getEnabled()) hack.enable();
                } else {
                    bool isRainbowButton = name == "Rainbow Text";
                    bool isCPSButton = name.contains("CPS Counter");
                    bool isNoclip = (name == "Death Counter" || name == "Noclip Accuracy (%)");

                    if (isRainbowButton) g_newLabelColor[3] = 0.85f;

                    manager.labels[g_popupCorner].push_back(
                        GDH::Labels::Label(tpl.value, g_newLabelColor, g_newLabelSize, isRainbowButton, isCPSButton, isNoclip)
                    );

                    if (isRainbowButton) g_newLabelColor[3] = 0.30f;
                }

                g_updateSize = true;
                ImGui::CloseCurrentPopup();
            };

            auto const& mainTemplates = GDH::Labels::getMainTemplates();
            auto const& variableTemplates = GDH::Labels::getVariableTemplates();
            float buttonWidth = layout.multipleScale(270.f);

            if (ImGui::BeginTable("##LabelTemplates", 2, ImGuiTableFlags_SizingFixedSame)) {
                size_t rows = std::max(mainTemplates.size(), variableTemplates.size());
                for (size_t i = 0; i < rows; i++) {
                    ImGui::TableNextColumn();
                    if (i < mainTemplates.size() && ImGuiH::Button(mainTemplates[i].name, {buttonWidth, 0.f})) {
                        addTemplate(mainTemplates[i]);
                    }

                    ImGui::TableNextColumn();
                    if (i < variableTemplates.size() && ImGuiH::Button(variableTemplates[i].name, {buttonWidth, 0.f})) {
                        addTemplate(variableTemplates[i]);
                    }
                }
                ImGui::EndTable();
            }

            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

            if (ImGuiH::Button("Close", {ImGui::GetContentRegionAvail().x, 0.f})) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();

        if (g_openEmojiPopup) {
            ImGui::OpenPopup("Add Emoji##Modal");
            g_openEmojiPopup = false;
        }

        if (ImGui::BeginPopupModal("Add Emoji##Modal", 0, ImGuiWindowFlags_AlwaysAutoResize)) {
            auto glow_in = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_In]);
            auto glow_out = ImGui::ColorConvertFloat4ToU32(ImGuiH::colorTable[ImGuiH::Glow_Popup_Out]);
            ImGuiH::GlowWindow(glow_in, glow_out);

            ImGui::BeginChild("##EmojiList", {layout.multipleScale(290.f), layout.multipleScale(680.f)}, false, ImGuiWindowFlags_AlwaysVerticalScrollbar);
            for (auto& tag : GDH::Labels::getEmojiTags()) {
                if (!emojiButton(tag.c_str())) continue;

                GDH::Labels::Manager::get().labels[g_popupCorner].push_back(
                    GDH::Labels::Label(tag, g_newLabelColor, g_newLabelSize)
                );
                g_updateSize = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndChild();

            if (ImGuiH::Button("Close", {layout.multipleScale(290.f), 0})) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (g_editPopup) {
            ImGui::OpenPopup("Editing the label");
            g_editPopup = false;
        }

        if (ImGui::BeginPopup("Editing the label")) {
            auto& targetLabels = manager.labels[g_popupCorner];
            auto& currentLabel = targetLabels[g_popupId];

            ImGuiH::Checkbox("Enabled", &currentLabel.enabled);
            if (!currentLabel.enabled) ImGui::BeginDisabled(true);
            
            const char* typeName = (currentLabel.type == GDH::Labels::LabelType::Text) ? "Text" :
                                (currentLabel.type == GDH::Labels::LabelType::CheatIndicator) ? "Cheat Indicator" : "Spacing";
                
            if (ImGui::BeginCombo("Label Type", typeName)) {
                if (ImGui::Selectable("Text", currentLabel.type == GDH::Labels::LabelType::Text)) {
                    currentLabel.type = GDH::Labels::LabelType::Text;
                }
                if (ImGui::Selectable("Cheat Indicator", currentLabel.type == GDH::Labels::LabelType::CheatIndicator)) {
                    currentLabel.type = GDH::Labels::LabelType::CheatIndicator;
                }
                if (ImGui::Selectable("Spacing", currentLabel.type == GDH::Labels::LabelType::Spacing)) {
                    currentLabel.type = GDH::Labels::LabelType::Spacing;
                }
                ImGui::EndCombo();
            }
            
            if (currentLabel.type == GDH::Labels::LabelType::Text) {
                ImGui::InputText("Label Text", &currentLabel.text);
                ImGui::ColorEdit4("Color", currentLabel.color.data());
                
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
                ImGui::Text("Color Action:");
                ImGuiH::Checkbox("Rainbow", &currentLabel.rainbow); ImGui::SameLine();
                ImGuiH::Checkbox("CPS", &currentLabel.cps); ImGui::SameLine();
                ImGuiH::Checkbox("Noclip", &currentLabel.noclip);
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
                
                ImGuiH::DragFloat("Size", &currentLabel.size, 0.1f, 0.1f, 4.0f);

                if (ImGui::BeginCombo("Font", currentLabel.font.c_str(), ImGuiComboFlags_HeightLarge)) {
                    for (auto& font : GDH::Labels::fonts) {
                        if (ImGui::Selectable(font.c_str(), currentLabel.font == font)) currentLabel.font = font;
                    }
                    ImGui::EndCombo();
                }
            } else if (currentLabel.type == GDH::Labels::LabelType::CheatIndicator) {
                ImGuiH::DragFloat("Size", &currentLabel.size, 0.1f, 0.1f, 4.0f);
                ImGuiH::DragFloat("Opacity", &currentLabel.color[3], 0.01f, 0.f, 1.f);
            } else if (currentLabel.type == GDH::Labels::LabelType::Spacing) {
                ImGuiH::DragFloat("##Spacing", &currentLabel.size, 1.0f, 1.0f, 256.0f, "Spacing: %.1fpx");
            }
            
            if (!currentLabel.enabled) ImGui::EndDisabled();
            
            if (ImGuiH::Button("Delete")) {
                targetLabels.erase(targetLabels.begin() + g_popupId);
                g_updateSize = true;
                ImGui::CloseCurrentPopup();
            }
            
            ImGui::SameLine();
            ImGui::BeginDisabled(g_popupId == 0);
            if (ImGuiH::Button("Move up")) {
                std::swap(targetLabels[g_popupId - 1], targetLabels[g_popupId]);
                g_popupId--;
            }
            ImGui::EndDisabled();
            
            ImGui::SameLine();
            ImGui::BeginDisabled(g_popupId == static_cast<int>(targetLabels.size()) - 1);
            if (ImGuiH::Button("Move down")) {
                std::swap(targetLabels[g_popupId], targetLabels[g_popupId + 1]);
                g_popupId++;
            }
            ImGui::EndDisabled();
            
            ImGui::EndPopup();
        }
    });
}
#endif