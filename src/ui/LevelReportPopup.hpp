#pragma once

#include "api/Api.hpp"

class LevelReportPopup : public geode::Popup {
public:
    static LevelReportPopup* create(int levelID);

protected:
    geode::TextInput* m_idInput = nullptr;
    geode::TextInput* m_reasonInput = nullptr;
    CCMenuItemSpriteExtra* m_sendButton = nullptr;
    api::Task m_task;

    bool init(int levelID);
    void addInputs(int levelID);
    void addButtons();
    void setSending(bool sending);

    std::optional<int> readLevelID() const;
    std::optional<std::string> readReason() const;

    void onSend(cocos2d::CCObject*);
    void onReview(cocos2d::CCObject*);
};
