#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/binding/ScrollLayer.hpp>
#include <fmt/format.h>

using namespace geode::prelude;

// ---------- Shared state ----------
struct RunEntry {
    int startPercent;
    int endPercent;
};

static std::vector<RunEntry> g_runs;
static int g_currentStartPercent = 0;

// ---------- PlayLayer hook: track attempts ----------
class $modify(FroggiePlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        g_runs.clear();
        g_currentStartPercent = 0;
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // This runs each time the player respawns — that's the start of a new attempt
        g_currentStartPercent = this->getCurrentPercentInt();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (Mod::get()->getSettingValue<bool>("enabled")) {
            // destroyPlayer is called on actual death.
            // Under noclip it usually never gets past the noclip hook, so this
            // only records real deaths (i.e. when noclip is off or practice mode).
            int deathPercent = this->getCurrentPercentInt();
            if (deathPercent >= g_currentStartPercent && !this->m_levelEndAnimationStarted) {
                g_runs.push_back({ g_currentStartPercent, deathPercent });
                if (g_runs.size() > 200) g_runs.erase(g_runs.begin());
            }
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

// ---------- Popup that lists the runs ----------
class RunsPopup : public Popup {
protected:
    bool setup() override {
        auto size = m_mainLayer->getContentSize();

        if (g_runs.empty()) {
            auto emptyLabel = CCLabelBMFont::create("No runs recorded yet.", "bigFont.fnt");
            emptyLabel->setScale(0.5f);
            emptyLabel->setPosition({ size.width / 2.f, size.height / 2.f });
            m_mainLayer->addChild(emptyLabel);
            return true;
        }

        auto scroll = ScrollLayer::create({ 280.f, 160.f });
        scroll->setPosition({ 10.f, 10.f });

        auto content = CCLayer::create();
        const float lineHeight = 22.f;
        float y = 0.f;

        for (auto& run : g_runs) {
            auto text = fmt::format("Start {}%  ->  Died {}%", run.startPercent, run.endPercent);
            auto label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            label->setScale(0.4f);
            label->setAnchorPoint({ 0.f, 0.5f });
            label->setPosition({ 5.f, y + lineHeight / 2.f });
            content->addChild(label);
            y += lineHeight;
        }

        content->setContentSize({ 280.f, std::max(y, 160.f) });
        scroll->m_contentLayer->addChild(content);
        scroll->moveToTop();

        m_mainLayer->addChild(scroll);
        return true;
    }

public:
    static RunsPopup* create() {
        auto ret = new RunsPopup();
        if (ret->init(300.f, 200.f)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

// ---------- EndLevelLayer hook: add the button ----------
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
        this->addChild(menu, 100);
    }

    void onShowRuns(CCObject*) {
        if (auto popup = RunsPopup::create()) {
            popup->show();
        }
    }
};
