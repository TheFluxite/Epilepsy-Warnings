#include <Geode/Geode.hpp>
#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "LevelReportPopup.hpp"
#include "Server.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    levels::refresh();
}

// Reviewers hear about waiting reports when they reach the main menu after launching the game
class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        reviewers::announceWaitingReports();
        return true;
    }
};

class $modify(MyLevelInfoLayer, LevelInfoLayer) {
    struct Fields {
        bool m_shouldWarn = false;
    };

    bool init(GJGameLevel* level, bool p1) {
        if (!LevelInfoLayer::init(level, p1))
            return false;

        int levelID = level->m_levelID.value();
        if (levelID < 1) {
            log::warn("Invalid level ID!");
            return true;
        }

        this->addReportButton();
        levels::refresh();

        m_fields->m_shouldWarn = levels::isFlagged(levelID);
        return true;
    }

    void onEnterTransitionDidFinish() {
        LevelInfoLayer::onEnterTransitionDidFinish();
        if (m_fields->m_shouldWarn) {
            m_fields->m_shouldWarn = false;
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
        auto button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(MyLevelInfoLayer::onReport));
        button->setID("report-button"_spr);
        menu->addChild(button);
        menu->updateLayout();
    }

    void onReport(CCObject*) {
        if (GJAccountManager::sharedState()->m_accountID < 1) {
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
        auto warningAlert = FLAlertLayer::create(
            "WARNING!",
            "This level is in the Epileptic Warnings Database and may contain seizure-inducing effects!",
            "OK"
        );
        FMODAudioEngine::sharedEngine()->playEffect("chestClick.ogg");
        // Attach to this layer: by default the alert goes on the running scene, which can still be
        // the temporary transition scene, and that is deleted when the fade ends
        warningAlert->m_scene = this;
        warningAlert->show();
    }
};
