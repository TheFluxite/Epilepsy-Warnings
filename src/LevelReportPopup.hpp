#pragma once

#include "Server.hpp"

class LevelReportPopup : public geode::Popup {
public:
    static LevelReportPopup* create(int levelID);

protected:
    geode::TextInput* m_idInput = nullptr;
    geode::TextInput* m_reasonInput = nullptr;
    CCMenuItemSpriteExtra* m_sendButton = nullptr;
    server::Task m_task;

    bool init(int levelID);
    void onSend(cocos2d::CCObject*);
    void onReview(cocos2d::CCObject*);
};
