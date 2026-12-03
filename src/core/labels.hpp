#pragma once

#include <Geode/Geode.hpp>
#include <array>
#include <vector>
#include <unordered_map>
#include <string>
#include <algorithm>

namespace GDH {
    namespace Labels {
        enum Corner {
            Top_Left, Top_Center, Top_Right,
            Center_Left, Center_Center, Center_Right,
            Bottom_Left, Bottom_Center, Bottom_Right
        };

        enum LabelType {
            Text,
            Spacing,
            CheatIndicator
        };

        enum ProgressType {
            From0,
            StartPosRun,
            PracticeRun
        };

        struct Run {
            float start = 0.0f;
            float end = 0.0f;
        };

        class Label {
        public:
            bool enabled;
            LabelType type;
            std::string text;
            std::array<float, 4> color;
            float size;
            
            bool rainbow;
            bool cps;
            bool noclip;

            Label(std::string text, std::array<float, 4> color, float size = 0.3f, bool rainbow = false, bool cps = false, bool noclip = false) {
                this->enabled = true;
                this->type = LabelType::Text;
                this->text = text;
                this->color = color;
                this->size = size;
                this->rainbow = rainbow;
                this->cps = cps;
                this->noclip = noclip;
            }
            
            Label(float spacing) {
                this->enabled = true;
                this->type = LabelType::Spacing;
                this->text = "";
                this->color = {1.0f, 1.0f, 1.0f, 1.0f};
                this->size = spacing;
                this->rainbow = false;
                this->cps = false;
                this->noclip = false;
            }

            Label(float size, LabelType type, float opacity = 1.0f) {
                this->enabled = true;
                this->type = type;
                this->text = ".";
                this->color = {1.0f, 1.0f, 1.0f, opacity};
                this->size = size;
                this->rainbow = false;
                this->cps = false;
                this->noclip = false;
            }

            std::string render() const;
        };

        class Manager {
        public:
            static Manager& get() {
                static Manager instance;
                return instance;
            }

            Manager& operator=(const Manager&) = delete;
            Manager(const Manager&) = delete;

            float cornerPadding = 4.0f;
            float midPadding = 2.0f;
            std::unordered_map<Corner, std::vector<Label>> labels;

            void save();
            void load();
            
            bool m_cheatedInCurrentAttempt = false;

            std::vector<Run> m_bestFrom0;
            std::vector<Run> m_bestStartPosRuns;
            std::vector<Run> m_bestCheckpointsRuns;
            double m_bestTime = 0.0;

            void resetBestRun() {
                m_bestFrom0.clear();
                m_bestStartPosRuns.clear();
                m_bestCheckpointsRuns.clear();
                m_bestTime = 0.0;
            }

            void updateBestRun(float start, float end, ProgressType type) {
                if (end < start) return;

                auto& bestRuns = type == PracticeRun ? m_bestCheckpointsRuns : type == StartPosRun ? m_bestStartPosRuns : m_bestFrom0;

                bool alreadyCovered = std::any_of(bestRuns.begin(), bestRuns.end(), [start, end](const Run& run) {
                    return run.start <= start && run.end >= end;
                });
                if (alreadyCovered) return;

                std::erase_if(bestRuns, [start, end](const Run& run) {
                    return
                    (end == 100.0f && run.end < 100.0f && std::abs(run.start - start) < 0.5f ||
                    run.start >= start && run.end <= end);
                });

                if (end == 100.0f) {
                    auto it = std::find_if(bestRuns.begin(), bestRuns.end(), [](const Run& run) {
                        return run.end == 100.0f;
                    });

                    if (it != bestRuns.end()) {
                        if (it->start > start) it->start = start;
                    } else {
                        bestRuns.push_back({start, end});
                    }
                }
                else {
                    auto it = std::find_if(bestRuns.begin(), bestRuns.end(), [start](const Run& run) {
                        return std::abs(run.start - start) < 0.5f;
                    });

                    if (it != bestRuns.end()) {
                        if (it->end < end) it->end = end;
                    } else {
                        bestRuns.push_back({start, end});
                    }
                }

                std::sort(bestRuns.begin(), bestRuns.end(), [](const Run& a, const Run& b) {
                    return a.start < b.start;
                });
            }

            void updateBestTime(double time) {
                if (time <= 0.0) return;

                if (m_bestTime == 0.0 || time < m_bestTime) {
                    m_bestTime = time;
                }
            }
        private:
            Manager() = default;
        };
    }
}

class NoclipAccuracy {
public:    
    static NoclipAccuracy& get() {
        static NoclipAccuracy instance;
        return instance;
    }

    NoclipAccuracy& operator=(const NoclipAccuracy&) = delete;
    NoclipAccuracy(const NoclipAccuracy&) = delete;

    int frames = 0, deaths = 0, deaths_full = 0;
    bool wouldDie = false, prevDied = false;

    void handle_update(GJBaseGameLayer* self, float delta) {
        auto pl = PlayLayer::get();
        if (!pl || self->m_player1->m_isDead || pl->m_levelEndAnimationStarted) {
            prevDied = false;
            return;
        }

        frames++;

        if (wouldDie) {
            wouldDie = false;
            deaths++;

            if (!prevDied) {
                deaths_full++;
                prevDied = true;
            }
        } else {
            prevDied = false;
        }
    }

    void handle_reset() {
        frames = 0;
        deaths = 0;
        deaths_full = 0;
        wouldDie = false;
        prevDied = false;
    }

    void handle_death() {
        wouldDie = true;
    }

    float getPercentage() const {
        if (frames == 0) return 100.0f;
        return (1.0f - static_cast<float>(deaths) / frames) * 100.0f;
    }

private:
    NoclipAccuracy() = default;
};

class CpsCounter {
public:
    static CpsCounter& get() {
        static CpsCounter instance;
        return instance;
    }

    CpsCounter(const CpsCounter&) = delete;
    CpsCounter& operator=(const CpsCounter&) = delete;

    int cps = 0, highscore = 0, overall = 0;
    int p2_cps = 0, p2_highscore = 0, p2_overall = 0;

    bool p1_push = false;
    bool p2_push = false;

    void reset() {
        cps = highscore = overall = 0;
        p2_cps = p2_highscore = p2_overall = 0;
        p1_push = p2_push = false;
        timer = 0.0f;
        current_bucket = 0;

        for (int i = 0; i < 10; ++i) {
            buckets[i] = 0;
            p2_buckets[i] = 0;
        }
    }

    void click(bool down, bool isPlayer1) {
        if (isPlayer1) {
            p1_push = down;
            if (down) {
                overall++;
                cps++;
                buckets[current_bucket]++;
            }
        } else {
            p2_push = down;
            if (down) {
                p2_overall++;
                p2_cps++;
                p2_buckets[current_bucket]++;
            }
        }
    }

    void update(float dt) {
        timer += dt;

        if (timer >= 0.1f) {
            timer -= 0.1f;
            current_bucket = (current_bucket + 1) % 10;

            cps -= buckets[current_bucket];
            buckets[current_bucket] = 0;

            p2_cps -= p2_buckets[current_bucket];
            p2_buckets[current_bucket] = 0;
        }

        highscore = std::max(highscore, cps);
        p2_highscore = std::max(p2_highscore, p2_cps);
    }

private:
    CpsCounter() = default;

    int buckets[10] = {0};
    int p2_buckets[10] = {0};
    int current_bucket = 0;
    float timer = 0.f;
};