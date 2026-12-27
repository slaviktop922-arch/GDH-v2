#include "../replayEngine.hpp"
#include "../config.hpp"

using namespace GDH;

std::string ReplayEngine::macroName(std::string name) {
    if (name.size() > 4 && name.compare(name.size() - 4, 4, ".re4") == 0) {
        name.resize(name.size() - 4);
    }
    return name;
}

std::string ReplayEngine::readMacroFile(const asp::fs::Path& path, MacroFile& macro) {
    auto fileRes = geode::utils::file::readBinary(path);
    if (!fileRes) return "Failed to open Replay";

    auto data = std::move(fileRes).unwrap();
    size_t offset = 0;
    auto readBytes = [&data, &offset](void* out, size_t size) {
        if (offset + size > data.size()) return false;
        std::memcpy(out, data.data() + offset, size);
        offset += size;
        return true;
    };

    char header[3];
    if (!readBytes(header, sizeof(header))) return "Invalid Replay format";
    if (header[0] != 'R' || header[1] != 'E' || header[2] != '4') return "Invalid Replay format";

    MacroFile result;
    if (!readBytes(&result.tps, sizeof(result.tps))) return "Invalid Replay format";
    if (!std::isfinite(result.tps) || result.tps < 1.f) return "Invalid Replay TPS";

    uint64_t physicSize = 0;
    if (!readBytes(&physicSize, sizeof(physicSize))) return "Invalid Replay format";
    if (physicSize > (data.size() - offset) / 25) return "Invalid Replay format";
    result.physic.resize(physicSize);

    for (auto& p : result.physic) {
        if (!readBytes(&p.frame, sizeof(p.frame))
            || !readBytes(&p.x, sizeof(p.x))
            || !readBytes(&p.y, sizeof(p.y))
            || !readBytes(&p.y_accel, sizeof(p.y_accel))) {
            return "Invalid Replay format";
        }

        uint8_t p2 = 0;
        if (!readBytes(&p2, 1)) return "Invalid Replay format";
        p.isPlayer2 = p2 != 0;
    }

    uint64_t inputSize = 0;
    if (!readBytes(&inputSize, sizeof(inputSize))) return "Invalid Replay format";
    if (inputSize > (data.size() - offset) / 14) return "Invalid Replay format";
    result.input.resize(inputSize);

    for (auto& i : result.input) {
        if (!readBytes(&i.frame, sizeof(i.frame))) return "Invalid Replay format";

        uint8_t down = 0;
        if (!readBytes(&down, 1)) return "Invalid Replay format";
        i.down = down != 0;

        int32_t button = 0;
        if (!readBytes(&button, sizeof(button))) return "Invalid Replay format";
        i.button = static_cast<int>(button);

        uint8_t p2 = 0;
        if (!readBytes(&p2, 1)) return "Invalid Replay format";
        i.isPlayer2 = p2 != 0;
    }

    char meta[8];
    if (readBytes(meta, sizeof(meta)) && std::memcmp(meta, "RE41META", sizeof(meta)) == 0) {
        uint8_t legacy = 0;
        readBytes(&legacy, 1);
        result.legacyFrame = legacy != 0;

        int32_t seed = 0;
        readBytes(&seed, sizeof(seed));
        result.seed = static_cast<int>(seed);

        uint64_t restartsSize = 0;
        readBytes(&restartsSize, sizeof(restartsSize));
        if (restartsSize > (data.size() - offset) / sizeof(uint64_t)) return "Invalid Replay format";
        result.restarts.resize(restartsSize);
        for (auto& restart : result.restarts) readBytes(&restart.frame, sizeof(restart.frame));
    }

    macro = std::move(result);
    return "";
}

bool ReplayEngine::writeMacroFile(const asp::fs::Path& path, const MacroFile& macro) {
    geode::ByteVector data;
    auto appendBytes = [&data](const void* ptr, size_t size) {
        const auto* bytes = static_cast<const uint8_t*>(ptr);
        data.insert(data.end(), bytes, bytes + size);
    };

    appendBytes("RE4", 3);
    appendBytes(&macro.tps, sizeof(macro.tps));

    uint64_t physicSize = macro.physic.size();
    appendBytes(&physicSize, sizeof(physicSize));

    for (const auto& p : macro.physic) {
        appendBytes(&p.frame, sizeof(p.frame));
        appendBytes(&p.x, sizeof(p.x));
        appendBytes(&p.y, sizeof(p.y));
        appendBytes(&p.y_accel, sizeof(p.y_accel));

        uint8_t p2 = p.isPlayer2 ? 1 : 0;
        appendBytes(&p2, 1);
    }

    uint64_t inputSize = macro.input.size();
    appendBytes(&inputSize, sizeof(inputSize));

    for (const auto& i : macro.input) {
        appendBytes(&i.frame, sizeof(i.frame));

        uint8_t down = i.down ? 1 : 0;
        appendBytes(&down, 1);

        int32_t button = static_cast<int32_t>(i.button);
        appendBytes(&button, sizeof(button));

        uint8_t p2 = i.isPlayer2 ? 1 : 0;
        appendBytes(&p2, 1);
    }

    appendBytes("RE41META", 8);

    uint8_t legacy = macro.legacyFrame ? 1 : 0;
    appendBytes(&legacy, 1);

    int32_t seed = static_cast<int32_t>(macro.seed);
    appendBytes(&seed, sizeof(seed));

    uint64_t restartsSize = macro.restarts.size();
    appendBytes(&restartsSize, sizeof(restartsSize));
    for (const auto& restart : macro.restarts) appendBytes(&restart.frame, sizeof(restart.frame));

    return geode::utils::file::writeBinary(path, data).isOk();
}

std::string ReplayEngine::save(const std::string& replay_name) {
    if (replay_name.empty())
        return "Empty macro name is not allowed";

    if (m_inputFrames.empty())
        return "Replay doesn't have actions";

    auto& config = Config::get();

    MacroFile macro;
    macro.tps = config.get<float>("invisible.tps::value", 240.f);
    macro.legacyFrame = legacyFrame;
    macro.seed = m_seed != 0 ? m_seed : config.get<int>("level.derandomizer::seed", 1);
    macro.physic = m_physicFrames;
    macro.input = m_inputFrames;
    macro.restarts = m_restarts;

    if (!writeMacroFile(getFolderMacroPath() / (replay_name + ".re4"), macro)) {
        return "Failed to save Replay";
    }

    return "Replay Saved";
}

std::string ReplayEngine::load(const std::string& replay_name) {
    MacroFile macro;
    auto result = readMacroFile(getFolderMacroPath() / (replay_name + ".re4"), macro);
    if (!result.empty()) return result;

    set_tps(macro.tps);

    if (macro.seed != 0) Config::get().set<int>("level.derandomizer::seed", macro.seed);

    clear();
    m_physicFrames = std::move(macro.physic);
    m_inputFrames = std::move(macro.input);
    m_restarts = std::move(macro.restarts);
    legacyFrame = macro.legacyFrame;
    m_seed = macro.seed;

    return "Replay Loaded";
}

std::string ReplayEngine::merge_macros(const std::string& player1, const std::string& player2, const std::string& output, bool removeP2FromP1, bool removeP1FromP2) {
    auto firstName = macroName(player1);
    auto secondName = macroName(player2);
    auto outputName = macroName(output);

    if (firstName.empty() || secondName.empty()) return "Select both macros";
    if (outputName.empty()) return "Empty macro name is not allowed";

    MacroFile first;
    auto result = readMacroFile(getFolderMacroPath() / (firstName + ".re4"), first);
    if (!result.empty()) return "P1: " + result;

    MacroFile second;
    result = readMacroFile(getFolderMacroPath() / (secondName + ".re4"), second);
    if (!result.empty()) return "P2: " + result;

    if (std::abs(first.tps - second.tps) > 0.01f) {
        return "Macros have different TPS";
    }

    if (first.legacyFrame != second.legacyFrame) {
        return "Macros have different frame format (RE 4.0 and RE 4.1)";
    }

    auto hasPlayer = [](const auto& frames, bool player2) {
        return std::any_of(frames.begin(), frames.end(), [player2](const auto& frame) {
            return frame.isPlayer2 == player2;
        });
    };

    if (hasPlayer(first.physic, true) || hasPlayer(first.input, true)) {
        if (!removeP2FromP1) {
            return "P1 macro contains Player 2 data. Enable Force clean P2 or remove P2 actions in the editor.";
        }

        std::erase_if(first.physic, [](const auto& frame) { return frame.isPlayer2; });
        std::erase_if(first.input, [](const auto& input) { return input.isPlayer2; });
    }

    if (hasPlayer(second.physic, false) || hasPlayer(second.input, false)) {
        if (!removeP1FromP2) {
            return "P2 macro contains Player 1 data. Enable Force clean P1 or remove P1 actions in the editor.";
        }

        std::erase_if(second.physic, [](const auto& frame) { return !frame.isPlayer2; });
        std::erase_if(second.input, [](const auto& input) { return !input.isPlayer2; });
    }

    for (auto& frame : first.physic) frame.isPlayer2 = false;
    for (auto& input : first.input) input.isPlayer2 = false;
    for (auto& frame : second.physic) frame.isPlayer2 = true;
    for (auto& input : second.input) input.isPlayer2 = true;

    first.physic.insert(first.physic.end(), second.physic.begin(), second.physic.end());
    first.input.insert(first.input.end(), second.input.begin(), second.input.end());

    std::stable_sort(first.physic.begin(), first.physic.end(), [](const auto& left, const auto& right) {
        return left.frame < right.frame;
    });

    std::stable_sort(first.input.begin(), first.input.end(), [](const auto& left, const auto& right) {
        return left.frame < right.frame;
    });

    if (first.input.empty()) {
        return "Macros don't have actions";
    }

    if (first.seed == 0) first.seed = second.seed;

    if (!writeMacroFile(getFolderMacroPath() / (outputName + ".re4"), first)) {
        return "Failed to save merged macro";
    }

    return "Merged macro saved: " + outputName;
}

std::string ReplayEngine::export_text() {
    auto text = fmt::format("{}\n", Config::get().get<float>("invisible.tps::value", 240.f));

    // button 0 is a restart of the level
    for (const auto& restart : m_restarts) {
        text += fmt::format("{} 1 0 1\n", restart.frame);
    }

    for (const auto& input : m_inputFrames) {
        text += fmt::format("{} {} {} {}\n", input.frame, input.down ? 1 : 0, input.button, input.isPlayer2 ? 0 : 1);
    }

    return text;
}

void ReplayEngine::import_text(const std::string& text) {
    clear();

    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)) {
        std::istringstream ss(line);
        std::vector<double> values(std::istream_iterator<double>(ss), {});
        if (values.empty()) continue;

        auto frame = static_cast<uint64_t>(std::max(0.0, values[0]));

        if (values.size() == 1 && frame > 0) {
            set_tps(static_cast<float>(values[0]));
        }
        else if (values.size() == 4 && values[2] == 0) {
            m_restarts.push_back({frame});
        }
        else if (values.size() == 4) {
            m_inputFrames.push_back({frame, values[1] != 0, static_cast<int>(values[2]), values[3] == 0});
        }
        else if (values.size() == 3) {
            m_inputFrames.push_back({frame, values[1] != 0, 1, values[2] != 0});
        }
    }
}

void ReplayEngine::clear() {
    m_physicFrames.clear();
    m_inputFrames.clear();
    m_restarts.clear();
    m_physicIndex = 0;
    m_inputIndex = 0;
    m_lastMode = state::disable; // indexes will be updated on the next frame
    legacyFrame = Config::get().get<bool>("engine::legacy_frame", false);
    m_seed = 0;
}