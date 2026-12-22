#include "WaitingReportsNotice.hpp"
#include "ReportReviewPopup.hpp"
#include "api/Api.hpp"
#include "data/LevelList.hpp"

#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>

using namespace geode::prelude;

namespace waiting_reports {
    static int s_count = 0;
    static bool s_checked = false;

    static std::string message(int count) {
        if (count == 1) return "<cy>1</c> Epilepsy-Report is waiting for you!";
        return fmt::format("<cy>{}</c> Epilepsy-Reports are waiting for you!", count);
    }

    static bool isTransitioning() {
        auto scene = CCDirector::get()->getRunningScene();
        return !scene || typeinfo_cast<CCTransitionScene*>(scene);
    }

    static bool isInLevel() {
        return PlayLayer::get() || LevelEditorLayer::get();
    }

    // An alert shown mid-transition is deleted along with the transition scene, so try again
    // next frame. In a level it would interrupt play, so it waits for the next main menu.
    static void showWhenReady() {
        if (s_count < 1) return;
        if (isTransitioning()) {
            queueInMainThread(showWhenReady);
            return;
        }
        if (isInLevel()) return;

        createQuickPopup(
            "Epilepsy Warnings", message(std::exchange(s_count, 0)), "Later", "Review",
            [](FLAlertLayer*, bool review) {
                if (review) ReportReviewPopup::create()->show();
            }
        );
    }

    void announce() {
        if (s_count > 0) return showWhenReady();
        if (s_checked || !levels::isReviewer(api::currentAccountID())) return;
        s_checked = true;

        // Leaked on purpose: a static destructor could run after the async runtime has shut down
        static auto task = new api::Task();
        api::send(*task, "/review/count", matjson::Value::object(), [](api::Response response) {
            if (response.isErr()) {
                log::warn("Could not check for waiting reports: {}", response.unwrapErr());
                return;
            }
            s_count = response.unwrap()["pending"].as<int>().unwrapOr(0);
            showWhenReady();
        });
    }
}
