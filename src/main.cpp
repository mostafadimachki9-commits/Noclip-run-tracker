#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <fmt/format.h>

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
                if (g_runs.size() > 200) g_runs.erase(g_runs.begin());
            }
        }
        PlayLayer::destroyPlayer(player, object);
    }
};

class RunsPopup : public Popup<> {
protected:
    bool init(float width, float height) {
        if (!Popup::init(width, height)) return false;

        if (g_runs.empty()) {
            auto emptyLabel = CCLabelBMFont::create("No runs recorded yet.", "bigFont.fnt");
            emptyLabel->setScale(0.5f);
            emptyLabel->setPosition({ 150.f, 100.f });
            m_mainLayer->addChild(static_cast<CCNode*>(emptyLabel));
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
            content->addChild(static_cast<CCNode*>(label));
            y += lineHeight;
        }

        content->setContentSize({ 280.f, std::max(y, 160.f) });
        scroll->m_contentLayer->addChild(static_cast<CCNode*>(content));
        scroll->moveToTop();

        m_mainLayer->addChild(static_cast<CCNode*>(scroll));
        return true;
    }

public:
    static RunsPopup* create() {
        auto ret = new RunsPopup();
        if (ret && ret->init(300.f, 200.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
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
        menu->addChild(static_cast<CCNode*>(btn));
        menu->setPosition({ winSize.width - 35.f, winSize.height - 35.f });
        menu->setID("noclip-runs-menu"_spr);
        
        this->addChild(static_cast<CCNode*>(menu));
    }

    void onShowRuns(CCObject*) {
        if (auto popup = RunsPopup::create()) {
            this->addChild(static_cast<CCNode*>(popup));
        }
    }
};
