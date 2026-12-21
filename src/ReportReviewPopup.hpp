#pragma once

#include "Server.hpp"

/// Shows the waiting reports one at a time. Only opens for reviewers, and the server checks every action.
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
    server::Task m_task;

    bool init() override;
    void load();
    void showReport();
    void decide(std::string action);

    void onPrevious(cocos2d::CCObject*);
    void onNext(cocos2d::CCObject*);
    void onView(cocos2d::CCObject*);
    void onAccept(cocos2d::CCObject*);
    void onDeny(cocos2d::CCObject*);
    void onBan(cocos2d::CCObject*);
};
