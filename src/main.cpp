#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <vector>

using namespace geode::prelude;

struct RunEntry {
    int startPercent;
    int endPercent;
};

static std::vector<RunEntry> g_runs;
static int g_currentStartPercent = 0;

class $modify(FroggiePlayLayer, PlayLayer) {
    void onEnter() {
        PlayLayer::onEnter();
        g_runs.clear();
        g_currentStartPercent = 0;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        g_currentStartPercent = static_cast<int>(this->getCurrentPercent());
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (Mod::get()->getSettingValue<bool>("enabled")) {
            int deathPercent = static_cast<int>(this->getCurrentPercent());
            if (deathPercent >= g_currentStartPercent) {
                g_runs.push_back({ g_currentStartPercent, deathPercent });
                if (g_runs.size() > 200) {
                    g_runs.erase(g_runs.begin());
                }
            }
        }
        PlayLayer::destroyPlayer(player, object);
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
        bg->setContentSize({ 300.f, 200.f });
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
        menu->setPosition({ winSize.width / 2.f + 135.f, winSize.height / 2.f + 85.f });
        this->addChild(menu, 2);

        if (g_runs.empty()) {
            auto emptyLabel = CCLabelBMFont::create("No runs recorded yet.", "bigFont.fnt");
            emptyLabel->setScale(0.5f);
            emptyLabel->setPosition({ winSize.width / 2.f, winSize.height / 2.f });
            this->addChild(emptyLabel, 1);
            return true;
        }

        float startY = winSize.height / 2.f + 70.f;
        float lineHeight = 20.f;
        int maxDisplay = std::min(static_cast<int>(g_runs.size()), 8);

        for (int i = 0; i < maxDisplay; i++) {
            auto& run = g_runs[i];
            auto text = fmt::format("Start {}%  ->  Died {}%", run.startPercent, run.endPercent);
            auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            label->setScale(0.4f);
            label->setPosition({ winSize.width / 2.f, startY - (i * lineHeight) });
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
