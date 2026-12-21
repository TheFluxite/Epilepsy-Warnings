#include "LevelReportPopup.hpp"
#include "ReportReviewPopup.hpp"

#include <Geode/binding/GJAccountManager.hpp>

using namespace geode::prelude;

// Keep in sync with the server
static constexpr size_t MIN_REASON = 10;
static constexpr size_t MAX_REASON = 300;

LevelReportPopup* LevelReportPopup::create(int levelID) {
    auto ret = new LevelReportPopup();
    if (ret->init(levelID)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool LevelReportPopup::init(int levelID) {
    if (!Popup::init(340.f, 240.f)) return false;
    this->setTitle("Report Level");

    m_idInput = TextInput::create(150.f, "Level ID");
    m_idInput->setLabel("Level ID");
    m_idInput->setCommonFilter(CommonFilter::Uint);
    m_idInput->setNumericMode(true);
    m_idInput->setMaxCharCount(10);
    m_idInput->setString(numToString(levelID));
    m_mainLayer->addChildAtPosition(m_idInput, Anchor::Top, { 0.f, -67.f });

    m_reasonInput = TextInput::createMultiline({ 300.f, 75.f }, "What flashes, and where in the level?", "chatFont.fnt");
    m_reasonInput->setLabel("Why is it seizure-inducing?");
    m_reasonInput->setCommonFilter(CommonFilter::Text);
    m_reasonInput->setMaxCharCount(MAX_REASON);
    m_mainLayer->addChildAtPosition(m_reasonInput, Anchor::Center, { 0.f, -17.f });

    auto account = CCLabelBMFont::create(
        fmt::format("Sent as {}", GJAccountManager::sharedState()->m_username).c_str(), "chatFont.fnt"
    );
    account->setScale(.55f);
    account->setOpacity(170);
    m_mainLayer->addChildAtPosition(account, Anchor::Bottom, { 0.f, 51.f });

    m_sendButton = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Send", "goldFont.fnt", "GJ_button_01.png", .8f),
        this, menu_selector(LevelReportPopup::onSend)
    );
    m_sendButton->setID("send-button");
    m_buttonMenu->addChildAtPosition(m_sendButton, Anchor::Bottom, { 0.f, 27.f });

    if (levels::isReviewer(GJAccountManager::sharedState()->m_accountID)) {
        auto sprite = ButtonSprite::create("Review", "bigFont.fnt", "GJ_button_04.png", .6f);
        sprite->setScale(.7f);
        auto review = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(LevelReportPopup::onReview));
        review->setID("review-button");
        m_buttonMenu->addChildAtPosition(review, Anchor::BottomRight, { -42.f, 27.f });
    }
    return true;
}

void LevelReportPopup::onSend(CCObject*) {
    auto levelID = numFromString<int>(m_idInput->getString()).unwrapOr(0);
    if (levelID < 1) {
        Notification::create("Enter a valid level ID", NotificationIcon::Error)->show();
        return;
    }
    if (levels::isFlagged(levelID)) {
        Notification::create("This level already has a warning", NotificationIcon::Info)->show();
        return;
    }
    auto reason = string::trim(m_reasonInput->getString());
    if (reason.size() < MIN_REASON) {
        Notification::create("Please describe what is seizure-inducing", NotificationIcon::Error)->show();
        return;
    }

    m_sendButton->setEnabled(false);
    m_sendButton->setOpacity(120);
    Notification::create("Sending report...", NotificationIcon::Loading, 1.f)->show();

    server::send(
        m_task, "/report",
        matjson::makeObject({ { "level_id", levelID }, { "reason", reason } }),
        [this](server::Response response) {
            if (response.isErr()) {
                Notification::create(response.unwrapErr(), NotificationIcon::Error, 2.f)->show();
                m_sendButton->setEnabled(true);
                m_sendButton->setOpacity(255);
                return;
            }
            Notification::create("Report sent, thank you!", NotificationIcon::Success)->show();
            this->onClose(nullptr);
        }
    );
}

void LevelReportPopup::onReview(CCObject*) {
    ReportReviewPopup::create()->show();
}
