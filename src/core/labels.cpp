#include "labels.hpp"
#include "utils.hpp"
#include "replayEngine.hpp"
#include "config.hpp"

#include <json.hpp>

#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/CCScheduler.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace GDH::Labels;

static std::chrono::steady_clock::time_point g_sessionStart;
static float g_rainbowHue = 0.0f;

static const std::unordered_set<int> g_robtopLevels = {
    1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
    5001, 5002, 5003, 5004, 3001
};

static int getDecimals() {
    auto& config = Config::get();
    if (config.get<bool>("cosmetic.accurate_percentage", false))
        return config.get<int>("cosmetic.accurate_percentage::demicals", 2);
    return GameManager::sharedState()->getGameVariable(GameVar::PercentageDecimals) ? 2 : 0;
}

struct CornerProps {
    cocos2d::CCPoint anchor;
    geode::Label::Alignment align;
};

static const std::string_view getCornerKey(Corner corner) {
    switch (corner) {
        case Corner::Top_Left: return "labelsTL";
        case Corner::Top_Center: return "labelsTC";
        case Corner::Top_Right: return "labelsTR";
        case Corner::Center_Left: return "labelsCL";
        case Corner::Center_Center: return "labelsCC";
        case Corner::Center_Right: return "labelsCR";
        case Corner::Bottom_Left: return "labelsBL";
        case Corner::Bottom_Center: return "labelsBC";
        case Corner::Bottom_Right: return "labelsBR";
    }
    return "labelsTL";
}

static const CornerProps getCornerProps(Corner corner) {
    switch (corner) {
        case Corner::Top_Left:      return {{0.0f, 1.0f}, geode::Label::Alignment::Left};
        case Corner::Top_Center:    return {{0.5f, 1.0f}, geode::Label::Alignment::Center};
        case Corner::Top_Right:     return {{1.0f, 1.0f}, geode::Label::Alignment::Right};
        case Corner::Center_Left:   return {{0.0f, 1.0f}, geode::Label::Alignment::Left};
        case Corner::Center_Center: return {{0.5f, 1.0f}, geode::Label::Alignment::Center};
        case Corner::Center_Right:  return {{1.0f, 1.0f}, geode::Label::Alignment::Right};
        case Corner::Bottom_Left:   return {{0.0f, 1.0f}, geode::Label::Alignment::Left};
        case Corner::Bottom_Center: return {{0.5f, 1.0f}, geode::Label::Alignment::Center};
        case Corner::Bottom_Right:  return {{1.0f, 1.0f}, geode::Label::Alignment::Right};
    }
    return {{0.0f, 1.0f}, geode::Label::Alignment::Left};
}

static cocos2d::CCPoint getCornerPos(Corner corner, float cornerPadding, const cocos2d::CCSize& winSize, float y, float labelsHeight) {
    switch (corner) {
        case Corner::Top_Left:      return {cornerPadding, winSize.height - cornerPadding - y};
        case Corner::Top_Center:    return {winSize.width / 2.0f, winSize.height - cornerPadding - y};
        case Corner::Top_Right:     return {winSize.width - cornerPadding, winSize.height - cornerPadding - y};
        case Corner::Center_Left:   return {cornerPadding, winSize.height / 2.0f + labelsHeight / 2.0f - y};
        case Corner::Center_Center: return {winSize.width / 2.0f, winSize.height / 2.0f + labelsHeight / 2.0f - y};
        case Corner::Center_Right:  return {winSize.width - cornerPadding, winSize.height / 2.0f + labelsHeight / 2.0f - y};
        case Corner::Bottom_Left:   return {cornerPadding, cornerPadding + labelsHeight - y};
        case Corner::Bottom_Center: return {winSize.width / 2.0f, cornerPadding + labelsHeight - y};
        case Corner::Bottom_Right:  return {winSize.width - cornerPadding, cornerPadding + labelsHeight - y};
    }
    return {0, 0};
}

// from geode sources, just replaced all unicode emojies to discord-like tags
static auto const& getEmojiTable() {
    static auto const table = std::to_array<std::pair<std::u32string_view, geode::ZStringView>>({
        {U":double_exclamation_mark:", "particle_10_001.png"},
        {U":watch:", "particle_197_001.png"},
        {U":black_sun_with_rays:", "particle_281_001.png"},
        {U":skull_and_crossbones:", "particle_215_001.png"},
        {U":white_frowning_face:", "particle_240_001.png"},
        {U":gear:", "particle_200_001.png"},
        {U":high_voltage_sign:", "particle_151_001.png"},
        {U":no_entry:", "particle_203_001.png"},
        {U":white_heavy_check_mark:", "particle_50_001.png"},
        {U":envelope:", "particle_207_001.png"},
        {U":raised_fist:", "particle_304_001.png"},
        {U":victory_hand:", "particle_306_001.png"},
        {U":sparkles:", "particle_353_001.png"},
        {U":snowflake:", "particle_14_001.png"},
        {U":cross_mark:", "particle_193_001.png"},
        {U":black_question_mark_ornament:", "particle_11_001.png"},
        {U":heavy_black_heart:", "particle_355_001.png"},
        {U":black_rightwards_arrow:", "particle_12_001.png"},
        {U":downwards_black_arrow:", "particle_201_001.png"},
        {U":white_medium_star:", "particle_47_001.png"},
        {U":earth_globe_europe_africa:", "particle_335_001.png"},
        {U":crescent_moon:", "particle_208_001.png"},
        {U":popcorn:", "particle_309_001.png"},
        {U":wrapped_present:", "particle_223_001.png"},
        {U":party_popper:", "particle_255_001.png"},
        {U":top_hat:", "particle_292_001.png"},
        {U":musical_note:", "particle_202_001.png"},
        {U":chequered_flag:", "particle_333_001.png"},
        {U":trophy:", "particle_222_001.png"},
        {U":house_building:", "particle_334_001.png"},
        {U":eyes:", "particle_298_001.png"},
        {U":white_left_pointing_backhand_index:", "particle_307_001.png"},
        {U":waving_hand_sign:", "particle_299_001.png"},
        {U":ok_hand_sign:", "particle_305_001.png"},
        {U":thumbs_up_sign:", "particle_48_001.png"},
        {U":thumbs_down_sign:", "particle_49_001.png"},
        {U":clapping_hands_sign:", "particle_300_001.png"},
        {U":crown:", "particle_313_001.png"},
        {U":ghost:", "particle_152_001.png"},
        {U":imp:", "particle_329_001.png"},
        {U":gem_stone:", "particle_51_001.png"},
        {U":broken_heart:", "particle_356_001.png"},
        {U":two_hearts:", "particle_357_001.png"},
        {U":bomb:", "particle_315_001.png"},
        {U":sleeping_symbol:", "particle_290_001.png"},
        {U":pile_of_poo:", "particle_308_001.png"},
        {U":flexed_biceps:", "particle_303_001.png"},
        {U":speech_balloon:", "particle_219_001.png"},
        {U":hundred_points_symbol:", "particle_354_001.png"},
        {U":floppy_disk:", "particle_216_001.png"},
        {U":chart_with_upwards_trend:", "particle_337_001.png"},
        {U":chart_with_downwards_trend:", "particle_338_001.png"},
        {U":bar_chart:", "particle_336_001.png"},
        {U":key:", "particle_314_001.png"},
        {U":lock:", "particle_194_001.png"},
        {U":bell:", "particle_346_001.png"},
        {U":fire:", "particle_228_001.png"},
        {U":wrench:", "particle_196_001.png"},
        {U":crystal_ball:", "particle_195_001.png"},
        {U":moyai:", "particle_310_001.png"},
        {U":grinning_face:", "particle_327_001.png"},
        {U":grinning_face_with_smiling_eyes:", "particle_328_001.png"},
        {U":face_with_tears_of_joy:", "particle_244_001.png"},
        {U":smiling_face_with_open_mouth:", "particle_242_001.png"},
        {U":smiling_face_with_open_mouth_and_cold_sweat:", "particle_272_001.png"},
        {U":smiling_face_with_open_mouth_and_tightly_closed_eyes:", "particle_243_001.png"},
        {U":smiling_face_with_halo:", "particle_293_001.png"},
        {U":smiling_face_with_horns:", "particle_294_001.png"},
        {U":winking_face:", "particle_247_001.png"},
        {U":smiling_face_with_smiling_eyes:", "particle_252_001.png"},
        {U":face_savouring_delicious_food:", "particle_350_001.png"},
        {U":relieved_face:", "particle_259_001.png"},
        {U":smiling_face_with_heart_shaped_eyes:", "particle_254_001.png"},
        {U":smiling_face_with_sunglasses:", "particle_268_001.png"},
        {U":smirking_face:", "particle_257_001.png"},
        {U":neutral_face:", "particle_250_001.png"},
        {U":unamused_face:", "particle_349_001.png"},
        {U":face_with_cold_sweat:", "particle_271_001.png"},
        {U":pensive_face:", "particle_361_001.png"},
        {U":confused_face:", "particle_295_001.png"},
        {U":face_with_stuck_out_tongue:", "particle_265_001.png"},
        {U":angry_face:", "particle_261_001.png"},
        {U":crying_face:", "particle_332_001.png"},
        {U":disappointed_but_relieved_face:", "particle_330_001.png"},
        {U":fearful_face:", "particle_273_001.png"},
        {U":weary_face:", "particle_289_001.png"},
        {U":sleepy_face:", "particle_288_001.png"},
        {U":loudly_crying_face:", "particle_266_001.png"},
        {U":face_with_open_mouth:", "particle_264_001.png"},
        {U":face_screaming_in_fear:", "particle_274_001.png"},
        {U":astonished_face:", "particle_275_001.png"},
        {U":dizzy_face:", "particle_248_001.png"},
        {U":face_with_medical_mask:", "particle_278_001.png"},
        {U":slightly_smiling_face:", "particle_239_001.png"},
        {U":face_with_rolling_eyes:", "particle_348_001.png"},
        {U":see_no_evil_monkey:", "particle_283_001.png"},
        {U":person_raising_both_hands_in_celebration:", "particle_352_001.png"},
        {U":person_with_folded_hands:", "particle_301_001.png"},
        {U":large_red_square:", "particle_317_001.png"},
        {U":large_blue_square:", "particle_322_001.png"},
        {U":large_orange_square:", "particle_321_001.png"},
        {U":large_yellow_square:", "particle_318_001.png"},
        {U":large_green_square:", "particle_319_001.png"},
        {U":large_purple_square:", "particle_320_001.png"},
        {U":zipper_mouth_face:", "particle_297_001.png"},
        {U":face_with_thermometer:", "particle_276_001.png"},
        {U":nerd_face:", "particle_359_001.png"},
        {U":thinking_face:", "particle_251_001.png"},
        {U":hugging_face:", "particle_351_001.png"},
        {U":handshake:", "particle_302_001.png"},
        {U":hand_with_index_and_middle_fingers_crossed:", "particle_347_001.png"},
        {U":clown_face:", "particle_285_001.png"},
        {U":nauseated_face:", "particle_277_001.png"},
        {U":face_palm:", "particle_282_001.png"},
        {U":face_with_one_eyebrow_raised:", "particle_241_001.png"},
        {U":grinning_face_with_star_eyes:", "particle_245_001.png"},
        {U":serious_face_with_symbols_covering_mouth:", "particle_237_001.png"},
        {U":face_with_open_mouth_vomiting:", "particle_279_001.png"},
        {U":shocked_face_with_exploding_head:", "particle_358_001.png"},
        {U":shrug:", "particle_287_001.png"},
        {U":smiling_face_with_smiling_eyes_and_three_hearts:", "particle_339_001.png"},
        {U":smiling_face_with_tear:", "particle_331_001.png"},
        {U":ninja:", "particle_262_001.png"},
        {U":face_with_pleading_eyes:", "particle_256_001.png"},
        {U":face_with_monocle:", "particle_291_001.png"},
        {U":brick:", "particle_221_001.png"},
        {U":coin:", "particle_311_001.png"},
        {U":saluting_face:", "particle_284_001.png"},
        {U":face_with_diagonal_mouth:", "particle_296_001.png"},
        {U":face_with_spiral_eyes:", "particle_270_001.png"},
        {U":98:", "particle_236_001.png"},
        {U":annoyed:", "particle_263_001.png"},
        {U":auto:", "particle_63_001.png"},
        {U":bawl:", "particle_267_001.png"},
        {U":beast1:", "particle_341_001.png"},
        {U":beast2:", "particle_342_001.png"},
        {U":beast3:", "particle_343_001.png"},
        {U":beast4:", "particle_344_001.png"},
        {U":beast5:", "particle_345_001.png"},
        {U":blob:", "particle_324_001.png"},
        {U":bluechest:", "particle_224_001.png"},
        {U":bluehuh:", "particle_323_001.png"},
        {U":cube:", "particle_213_001.png"},
        {U":cubeface:", "particle_260_001.png"},
        {U":deathmarker:", "particle_326_001.png"},
        {U":demonchest:", "particle_225_001.png"},
        {U":easy:", "particle_53_001.png"},
        {U":easydemon:", "particle_58_001.png"},
        {U":extremedemon:", "particle_62_001.png"},
        {U":ez:", "particle_235_001.png"},
        {U":favorite:", "particle_199_001.png"},
        {U":featured:", "particle_227_001.png"},
        {U":fireskull:", "particle_220_001.png"},
        {U":gg:", "particle_233_001.png"},
        {U":go:", "particle_234_001.png"},
        {U":hard:", "particle_55_001.png"},
        {U":harddemon:", "particle_60_001.png"},
        {U":harder:", "particle_56_001.png"},
        {U":heartbubble:", "particle_231_001.png"},
        {U":huh:", "particle_238_001.png"},
        {U":hyped:", "particle_246_001.png"},
        {U":insane:", "particle_57_001.png"},
        {U":insanedemon:", "particle_61_001.png"},
        {U":keydemon:", "particle_205_001.png"},
        {U":legendary:", "particle_229_001.png"},
        {U":mediumdemon:", "particle_59_001.png"},
        {U":meh:", "particle_24_001.png"},
        {U":mystery:", "particle_325_001.png"},
        {U":mythic:", "particle_230_001.png"},
        {U":na:", "particle_52_001.png"},
        {U":normal:", "particle_54_001.png"},
        {U":nuke:", "particle_316_001.png"},
        {U":puppyeyes:", "particle_253_001.png"},
        {U":quest:", "particle_218_001.png"},
        {U":rate:", "particle_232_001.png"},
        {U":royal:", "particle_226_001.png"},
        {U":sadclown:", "particle_286_001.png"},
        {U":sceptical:", "particle_360_001.png"},
        {U":shadow:", "particle_280_001.png"},
        {U":silvercoin:", "particle_312_001.png"},
        {U":smiley:", "particle_23_001.png"},
        {U":smug:", "particle_258_001.png"},
        {U":spike:", "particle_214_001.png"},
        {U":stare:", "particle_249_001.png"},
        {U":thug:", "particle_269_001.png"},
        {U":wraith:", "particle_340_001.png"},

        // my addition
        {U":checkpoint:", "checkpoint_01_001.png"},
        {U":startpos:", "edit_eStartPosBtn_001.png"},
    });
    return table;
}

geode::EmojiRegistry const& GDH::Labels::getLabelEmojiRegistry() {
    static auto registry = [] {
        geode::EmojiRegistry result;
        for (auto [tag, frame] : getEmojiTable()) {
            result.insert(tag, frame);
        }
        return result;
    }();
    return registry;
}

std::vector<std::string> const& GDH::Labels::getEmojiTags() {
    static auto tags = [] {
        std::vector<std::string> result;
        for (auto sequence : getLabelEmojiRegistry().getSequences()) {
            std::string tag;
            for (char32_t ch : sequence) tag += static_cast<char>(ch);
            result.push_back(std::move(tag));
        }
        return result;
    }();
    return tags;
}

char const* GDH::Labels::getEmojiFrame(std::string_view tag) {
    char const* frame = nullptr;
    for (auto [sequence, candidate] : getEmojiTable()) {
        if (sequence.size() != tag.size()) continue;

        bool match = true;
        for (size_t i = 0; i < tag.size(); i++) {
            if (sequence[i] != static_cast<char32_t>(tag[i])) {
                match = false;
                break;
            }
        }
        if (match) frame = candidate.c_str();
    }
    return frame;
}

static const std::vector<GDH::Labels::LabelTemplate> s_mainTemplates = {
    {"Best Run", "Best Run: {best_run:5}"},
    {"Best Time", "Best Time: {best_time}"},
    {"CPS Counter", "{cps}/{cps_high}/{clicks}"},
    {"CPS Counter (P1)", "{p1::cps}/{p1::cps_high}/{p1::clicks}"},
    {"CPS Counter (P2)", "{p2::cps}/{p2::cps_high}/{p2::clicks}"},
    {"Cheat Indicator", ""},
    {"Custom text", "Edit me!"},
    {"Date", "{date}"},
    {"Death Counter", "{deaths} Deaths"},
    {"Dual Mode", "Dual: {is_dual_mode}"},
    {"FPS", "{fps} FPS"},
    {"Frame", "{frame} Frame"},
    {"Level Info", "{level_name} by {level_creator}"},
    {"Level Stats", "{total_attempts} Attempts / {total_jumps} Jumps"},
    {"Noclip Accuracy (%)", "{noclip_accuracy}%"},
    {"Objects", "{objects} Objects"},
    {"Player 1 Information", "{p1::x}{\\n}{p1::y}{\\n}{p1::y_vel}{\\n}{p1::rotation}{\\n}P1Flip: {p1::is_upside_down}"},
    {"Player 2 Information", "{p2::x}{\\n}{p2::y}{\\n}{p2::y_vel}{\\n}{p2::rotation}{\\n}P2Flip: {p2::is_upside_down}"},
    {"Player Mode", "{p1::gamemode} {p1::speed}"},
    {"Rainbow Text", "Rainbow Text!!"},
    {"Replay Engine State", "{re_state}"},
    {"Run Info", "{run_info}"},
    {"Session time", "{session_time}"},
    {"Spacing", ""},
    {"Speedhack", "Speed: {speedhack}"},
    {"Testmode", "{testmode}"},
    {"Time (12h)", "{time_12}"},
    {"Time (24h)", "{time_24}"},
    {"TPS", "{tps} TPS"},
};

static const std::vector<GDH::Labels::LabelTemplate> s_variableTemplates = {
    {"P1 X Position", "{p1::x}"},
    {"P1 Y Position", "{p1::y}"},
    {"P1 Y Velocity", "{p1::y_vel}"},
    {"P1 Speed", "{p1::speed}"},
    {"P1 Gravity", "{p1::gravity}"},
    {"P1 Mini", "{p1::mini}"},
    {"P1 Upside Down", "{p1::is_upside_down}"},
    {"P1 Rotation", "{p1::rotation}"},
    {"P2 X Position", "{p2::x}"},
    {"P2 Y Position", "{p2::y}"},
    {"P2 Y Velocity", "{p2::y_vel}"},
    {"P2 Speed", "{p2::speed}"},
    {"P2 Gravity", "{p2::gravity}"},
    {"P2 Mini", "{p2::mini}"},
    {"P2 Upside Down", "{p2::is_upside_down}"},
    {"P2 Rotation", "{p2::rotation}"},
    {"Attempts", "Attempt {attempt}"},
    {"Total Attempts", "{total_attempts}"},
    {"Total Jumps", "{total_jumps}"},
    {"Normal Percent", "{normal_percent}%"},
    {"Practice Percent", "{practice_percent}%"},
    {"Time Warp", "Time Warp: {time_warp}"},
    {"Camera Zoom", "Camera Zoom: {camera_zoom}"},
    {"Progress %", "{progress:2}"},
    {"Level Time", "{level_time}"},
    {"Song ID", "Song {song_id}"},
    {"Level ID", "{level_id}"},
};

std::vector<GDH::Labels::LabelTemplate> const& GDH::Labels::getMainTemplates() {
    return s_mainTemplates;
}

std::vector<GDH::Labels::LabelTemplate> const& GDH::Labels::getVariableTemplates() {
    return s_variableTemplates;
}

$execute {
    GDH::Labels::Manager::get().load();
}

bool renderVariable(geode::utils::StringBuffer<> &stream, std::string_view var_name) {
    auto pl = PlayLayer::get();
    bool isDualAnd2P = pl && pl->m_gameState.m_isDualMode && pl->m_level && pl->m_level->m_twoPlayerMode;

    if (var_name == "time_24") {
        stream.append(fmt::format("{:%T}", geode::localtime(std::time(nullptr))));
    } else if (var_name == "time_12") {
        stream.append(fmt::format("{:%I:%M:%S %p}", geode::localtime(std::time(nullptr))));
    } else if (var_name == "date") {
        stream.append(fmt::format("{:%F}", geode::localtime(std::time(nullptr))));
    } else if (var_name == "clicks") {
        stream.append(CpsCounter::get().overall + CpsCounter::get().p2_overall);
    } else if (var_name == "cps") {
        stream.append(CpsCounter::get().cps + CpsCounter::get().p2_cps);
    } else if (var_name == "cps_high") {
        stream.append(CpsCounter::get().highscore + CpsCounter::get().p2_highscore);
    } else if (var_name == "p1::clicks") {
        stream.append(CpsCounter::get().overall);
    } else if (var_name == "p1::cps") {
        stream.append(CpsCounter::get().cps);
    } else if (var_name == "p1::cps_high") {
        stream.append(CpsCounter::get().highscore);
    } else if (var_name == "p2::clicks") {
        if (!isDualAnd2P) return false;
        stream.append(CpsCounter::get().p2_overall);
    } else if (var_name == "p2::cps") {
        if (!isDualAnd2P) return false;
        stream.append(CpsCounter::get().p2_cps);
    } else if (var_name == "p2::cps_high") {
        if (!isDualAnd2P) return false;
        stream.append(CpsCounter::get().p2_highscore);
    } else if (var_name == "testmode") {
        stream.append(pl ? (pl->m_isTestMode ? "Testmode" : "") : "");
    } else if (var_name == "run_info") {
        if (!pl || !pl->m_level || pl->m_level->isPlatformer()) return false;

        const bool practice = pl->m_isPracticeMode;
        if (!practice && !pl->m_isTestMode) return false;

        stream.append(practice ? ":checkpoint:" : ":startpos:");
        int decimals = getDecimals();
        stream.append(fmt::format(" From {:.{}f}%", GDH::Labels::Manager::get().m_attemptStartPercent, decimals));
    } else if (var_name == "attempt") {
        stream.append(pl ? pl->m_attempts : 0);
    } else if (var_name == "level_name") {
        stream.append(pl ? pl->m_level->m_levelName : "");
    } else if (var_name == "level_creator") {
        if (pl && pl->m_level) {
            if (g_robtopLevels.contains(pl->m_level->m_levelID)) {
                stream.append("RobTop");
            } else {
                stream.append(pl->m_level->m_creatorName);
            }
        }
    } else if (var_name == "level_id") {
        stream.append(pl ? pl->m_level->m_levelID : 0);
    } else if (var_name == "normal_percent") {
        stream.append(pl ? pl->m_level->getNormalPercent() : 0);
    } else if (var_name == "practice_percent") {
        stream.append(pl ? pl->m_level->m_practicePercent : 0);
    } else if (var_name == "noclip_accuracy") {
        stream.append(fmt::format("{:.2f}", NoclipAccuracy::get().getPercentage()));
    } else if (var_name == "deaths") {
        stream.append(NoclipAccuracy::get().deaths_full);
    } else if (var_name == "frame") {
        stream.append(GDH::ReplayEngine::get().get_frame());
    } else if (var_name == "re_state") {
        auto& engine = GDH::ReplayEngine::get();
        stream.append(engine.mode == state::disable ? "Disable" : engine.mode == state::record ? "Record" : engine.mode == state::play ? "Play" : "Continue");
    } else if (var_name == "session_time") {
        auto dur = std::chrono::steady_clock::now() - g_sessionStart;
        auto hours = std::chrono::duration_cast<std::chrono::hours>(dur);
        auto mins = std::chrono::duration_cast<std::chrono::minutes>(dur) % 60;
        auto secs = std::chrono::duration_cast<std::chrono::seconds>(dur) % 60;
        stream.append(fmt::format("{:02}:{:02}:{:02}", hours.count(), mins.count(), secs.count()));
    } else if (var_name == "progress" || var_name.starts_with("progress:")) {
        if (pl && pl->m_level && pl->m_level->isPlatformer()) {
            bool showMS = Config::get().get<bool>("cosmetic.accurate_percentage::showMilliseconds", true);
            stream.append(GDH::Utils::formatTime(pl->m_timePlayed, showMS));
        } else {
            var_name.remove_prefix(8);
            int decimal_points = 0;
            if (!var_name.empty()) {
                var_name.remove_prefix(1);
                auto parsed = geode::utils::numFromString<int>(var_name, 10);
                if (parsed.ok()) decimal_points = *parsed;
            }
            stream.append(fmt::format("{:.{}f}%", (pl ? GDH::Utils::getRealProgress(pl) : 0.0f), decimal_points));
        }
    } else if (var_name == "fps" || var_name.starts_with("fps:")) {
        var_name.remove_prefix(3);
        int decimal_points = 0;
        if (!var_name.empty()) {
            var_name.remove_prefix(1);
            auto parsed = geode::utils::numFromString<int>(var_name, 10);
            if (parsed.ok()) decimal_points = *parsed;
        }
        stream.append(fmt::format("{:.{}f}", GDH::Utils::getFps(true), decimal_points));
    } else if (var_name == "is_dual_mode") {
        stream.append(fmt::format("{}", pl ? pl->m_gameState.m_isDualMode : false));
    } else if (var_name == "p1::x") {
        stream.append(fmt::format("P1X: {}", pl ? pl->m_player1->m_position.x : 0.f));
    } else if (var_name == "p1::y") {
        stream.append(fmt::format("P1Y: {}", pl ? pl->m_player1->m_position.y : 0.f));
    } else if (var_name == "p1::y_vel") {
        stream.append(fmt::format("P1YVEL: {}", pl ? pl->m_player1->m_yVelocity : 0.0));
    } else if (var_name == "p1::is_upside_down") {
        stream.append(fmt::format("{}", (pl && pl->m_player1) ? pl->m_player1->m_isUpsideDown : false));
    } else if (var_name == "p2::x") {
        if (!isDualAnd2P || !pl->m_player2) return false;
        stream.append(fmt::format("P2X: {}", pl->m_player2->m_position.x));
    } else if (var_name == "p2::y") {
        if (!isDualAnd2P || !pl->m_player2) return false;
        stream.append(fmt::format("P2Y: {}", pl->m_player2->m_position.y));
    } else if (var_name == "p2::y_vel") {
        if (!isDualAnd2P || !pl->m_player2) return false;
        stream.append(fmt::format("P2YVEL: {}", pl->m_player2->m_yVelocity));
    } else if (var_name == "p2::is_upside_down") {
        if (!isDualAnd2P || !pl->m_player2) return false;
        stream.append(fmt::format("{}", pl->m_player2->m_isUpsideDown));
    } else if (var_name == "p1::rotation" || var_name == "p2::rotation") {
        bool second = var_name[1] == '2';
        if (!pl || (second && (!isDualAnd2P || !pl->m_player2))) return false;
        auto player = second ? pl->m_player2 : pl->m_player1;
        stream.append(fmt::format("P{}ROT: {:.2f}", second ? 2 : 1, player->getRotation()));
    } else if (var_name == "p1::gamemode" || var_name == "p2::gamemode") {
        bool second = var_name[1] == '2';
        if (!pl || (second && (!isDualAnd2P || !pl->m_player2))) return false;
        auto p = second ? pl->m_player2 : pl->m_player1;
        stream.append(p->m_isShip ? "Ship" : p->m_isBall ? "Ball" : p->m_isBird ? "UFO" : p->m_isDart ? "Wave" :
                      p->m_isRobot ? "Robot" : p->m_isSpider ? "Spider" : p->m_isSwing ? "Swing" : "Cube");
    } else if (var_name == "p1::speed" || var_name == "p2::speed") {
        bool second = var_name[1] == '2';
        if (!pl || !pl->m_player1 || (second && (!isDualAnd2P || !pl->m_player2))) return false;
        auto player = second ? pl->m_player2 : pl->m_player1;
        float speed = player->m_playerSpeed;
        stream.append(speed < 0.8f ? "0.5x" : speed < 1.f ? "1x" : speed < 1.2f ? "2x" : speed < 1.45f ? "3x" : "4x");
    } else if (var_name == "p1::gravity" || var_name == "p2::gravity") {
        bool second = var_name[1] == '2';
        if (!pl || !pl->m_player1 || (second && (!isDualAnd2P || !pl->m_player2))) return false;
        auto player = second ? pl->m_player2 : pl->m_player1;
        stream.append(fmt::format("{:.2f}", player->m_gravityMod));
    } else if (var_name == "p1::mini" || var_name == "p2::mini") {
        bool second = var_name[1] == '2';
        if (!pl || !pl->m_player1 || (second && (!isDualAnd2P || !pl->m_player2))) return false;
        auto player = second ? pl->m_player2 : pl->m_player1;
        stream.append(fmt::format("{}", player->m_vehicleSize != 1.f));
    } else if (var_name == "camera_zoom") {
        stream.append(fmt::format("{:.2f}", pl ? pl->m_gameState.m_cameraZoom : 1.f));
    } else if (var_name == "level_time") {
        stream.append(GDH::Utils::formatTime(pl ? pl->m_gameState.m_levelTime : 0.0, true));
    } else if (var_name == "total_attempts") {
        stream.append(pl ? pl->m_level->m_attempts.value() : 0);
    } else if (var_name == "total_jumps") {
        stream.append(pl ? pl->m_level->m_jumps.value() : 0);
    } else if (var_name == "song_id") {
        stream.append(pl ? pl->m_level->m_songID : 0);
    } else if (var_name == "objects") {
        stream.append(pl && pl->m_objects ? pl->m_objects->count() : 0);
    } else if (var_name == "time_warp") {
        stream.append(fmt::format("{:.2f}", pl ? pl->m_gameState.m_timeWarp : 1.f));
    } else if (var_name == "speedhack") {
        stream.append(fmt::format("{:.2f}x", GDH::Utils::getSpeedhack()));
    } else if (var_name == "tps") {
        auto& config = Config::get();
        stream.append(fmt::format("{:.0f}", config.get<bool>("invisible.tps", false) ? config.get<float>("invisible.tps::value", 240.f) : 240.f));
    } else if (var_name == "best_run" || var_name.starts_with("best_run:")) {
        if (pl && pl->m_level && pl->m_level->isPlatformer()) return false;

        auto& mgr = GDH::Labels::Manager::get();
        if (mgr.m_bestRuns.empty()) {
            stream.append("N/A");
        } else {
            auto best = mgr.m_bestRuns;
            std::sort(best.begin(), best.end(), [](const Run& a, const Run& b) {
                return a.end - a.start > b.end - b.start;
            });

            if (auto zero = std::find_if(best.begin(), best.end(), [](const Run& run) { return run.start < 0.5f; });
                zero != best.end() && zero != best.begin()) {
                std::rotate(best.begin(), zero, zero + 1);
            }

            size_t count = best.size();
            if (var_name.starts_with("best_run:")) {
                auto parsed = geode::utils::numFromString<int>(var_name.substr(9), 10);
                if (parsed.ok() && *parsed >= 0) count = std::min<size_t>(*parsed, count);
            }

            int decimals = getDecimals();
            for (size_t i = 0; i < count; ++i) {
                if (i) stream.append(", ");
                if (best[i].start < 0.5f) {
                    stream.append(fmt::format("{:.{}f}%", best[i].end, decimals));
                } else {
                    stream.append(fmt::format("{:.{}f}%-{:.{}f}%", best[i].start, decimals, best[i].end, decimals));
                }
            }
        }
    } else if (var_name == "best_time") {
        if (pl && pl->m_level && !pl->m_level->isPlatformer()) {
            return false;
        }

        auto& mgr = GDH::Labels::Manager::get();
        if (mgr.m_bestTime <= 0.0) {
            stream.append("N/A");
        } else {
            bool showMS = Config::get().get<bool>("cosmetic.accurate_percentage::showMilliseconds", true);
            stream.append(GDH::Utils::formatTime(mgr.m_bestTime, showMS));
        }
    } else if (var_name == "\\n") {
        stream.append("\n");
    } else {
        return false;
    }
    return true;
}

std::string GDH::Labels::Label::render() const {
    geode::utils::StringBuffer<> stream;
    std::string_view raw = text;
    
    while (!raw.empty()) {
        if (raw[0] == '{') {
            std::string_view::size_type ccurly = raw.find("}");
            if (ccurly == std::string_view::npos) {
                stream.append('{');
                raw.remove_prefix(1);
                continue;
            }
            
            std::string_view var = raw.substr(1, ccurly - 1);
            
            if (!renderVariable(stream, var)) {
                return "";
            }
            
            raw.remove_prefix(ccurly + 1);
        } else {
            stream.append(raw[0]);
            raw.remove_prefix(1);
        }
    }
    return stream.str();
}

void Manager::save() {
    nlohmann::json obj;
    obj["cornerPadding"] = cornerPadding;
    obj["midPadding"] = midPadding;
    for (const auto &[corner, labelsCorner] : labels) {
        std::string cornerIndice(getCornerKey(corner));
        for (const auto &label : labelsCorner) {
            nlohmann::json labelObj;
            labelObj["enabled"] = label.enabled;
            labelObj["type"] = label.type;
            switch (label.type) {
                case LabelType::Text: {
                    labelObj["text"] = label.text;
                    labelObj["color"] = { label.color[0], label.color[1], label.color[2], label.color[3] };
                    labelObj["rainbow"] = label.rainbow;
                    labelObj["cps"] = label.cps;
                    labelObj["noclip"] = label.noclip;
                    labelObj["size"] = label.size;
                    labelObj["font"] = label.font;
                } break;
                case LabelType::CheatIndicator: {
                    labelObj["size"] = label.size;
                    labelObj["opacity"] = label.color[3];
                } break;
                case LabelType::Spacing: {
                    labelObj["spacing"] = label.size;
                } break;
            }
            obj[cornerIndice].push_back(labelObj);
        }
    }
    (void)geode::utils::file::writeString(getLabelsDataPath(), obj.dump(4));
}

void Manager::load() {
    auto fileRes = geode::utils::file::readString(getLabelsDataPath());
    if (!fileRes) return;

    labels.clear();
    labels[Corner::Top_Left] = {};
    labels[Corner::Top_Center] = {};
    labels[Corner::Top_Right] = {};
    labels[Corner::Center_Left] = {};
    labels[Corner::Center_Center] = {};
    labels[Corner::Center_Right] = {};
    labels[Corner::Bottom_Left] = {};
    labels[Corner::Bottom_Center] = {};
    labels[Corner::Bottom_Right] = {};
    
    nlohmann::json obj = nlohmann::json::parse(*fileRes, nullptr, false);
    if (obj.is_discarded()) {
        return;
    }
    
    cornerPadding = obj.value("cornerPadding", 4.0f);
    midPadding = obj.value("midPadding", 3.0f);

    for (auto &[corner, labelsCorner] : labels) {
        std::string cornerIndice(getCornerKey(corner));
        if (!obj.contains(cornerIndice)) continue;

        for (const auto &i : obj[cornerIndice]) {
            bool enabled = i.value("enabled", true);

            switch (i["type"].get<LabelType>()) {
                case LabelType::Text: {
                    std::array<float, 4> color = { i["color"][0], i["color"][1], i["color"][2], i["color"][3] };
                    bool rainbow = i.value("rainbow", false);
                    bool cps = i.value("cps", false);
                    bool noclip = i.value("noclip", false);
                    
                    auto& lbl = labelsCorner.emplace_back(i["text"], color, i["size"], rainbow, cps, noclip);
                    lbl.enabled = enabled;
                    lbl.font = i.value("font", std::string("bigFont.fnt"));
                } break;
                case LabelType::CheatIndicator: {
                    float opacity = i.value("opacity", 1.0f);
                    auto& lbl = labelsCorner.emplace_back(i["size"].get<float>(), LabelType::CheatIndicator, opacity);
                    lbl.enabled = enabled;
                } break;
                case LabelType::Spacing: {
                    auto& lbl = labelsCorner.emplace_back(i["spacing"].get<float>());
                    lbl.enabled = enabled;
                } break;
            }
        }
    }
}

class $modify(LabelsPlayLayer, PlayLayer) {
    struct Fields {
        cocos2d::CCMenu* labelsMenu = nullptr;
        std::unordered_map<Corner, std::vector<geode::Label*>> labelObjs;
        float startPercent = 0.0f;

        ~Fields() {
            GDH::Labels::Manager::get().resetBestRun();
        }
    };

    static void onModify(auto& self) {
        (void) self.setHookPriority("PlayLayer::destroyPlayer", -35);
    }

    bool init(GJGameLevel *level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto fields = m_fields.self();

        fields->labelsMenu = cocos2d::CCMenu::create();
        fields->labelsMenu->setPosition({0, 0});
        fields->labelsMenu->setID("labels-menu"_spr);
        if (m_uiLayer) {
            m_uiLayer->addChild(fields->labelsMenu, 999);
        }

        fields->labelObjs[Corner::Top_Left] = {};
        fields->labelObjs[Corner::Top_Center] = {};
        fields->labelObjs[Corner::Top_Right] = {};
        fields->labelObjs[Corner::Center_Left] = {};
        fields->labelObjs[Corner::Center_Center] = {};
        fields->labelObjs[Corner::Center_Right] = {};
        fields->labelObjs[Corner::Bottom_Left] = {};
        fields->labelObjs[Corner::Bottom_Center] = {};
        fields->labelObjs[Corner::Bottom_Right] = {};

        g_sessionStart = std::chrono::steady_clock::now();
        fields->startPercent = GDH::Utils::getRealProgress(this);
        GDH::Labels::Manager::get().m_attemptStartPercent = fields->startPercent;

        return true;
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        if (m_anticheatSpike && obj == m_anticheatSpike)
            return PlayLayer::destroyPlayer(player, obj);

        auto fields = m_fields.self();
        if (!m_level || !m_level->isPlatformer()) {
            float currentEnd = GDH::Utils::getRealProgress(this);
            GDH::Labels::Manager::get().updateBestRun(fields->startPercent, currentEnd);
        }

        auto& config = Config::get();
        if (config.get<bool>("core.noclip", false))
            NoclipAccuracy::get().handle_death();

        PlayLayer::destroyPlayer(player, obj);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        CpsCounter::get().reset();
        NoclipAccuracy::get().handle_reset();

        auto fields = m_fields.self();
        auto& mgr = GDH::Labels::Manager::get();

        if (!m_level || !m_level->isPlatformer()) {
            fields->startPercent = GDH::Utils::getRealProgress(this);
            mgr.m_attemptStartPercent = fields->startPercent;
        }
    }

    void levelComplete() {
        auto fields = m_fields.self();

        if (!m_isPracticeMode) {
            if (m_level && m_level->isPlatformer()) {
                GDH::Labels::Manager::get().updateBestTime(m_timePlayed);
            } else {
                GDH::Labels::Manager::get().updateBestRun(fields->startPercent, 100.0f);
            }
        }
        PlayLayer::levelComplete();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        g_rainbowHue += 0.125f * dt;
        if (g_rainbowHue > 1.0f) g_rainbowHue -= 1.0f;

        CpsCounter::get().update(dt);
    }
    
    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        
        auto& config = Config::get();
        auto& manager = GDH::Labels::Manager::get();
        auto fields = m_fields.self();

        bool disable_all = config.get<bool>("labels::disable_all", false);
        bool noclip_enabled = config.get<bool>("core.noclip", false);
        bool safe_mode = config.get<bool>("core.safe_mode", false);
        bool auto_safe_mode = config.get<bool>("level.auto_safe_mode", false);

        bool indicate_when_cheating = config.get<bool>("level.cheat_indicator::indicate_when_cheating", false);
        bool is_cheating = manager.m_cheatedInCurrentAttempt;

        bool cheat_indicator_enabled = config.get<bool>("level.cheat_indicator", false) && (!indicate_when_cheating || is_cheating || safe_mode);

        static bool was_disabled = false;

        if (disable_all != was_disabled) {
            was_disabled = disable_all;
            for (auto &[corner, labelVec] : fields->labelObjs) {
                for (auto* label : labelVec) {
                    if (label) label->setVisible(!disable_all);
                }
            }
        }

        if (disable_all) return;

        auto windowSize = cocos2d::CCDirector::sharedDirector()->getWinSize();

        for (auto &[corner, labelVec] : fields->labelObjs) {
            float y = 0.0f, labelsHeight = 0.0f; int i = 0;
            auto cornerProps = getCornerProps(corner);

            auto getLabel = [&]() {
                if (i < labelVec.size()) return labelVec[i];

                auto label = geode::Label::create("", "bigFont.fnt");
                label->setEmojiRegistry(getLabelEmojiRegistry());
                label->setAnchorPoint(cornerProps.anchor);
                label->setAlignment(cornerProps.align);
                if (fields->labelsMenu) fields->labelsMenu->addChild(label);
                labelVec.push_back(label);
                return label;
            };

            for (const auto &labelObj : manager.labels[corner]) {
                if (!labelObj.enabled) continue;
                if (labelObj.noclip && !noclip_enabled) continue;

                if (labelObj.type == LabelType::Text) {
                    std::string renderedText = labelObj.render();
                    if (renderedText.empty()) continue; 

                    geode::Label *label = getLabel();
                    i++;

                    if (!label->setFont(labelObj.font)) label->setFont("bigFont.fnt");
                    label->setScale(labelObj.size);
                    label->setText(renderedText);

                    float labelWidth = label->getContentWidth() * labelObj.size;
                    float maxWidth = windowSize.width - (manager.cornerPadding * 2.0f);
                    if (labelWidth > maxWidth && labelWidth > 0.0f) {
                        float autoScale = (maxWidth / labelWidth) * labelObj.size;
                        label->setScale(autoScale);
                    }

                    if (labelObj.rainbow) {
                        float r, g, b; GDH::Utils::hsvToRgb(g_rainbowHue, 1.0f, 1.0f, r, g, b);
                        label->setColor({static_cast<GLubyte>(r * 255), static_cast<GLubyte>(g * 255), static_cast<GLubyte>(b * 255)});
                    } 
                    else if (labelObj.cps) {
                        bool isPressed = false;

                        if (labelObj.text.find("p2::") != std::string::npos) {
                            isPressed = CpsCounter::get().p2_push;
                        } else if (labelObj.text.find("p1::") != std::string::npos) {
                            isPressed = CpsCounter::get().p1_push;
                        } else {
                            isPressed = CpsCounter::get().p1_push || CpsCounter::get().p2_push;
                        }

                        if (isPressed) {
                            label->setColor({0, 255, 0});
                        } else {
                            label->setColor({
                                static_cast<GLubyte>(labelObj.color[0] * 255),
                                static_cast<GLubyte>(labelObj.color[1] * 255),
                                static_cast<GLubyte>(labelObj.color[2] * 255)
                            });
                        }
                    }
                    else if (labelObj.noclip) {
                        NoclipAccuracy::get().prevDied ? label->setColor({255, 0, 0}) 
                        : label->setColor({static_cast<GLubyte>(labelObj.color[0] * 255),
                            static_cast<GLubyte>(labelObj.color[1] * 255),static_cast<GLubyte>(labelObj.color[2] * 255)});
                    }
                    else {
                        label->setColor({static_cast<GLubyte>(labelObj.color[0] * 255),
                            static_cast<GLubyte>(labelObj.color[1] * 255),static_cast<GLubyte>(labelObj.color[2] * 255)});
                    }
                    label->setOpacity(static_cast<GLubyte>(labelObj.color[3] * 255));

                    y += label->getContentHeight() * label->getScaleY() + manager.midPadding;
                } 
                else if (labelObj.type == LabelType::CheatIndicator) {
                    if (!cheat_indicator_enabled) continue;
                    
                    geode::Label *label = getLabel();
                    i++;

                    label->setFont("bigFont.fnt");

                    label->setScale(labelObj.size);
                    label->setText(".");
                    label->setContentHeight(12.5f);

                    if (safe_mode) {
                        label->setColor({255, 128, 0});
                    } 
                    else if (is_cheating) {
                        if (auto_safe_mode)
                            label->setColor({255, 128, 0});
                        else
                            label->setColor({255, 0, 0});
                    } 
                    else {
                        label->setColor({0, 255, 0});
                    }

                    label->setOpacity(static_cast<GLubyte>(labelObj.color[3] * 255));

                    y += (label->getContentHeight()) * labelObj.size + manager.midPadding;
                } 
                else if (labelObj.type == LabelType::Spacing) {
                    y += labelObj.size + manager.midPadding;
                }
            }

            for (; i < labelVec.size(); i++) {
                labelVec[i]->setOpacity(0);
            }

            labelsHeight = y - manager.midPadding;
            y = 0.0f;
            i = 0;

            for (const auto &labelObj : manager.labels[corner]) {
                if (!labelObj.enabled) continue;
                if (labelObj.noclip && !noclip_enabled) continue;
                
                if (labelObj.type == LabelType::Text) {
                    if (labelObj.render().empty()) continue; 
                    geode::Label *label = labelVec[i++];
                    label->setPosition(getCornerPos(corner, manager.cornerPadding, windowSize, y, labelsHeight));
                    y += label->getContentHeight() * label->getScaleY() + manager.midPadding;
                } 
                else if (labelObj.type == LabelType::CheatIndicator) {
                    if (!cheat_indicator_enabled) continue;
                    geode::Label *label = labelVec[i++];
                    auto pos = getCornerPos(corner, manager.cornerPadding, windowSize, y, labelsHeight);
                    const int column = static_cast<int>(corner) % 3;
                    pos.x += (column == 0 ? -1.f : column == 2 ? 1.f : 0.f) * labelObj.size;
                    label->setPosition(pos);
                    y += (label->getContentHeight()) * labelObj.size + manager.midPadding;
                } 
                else if (labelObj.type == LabelType::Spacing) {
                    y += labelObj.size + manager.midPadding;
                }
            }
        }
    }
};

class $modify(LabelsGJBaseGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (button == 1) {
            bool swapControls = GameManager::sharedState()->getGameVariable("0010");
            bool isDualAnd2P = m_gameState.m_isDualMode && m_level && m_level->m_twoPlayerMode;
            bool isP1 = isDualAnd2P ? (swapControls ? !isPlayer1 : isPlayer1) : true;

            CpsCounter::get().click(down, isP1);
        }
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {       
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        NoclipAccuracy::get().handle_update(this, dt);
    }
};

class $modify(FPSCounterCCScheduler, cocos2d::CCScheduler) {
    static void onModify(auto& self) {
        (void) self.setHookPriority("cocos2d::CCScheduler::update", geode::Priority::First); 
    }

    void update(float dt) {
        CCScheduler::update(dt);
        GDH::Utils::getFps();
    }
};