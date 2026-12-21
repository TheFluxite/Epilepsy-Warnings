#include "ReportReviewPopup.hpp"

#include <Geode/binding/GJSearchObject.hpp>
#include <Geode/binding/LevelBrowserLayer.hpp>

using namespace geode::prelude;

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
    m_status->setScale(.4f);
    m_mainLayer->addChildAtPosition(m_status, Anchor::Center);

    m_content = CCNode::create();
    m_content->setContentSize(m_size);
    m_content->setAnchorPoint({ .5f, .5f });
    m_mainLayer->addChildAtPosition(m_content, Anchor::Center);

    // Holds everything that acts on the shown report, so it can be hidden while there is none
    m_actions = CCMenu::create();
    m_actions->setContentSize(m_size);
    m_actions->ignoreAnchorPointForPosition(false);
    m_mainLayer->addChildAtPosition(m_actions, Anchor::Center);

    auto add = [this](CCNode* sprite, SEL_MenuHandler callback, CCPoint position) {
        auto button = CCMenuItemSpriteExtra::create(sprite, this, callback);
        button->setPosition(position);
        m_actions->addChild(button);
    };
    add(ButtonSprite::create("Accept", "goldFont.fnt", "GJ_button_01.png", .8f), menu_selector(ReportReviewPopup::onAccept), { 85.f, 28.f });
    add(ButtonSprite::create("Deny", "goldFont.fnt", "GJ_button_05.png", .8f), menu_selector(ReportReviewPopup::onDeny), { 190.f, 28.f });
    add(ButtonSprite::create("Ban", "goldFont.fnt", "GJ_button_06.png", .8f), menu_selector(ReportReviewPopup::onBan), { 290.f, 28.f });

    auto view = ButtonSprite::create("View", "bigFont.fnt", "GJ_button_02.png", .6f);
    view->setScale(.7f);
    add(view, menu_selector(ReportReviewPopup::onView), { 325.f, 195.f });

    auto left = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    left->setScale(.8f);
    add(left, menu_selector(ReportReviewPopup::onPrevious), { -20.f, 130.f });
    auto right = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
    right->setScale(.8f);
    right->setFlipX(true);
    add(right, menu_selector(ReportReviewPopup::onNext), { 400.f, 130.f });

    this->load();
    return true;
}

void ReportReviewPopup::load() {
    m_actions->setVisible(false);
    m_status->setString("Loading...");
    m_busy = true;
    server::send(m_task, "/review/list", matjson::Value::object(), [this](server::Response response) {
        m_busy = false;
        if (response.isErr()) {
            m_status->setString(response.unwrapErr().c_str());
            m_status->limitLabelWidth(m_size.width - 40.f, .4f, .1f);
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

void ReportReviewPopup::showReport() {
    m_content->removeAllChildren();
    m_actions->setVisible(!m_reports.empty());
    m_status->setString(m_reports.empty() ? "No reports waiting" : "");
    if (m_reports.empty()) return;

    m_index = std::min(m_index, m_reports.size() - 1);
    auto const& report = m_reports[m_index];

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

void ReportReviewPopup::decide(std::string action) {
    if (m_busy || m_reports.empty()) return;
    m_busy = true;
    auto report = m_reports[m_index];
    server::send(
        m_task, "/review/decide",
        matjson::makeObject({ { "id", report.id }, { "action", action } }),
        [this, report, action](server::Response response) {
            m_busy = false;
            if (response.isErr()) {
                Notification::create(response.unwrapErr(), NotificationIcon::Error, 2.f)->show();
                return;
            }
            // The server also closes the other reports a decision settles
            std::erase_if(m_reports, [&](Report const& other) {
                if (action == "accept") return other.levelID == report.levelID;
                if (action == "ban") return other.accountID == report.accountID;
                return other.id == report.id;
            });
            if (action == "accept") levels::add(report.levelID);
            Notification::create(
                action == "accept" ? "Level added to the warnings" : action == "ban" ? "Player banned" : "Report denied",
                NotificationIcon::Success
            )->show();
            this->showReport();
        }
    );
}

void ReportReviewPopup::onPrevious(CCObject*) {
    if (m_busy || m_reports.empty()) return;
    m_index = (m_index + m_reports.size() - 1) % m_reports.size();
    this->showReport();
}

void ReportReviewPopup::onNext(CCObject*) {
    if (m_busy || m_reports.empty()) return;
    m_index = (m_index + 1) % m_reports.size();
    this->showReport();
}

void ReportReviewPopup::onView(CCObject*) {
    if (m_busy || m_reports.empty()) return;
    auto search = GJSearchObject::create(SearchType::Search, numToString(m_reports[m_index].levelID));
    CCDirector::get()->replaceScene(CCTransitionFade::create(.5f, LevelBrowserLayer::scene(search)));
}

void ReportReviewPopup::onAccept(CCObject*) { this->decide("accept"); }
void ReportReviewPopup::onDeny(CCObject*) { this->decide("deny"); }

void ReportReviewPopup::onBan(CCObject*) {
    if (m_busy || m_reports.empty()) return;
    createQuickPopup(
        "Ban Player",
        fmt::format("Ban <cr>{}</c> from sending reports? All of their waiting reports are removed too.", m_reports[m_index].username),
        "Cancel", "Ban",
        [self = Ref(this)](FLAlertLayer*, bool confirmed) {
            // The popup may have been closed in the meantime
            if (confirmed && self->getParent()) self->decide("ban");
        }
    );
}
