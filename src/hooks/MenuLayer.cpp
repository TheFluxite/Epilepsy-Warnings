#include "ui/WaitingReportsNotice.hpp"

#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        waiting_reports::announce();
        return true;
    }
};
