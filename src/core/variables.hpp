#pragma once
#include <Geode/Geode.hpp>

namespace GDH::Variables {
    enum class Type { Float, Int, Bool, Combo, ReadOnly, Action };

    struct Item {
        const char* name;
        Type type;
        std::vector<std::string> choices = {};
    };

    inline const std::vector<std::string> categories = {"Player", "Level", "Creator"};

    inline const std::vector<Item> playerItems = {
        {"X Position", Type::Float},
        {"Y Position", Type::Float},
        {"Y Velocity", Type::Float},
        {"Speed", Type::Combo, {"0.5x", "1x", "2x", "3x", "4x"}},
        {"Gravity", Type::Float},
        {"Mini", Type::Bool},
        {"Upside Down", Type::Bool},
        {"Rotation", Type::ReadOnly},
    };

    inline const std::vector<Item> levelItems = {
        {"Attempt", Type::Int},
        {"Total Attempts", Type::Int},
        {"Total Jumps", Type::Int},
        {"Normal %", Type::Int},
        {"Practice %", Type::Int},
        {"Time Warp", Type::Float},
        {"Camera Zoom", Type::Float},
        {"Progress %", Type::ReadOnly},
        {"Level Time", Type::ReadOnly},
        {"Song ID", Type::ReadOnly},
        {"Level ID", Type::ReadOnly},
    };

    inline const std::vector<Item> creatorItems = {
        {"Position X", Type::Float},
        {"Position Y", Type::Float},
        {"Move X", Type::Action},
        {"Move Y", Type::Action},
        {"Rotation", Type::Float},
        {"Rotate", Type::Action},
        {"Scale", Type::Float},
        {"Scale X", Type::Float},
        {"Scale Y", Type::Float},
        {"Z Layer", Type::Combo, {"B5", "B4", "B3", "B2", "B1", "Default", "T1", "T2", "T3", "T4"}},
        {"Z Order", Type::Int},
        {"Editor Layer", Type::Int},
        {"Editor Layer 2", Type::Int},
        {"Add Group", Type::Action},
        {"Remove Group", Type::Action},
        {"Dont Fade", Type::Bool},
        {"Dont Enter", Type::Bool},
        {"No Glow", Type::Bool},
        {"No Touch", Type::Bool},
        {"High Detail", Type::Bool},
        {"Current Layer", Type::Int},
        {"Editor Zoom", Type::Float},
        {"Build Object ID", Type::Int},
    };

    extern bool player2;

    extern std::map<std::pair<int, int>, double> locked;

    const std::vector<Item>& getItems(int category);
    std::string getStatus(int category);

    bool get(int category, int index, double& value);
    void set(int category, int index, double value);
}