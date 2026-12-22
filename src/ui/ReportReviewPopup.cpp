#include "ReportReviewPopup.hpp"
#include "data/LevelList.hpp"

#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>

using namespace geode::prelude;

static char const* serverName(ReviewDecision decision) {
    switch (decision) {
        case ReviewDecision::Accept: return "accept";
        case ReviewDecision::Deny: return "deny";
        case ReviewDecision::Ban: return "ban";
    }
    return "";
}

static char const* successMessage(ReviewDecision decision) {
    switch (decision) {
        case ReviewDecision::Accept: return "Level added to the warnings";
        case ReviewDecision::Deny: return "Report denied";
        case ReviewDecision::Ban: return "Player banned";
    }
    return "";
}

ReportReviewPopup* ReportReviewPopup::create() {
    auto ret = new ReportReviewPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool ReportReviewPopup::init() {
    if (!Popup::init(380.f, 260.f)) return false;
    this->setTitle("Review Reports");

    m_status = CCLabelBMFont::create("", "bigFont.fnt");
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center);

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_content->setAnchorPoint({ .5f, .5f });
    m_mainLayer->addChildAtPosition(m_content, Anchor::Center);

    this->addActionButtons();
    this->load();
    return true;
}

// The buttons share one menu so they can be hidden together while no report is shown
void ReportReviewPopup::addActionButtons() {
    m_actions = CCMenu::create();
    m_actions->setContentSize(m_size);
    m_actions->ignoreAnchorPointForPosition(false);
    m_mainLayer->addChildAtPosition(m_actions, Anchor::Center);

    this->addButton(ButtonSprite::create("Accept", "goldFont.fnt", "GJ_button_01.png", .8f), menu_selector(ReportReviewPopup::onAccept), { 85.f, 28.f });
    this->addButton(ButtonSprite::create("Deny", "goldFont.fnt", "GJ_button_05.png", .8f), menu_selector(ReportReviewPopup::onDeny), { 190.f, 28.f });
    this->addButton(ButtonSprite::create("Ban", "goldFont.fnt", "GJ_button_06.png", .8f), menu_selector(ReportReviewPopup::onBan), { 290.f, 28.f });

    auto view = ButtonSprite::create("View", "bigFont.fnt", "GJ_button_02.png", .6f);
    view->setScale(.7f);
    this->addButton(view, menu_selector(ReportReviewPopup::onView), { 325.f, 195.f });

    auto previous = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    previous->setScale(.8f);
    this->addButton(previous, menu_selector(ReportReviewPopup::onPrevious), { -20.f, 130.f });

    auto next = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    next->setScale(.8f);
    next->setFlipX(true);
    this->addButton(next, menu_selector(ReportReviewPopup::onNext), { 400.f, 130.f });
}

void ReportReviewPopup::addButton(CCNode* sprite, SEL_MenuHandler callback, CCPoint position) {
    auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
    button->setPosition(position);
    m_actions->addChild(button);
}

void ReportReviewPopup::load() {
    m_actions->setVisible(false);
    this->setStatus("Loading...");
    m_busy = true;

    api::send(m_task, "/review/list", matjson::Value::object(), [this](api::Response response) {
        m_busy = false;
        if (response.isErr()) {
            this->setStatus(response.unwrapErr());
            return;
        }
        auto body = std::move(response).unwrap();
        for (auto& item : body["reports"]) {
            m_reports.push_back({
                .id = item["id"].as<int>().unwrapOrDefault(),
                .levelID = item["level_id"].as<int>().unwrapOrDefault(),
                .accountID = item["account_id"].as<int>().unwrapOrDefault(),
                .username = item["username"].asString().unwrapOrDefault(),
                .reason = item["reason"].asString().unwrapOrDefault(),
            });
        }
        this->showReport();
    });
}

void ReportReviewPopup::setStatus(std::string const& text) {
    m_status->setString(text.c_str());
    m_status->limitLabelWidth(m_size.width - 40.f, .4f, .1f);
}

void ReportReviewPopup::showReport() {
    m_content->removeAllChildren();
    m_actions->setVisible(!m_reports.empty());
    this->setStatus(m_reports.empty() ? "No reports waiting" : "");
    if (m_reports.empty()) return;

    m_index = std::min(m_index, m_reports.size() - 1);
    this->showReportDetails(m_reports[m_index]);
}

void ReportReviewPopup::showReportDetails(Report const& report) {
    auto addLabel = [this](std::string const& text, char const* font, float scale, CCPoint position) {
        auto label = CCLabelBMFont::create(text.c_str(), font);
        label->setAnchorPoint({ 0.f, .5f });
        label->limitLabelWidth(240.f, scale, .1f);
        label->setPosition(position);
        m_content->addChild(label);
    };
    addLabel(fmt::format("Level {}", report.levelID), "bigFont.fnt", .55f, { 30.f, 203.f });
    addLabel(fmt::format("Reported by {}", report.username), "goldFont.fnt", .5f, { 30.f, 184.f });

    auto background = NineSlice::create("square02b_001.png");
    background->setColor({ 0, 0, 0 });
    background->setOpacity(75);
    background->setContentSize({ 330.f, 108.f });
    background->setPosition({ m_size.width / 2, 115.f });
    m_content->addChild(background);

    auto reason = SimpleTextArea::create(report.reason, "chatFont.fnt", .75f, 310.f);
    reason->setAnchorPoint({ .5f, 1.f });
    reason->setPosition({ m_size.width / 2, 162.f });
    m_content->addChild(reason);

    auto page = CCLabelBMFont::create(fmt::format("{} of {}", m_index + 1, m_reports.size()).c_str(), "chatFont.fnt");
    page->setScale(.6f);
    page->setPosition({ m_size.width / 2, 53.f });
    m_content->addChild(page);
}

bool ReportReviewPopup::canAct() const {
    return !m_busy && !m_reports.empty();
}

void ReportReviewPopup::decide(ReviewDecision decision) {
    if (!this->canAct()) return;
    m_busy = true;
    auto report = m_reports[m_index];

    auto body = matjson::makeObject({ { "id", report.id }, { "action", serverName(decision) } });
    api::send(m_task, "/review/decide", std::move(body), [this, report, decision](api::Response response) {
        m_busy = false;
        if (response.isErr()) {
            Notification::create(response.unwrapErr(), NotificationIcon::Error, 2.f)->show();
            return;
        }
        if (decision == ReviewDecision::Accept) levels::add(report.levelID);
        this->removeSettledReports(report, decision);
        Notification::create(successMessage(decision), NotificationIcon::Success)->show();
        this->showReport();
    });
}

// Mirrors the server: accepting settles every report for that level, banning every report by that player
void ReportReviewPopup::removeSettledReports(Report const& decided, ReviewDecision decision) {
    std::erase_if(m_reports, [&](Report const& report) {
        switch (decision) {
            case ReviewDecision::Accept: return report.levelID == decided.levelID;
            case ReviewDecision::Ban: return report.accountID == decided.accountID;
            case ReviewDecision::Deny: return report.id == decided.id;
        }
        return false;
    });
}

void ReportReviewPopup::onPrevious(CCObject*) {
    if (!this->canAct()) return;
    m_index = (m_index + m_reports.size() - 1) % m_reports.size();
    this->showReport();
}

void ReportReviewPopup::onNext(CCObject*) {
    if (!this->canAct()) return;
    m_index = (m_index + 1) % m_reports.size();
    this->showReport();
}

void ReportReviewPopup::onView(CCObject*) {
    if (!this->canAct()) return;
    auto search = GJSearchObject::create(SearchType::Search, numToString(m_reports[m_index].levelID));
    CCDirector::get()->replaceScene(CCTransitionFade::create(.5f, LevelBrowserLayer::scene(search)));
}

void ReportReviewPopup::onAccept(CCObject*) {
    this->decide(ReviewDecision::Accept);
}

void ReportReviewPopup::onDeny(CCObject*) {
    this->decide(ReviewDecision::Deny);
}

void ReportReviewPopup::onBan(CCObject*) {
    if (!this->canAct()) return;
    createQuickPopup(
        "Ban Player",
        fmt::format("Ban <cr>{}</c> from sending reports? All of their waiting reports are removed too.", m_reports[m_index].username),
        "Cancel", "Ban",
        [self = Ref(this)](FLAlertLayer*, bool confirmed) {
            // getParent() is null once the review popup was closed
            if (confirmed && self->getParent()) self->decide(ReviewDecision::Ban);
        }
    );
}
