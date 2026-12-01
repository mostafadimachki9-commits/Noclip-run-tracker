#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

struct RunEntry {
    int startPercent;
    int endPercent;
    bool completed;
};

static std::vector<RunEntry> g_runs;
static int g_segmentStart = 0;
static int g_latestPercent = 0;
static float g_splitCooldown = 0.f;
static bool g_recordedCompletion = false;

static int getSafePercent(PlayLayer* pl) {
    if (!pl) return 0;
    float raw = pl->getCurrentPercent();
    int pct = static_cast<int>(std::floor(raw + 0.5f));
    return std::clamp(pct, 0, 100);
}

static void pushRunSegment(int startPct, int endPct, bool completed) {
    startPct = std::clamp(startPct, 0, 100);
    endPct = std::clamp(endPct, 0, 100);
    if (endPct <= startPct) return;

    g_runs.push_back({ startPct, endPct, completed });
    if (g_runs.size() > 200) {
        g_runs.erase(g_runs.begin());
    }
}

static void triggerNoclipSplit(int currentPct) {
    if (g_splitCooldown > 0.f) return;

    int splitPct = std::max(currentPct, g_latestPercent);
    if (splitPct > g_segmentStart && splitPct < 100) {
        pushRunSegment(g_segmentStart, splitPct, false);
        g_segmentStart = splitPct;
        g_splitCooldown = 0.30f;
    }
}

static bool isHazardObject(GameObject* obj) {
    if (!obj) return false;
    auto type = obj->m_objectType;
    return type == GameObjectType::Hazard ||
           type == GameObjectType::AnimatedHazard ||
           type == GameObjectType::Spike ||
           type == GameObjectType::Saw;
}

class $modify(FroggiePlayLayer, PlayLayer) {
    void onEnter() {
        PlayLayer::onEnter();
        g_runs.clear();
        g_segmentStart = 0;
        g_latestPercent = 0;
        g_splitCooldown = 0.f;
        g_recordedCompletion = false;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        g_segmentStart = getSafePercent(this);
        g_latestPercent = g_segmentStart;
        g_splitCooldown = 0.f;
        g_recordedCompletion = false;
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;

        if (g_splitCooldown > 0.f) {
            g_splitCooldown = std::max(0.f, g_splitCooldown - dt);
        }

        int currentPct = getSafePercent(this);
        if (currentPct > g_latestPercent) {
            g_latestPercent = currentPct;
        }

        if (currentPct >= 100 && !g_recordedCompletion) {
            pushRunSegment(g_segmentStart, 100, true);
            g_segmentStart = 100;
            g_recordedCompletion = true;
        }
    }

    void checkCollisions(PlayerObject* player, float dt, bool full) {
        if (Mod::get()->getSettingValue<bool>("enabled") && player && g_splitCooldown <= 0.f) {
            CCRect playerBox = player->getObjectRect();
            int currentPct = getSafePercent(this);

            if (currentPct > g_segmentStart && currentPct < 100) {
                for (auto* obj : CCArrayExt<GameObject*>(this->m_objects)) {
                    if (!isHazardObject(obj)) continue;
                    if (playerBox.intersectsRect(obj->getObjectRect())) {
                        triggerNoclipSplit(currentPct);
                        break;
                    }
                }
            }
        }
        PlayLayer::checkCollisions(player, dt, full);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (Mod::get()->getSettingValue<bool>("enabled")) {
            if (object != this->m_anticheatSpike) {
                triggerNoclipSplit(getSafePercent(this));
            }
        }
        PlayLayer::destroyPlayer(player, object);
    }

    void levelComplete() {
        if (Mod::get()->getSettingValue<bool>("enabled") && !g_recordedCompletion) {
            pushRunSegment(g_segmentStart, 100, true);
            g_segmentStart = 100;
            g_recordedCompletion = true;
        }
        PlayLayer::levelComplete();
    }
};

class RunsListLayer : public CCLayer {
public:
    static RunsListLayer* create() {
        auto ret = new RunsListLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init() override {
        if (!CCLayer::init()) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto bg = extension::CCScale9Sprite::create("GJ_square01.png");
        if (!bg) return false;
        bg->setContentSize({ 320.f, 210.f });
        bg->setPosition({ winSize.width / 2.f, winSize.height / 2.f });
        bg->setOpacity(220);
        this->addChild(bg, -1);

        auto menu = CCMenu::create();
        auto btnSprite = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        if (btnSprite) {
            btnSprite->setScale(0.8f);
            auto closeBtn = CCMenuItemSpriteExtra::create(
                btnSprite,
                this,
                menu_selector(RunsListLayer::onClose)
            );
            menu->addChild(closeBtn);
        }
        menu->setPosition({ winSize.width / 2.f + 145.f, winSize.height / 2.f + 90.f });
        this->addChild(menu, 2);

        if (g_runs.empty()) {
            auto emptyLabel = CCLabelBMFont::create("No runs recorded yet.", "bigFont.fnt");
            emptyLabel->setScale(0.5f);
            emptyLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f });
            this->addChild(emptyLabel, 1);
            return true;
        }

        float startY = winSize.height / 2.f + 72.f;
        float lineHeight = 20.f;
        int totalRuns = static_cast<int>(g_runs.size());
        int startIndex = std::max(0, totalRuns - 8);

        for (int i = startIndex; i < totalRuns; i++) {
            int row = i - startIndex;
            auto& run = g_runs[i];
            auto text = run.completed
                ? fmt::format("{}-{} (Done)", run.startPercent, run.endPercent)
                : fmt::format("{}-{}", run.startPercent, run.endPercent);
            auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            label->setScale(0.42f);
            label->setPosition({ winSize.width / 2.f, startY - (row * lineHeight) });
            this->addChild(label, 1);
        }

        return true;
    }

    void onClose(CCObject*) {
        this->removeFromParentAndCleanup(true);
    }
};

class $modify(FroggieEndLevelLayer, EndLevelLayer) {
    void showLayer(bool instant) {
        EndLevelLayer::showLayer(instant);

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        if (g_runs.empty()) return;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        if (!sprite) return;
        sprite->setScale(0.7f);

        auto btn = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(FroggieEndLevelLayer::onShowRuns)
        );
        btn->setID("noclip-runs-btn"_spr);

        auto menu = CCMenu::create();
        menu->addChild(btn);
        menu->setPosition({ winSize.width - 35.f, winSize.height - 35.f });
        menu->setID("noclip-runs-menu"_spr);

        this->addChild(menu);
    }

    void onShowRuns(CCObject*) {
        if (auto listLayer = RunsListLayer::create()) {
            this->addChild(listLayer, 100);
        }
    }
};
