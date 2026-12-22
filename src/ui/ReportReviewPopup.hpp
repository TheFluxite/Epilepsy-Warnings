#pragma once

#include "api/Api.hpp"

enum class ReviewDecision { Accept, Deny, Ban };

/// Shows the waiting reports one at a time
class ReportReviewPopup : public geode::Popup {
public:
    static ReportReviewPopup* create();

protected:
    struct Report {
        int id;
        int levelID;
        int accountID;
        std::string username;
        std::string reason;
    };

    std::vector<Report> m_reports;
    size_t m_index = 0;
    bool m_busy = false;
    cocos2d::CCLabelBMFont* m_status = nullptr;
    cocos2d::CCNode* m_content = nullptr;
    cocos2d::CCMenu* m_actions = nullptr;
    api::Task m_task;

    bool init() override;
    void addActionButtons();
    void addButton(cocos2d::CCNode* sprite, cocos2d::SEL_MenuHandler callback, cocos2d::CCPoint position);

    void load();
    void setStatus(std::string const& text);
    void showReport();
    void showReportDetails(Report const& report);

    bool canAct() const;
    void decide(ReviewDecision decision);
    void removeSettledReports(Report const& decided, ReviewDecision decision);

    void onPrevious(cocos2d::CCObject*);
    void onNext(cocos2d::CCObject*);
    void onView(cocos2d::CCObject*);
    void onAccept(cocos2d::CCObject*);
    void onDeny(cocos2d::CCObject*);
    void onBan(cocos2d::CCObject*);
};
