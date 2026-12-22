#include "LevelReportPopup.hpp"
#include "ReportReviewPopup.hpp"
#include "Constants.hpp"
#include "data/LevelList.hpp"

#include <Geode/binding/GJAccountManager.hpp>

using namespace geode::prelude;

static void showError(std::string const& text) {
    Notification::create(text, NotificationIcon::Error, 2.f)->show();
}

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
    this->addInputs(levelID);
    this->addButtons();
    return true;
}

void LevelReportPopup::addInputs(int levelID) {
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
    m_reasonInput->setMaxCharCount(constants::MAX_REASON_LENGTH);
    m_mainLayer->addChildAtPosition(m_reasonInput, Anchor::Center, { 0.f, -17.f });

    auto sender = CCLabelBMFont::create(
        fmt::format("Sent as {}", GJAccountManager::sharedState()->m_username).c_str(), "chatFont.fnt"
    );
    sender->setScale(.55f);
    sender->setOpacity(170);
    m_mainLayer->addChildAtPosition(sender, Anchor::Bottom, { 0.f, 51.f });
}

void LevelReportPopup::addButtons() {
    m_sendButton = CCMenuItemSpriteExtra::create(
        ButtonSprite::create("Send", "goldFont.fnt", "GJ_button_01.png", .8f),
        this, menu_selector(LevelReportPopup::onSend)
    );
    m_sendButton->setID("send-button");
    m_buttonMenu->addChildAtPosition(m_sendButton, Anchor::Bottom, { 0.f, 27.f });

    if (!levels::isReviewer(api::currentAccountID())) return;

    auto sprite = ButtonSprite::create("Review", "bigFont.fnt", "GJ_button_04.png", .6f);
    sprite->setScale(.7f);
    auto reviewButton = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(LevelReportPopup::onReview));
    reviewButton->setID("review-button");
    m_buttonMenu->addChildAtPosition(reviewButton, Anchor::BottomRight, { -42.f, 27.f });
}

void LevelReportPopup::setSending(bool sending) {
    m_sendButton->setEnabled(!sending);
    m_sendButton->setOpacity(sending ? 120 : 255);
}

std::optional<int> LevelReportPopup::readLevelID() const {
    auto levelID = numFromString<int>(m_idInput->getString()).unwrapOr(0);
    if (levelID < 1) {
        showError("Enter a valid level ID");
        return std::nullopt;
    }
    if (levels::isFlagged(levelID)) {
        showError("This level already has a warning");
        return std::nullopt;
    }
    return levelID;
}

std::optional<std::string> LevelReportPopup::readReason() const {
    auto reason = string::trim(m_reasonInput->getString());
    if (reason.size() < constants::MIN_REASON_LENGTH) {
        showError("Please describe what is seizure-inducing");
        return std::nullopt;
    }
    return reason;
}

void LevelReportPopup::onSend(CCObject*) {
    auto levelID = this->readLevelID();
    if (!levelID) return;
    auto reason = this->readReason();
    if (!reason) return;

    this->setSending(true);
    Notification::create("Sending report...", NotificationIcon::Loading, 1.f)->show();

    auto body = matjson::makeObject({ { "level_id", *levelID }, { "reason", *reason } });
    api::send(m_task, "/report", std::move(body), [this](api::Response response) {
        if (response.isErr()) {
            showError(response.unwrapErr());
            this->setSending(false);
            return;
        }
        Notification::create("Report sent, thank you!", NotificationIcon::Success)->show();
        this->onClose(nullptr);
    });
}

void LevelReportPopup::onReview(CCObject*) {
    ReportReviewPopup::create()->show();
}
