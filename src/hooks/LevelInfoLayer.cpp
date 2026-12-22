#include "api/Api.hpp"
#include "data/LevelList.hpp"
#include "ui/LevelReportPopup.hpp"

#include <Geode/modify/LevelInfoLayer.hpp>

using namespace geode::prelude;

class $modify(WarningLevelInfoLayer, LevelInfoLayer) {
    struct Fields {
        bool m_shouldWarn = false;
    };

    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;

        int levelID = level->m_levelID.value();
        if (levelID < 1) return true;

        this->addReportButton();
        levels::refresh();
        m_fields->m_shouldWarn = levels::isFlagged(levelID);
        return true;
    }

    void onEnterTransitionDidFinish() {
        LevelInfoLayer::onEnterTransitionDidFinish();
        if (std::exchange(m_fields->m_shouldWarn, false)) {
            this->showWarning();
        }
    }

    void addReportButton() {
        auto menu = this->getChildByID("left-side-menu");
        if (!menu) {
            log::warn("Could not find the menu for the report button");
            return;
        }
        auto sprite = CCSprite::createWithSpriteFrameName("GJ_reportBtn_001.png");
        limitNodeSize(sprite, { 30.f, 30.f }, 1.f, .1f);
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(WarningLevelInfoLayer::onReport));
        button->setID("report-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void onReport(CCObject*) {
        if (!api::isLoggedIn()) {
            FLAlertLayer::create(
                "Not Logged In",
                "You need to be <cy>logged in</c> to your Geometry Dash account to report a level.",
                "OK"
            )->show();
            return;
        }
        LevelReportPopup::create(m_level->m_levelID.value())->show();
    }

    void showWarning() {
        auto alert = FLAlertLayer::create(
            "WARNING!",
            "This level is in the Epileptic Warnings Database and may contain seizure-inducing effects!",
            "OK"
        );
        // By default the alert attaches to the running scene, which can still be the transition
        // scene; that one is deleted when the fade ends, taking the alert with it
        alert->m_scene = this;
        FMODAudioEngine::sharedEngine()->playEffect("chestClick.ogg");
        alert->show();
    }
};
