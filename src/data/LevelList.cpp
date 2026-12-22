#include "LevelList.hpp"
#include "Constants.hpp"

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <chrono>
#include <unordered_set>

using namespace geode::prelude;

namespace levels {
    static constexpr int64_t REFRESH_SECONDS = 12 * 60 * 60;
    static constexpr int64_t RETRY_SECONDS = 15 * 60;

    static constexpr auto LEVELS_KEY = "levels";
    static constexpr auto UPDATED_KEY = "levels-updated";
    static constexpr auto REVIEWERS_KEY = "reviewers";

    static int64_t now() {
        using namespace std::chrono;
        return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
    }

    static std::vector<int> loadBundledList() {
        auto bundled = file::readJson(Mod::get()->getResourcesDir() / "levels.json");
        if (bundled.isErr()) {
            log::error("Could not read the bundled level list: {}", bundled.unwrapErr());
            return {};
        }
        return bundled.unwrap().as<std::vector<int>>().unwrapOrDefault();
    }

    static std::unordered_set<int>& flagged() {
        static std::unordered_set<int> set = [] {
            auto ids = Mod::get()->getSavedValue<std::vector<int>>(LEVELS_KEY);
            if (ids.empty()) ids = loadBundledList();
            return std::unordered_set<int>(ids.begin(), ids.end());
        }();
        return set;
    }

    static void save() {
        Mod::get()->setSavedValue(LEVELS_KEY, std::vector<int>(flagged().begin(), flagged().end()));
    }

    static bool isUpToDate() {
        auto age = now() - Mod::get()->getSavedValue<int64_t>(UPDATED_KEY);
        // A negative age means the system clock was turned back
        return age >= 0 && age < REFRESH_SECONDS;
    }

    static void applyDownload(web::WebResponse const& response) {
        auto body = response.json().unwrapOrDefault();
        auto ids = body["levels"].as<std::vector<int>>().unwrapOrDefault();
        if (!response.ok() || ids.empty()) {
            log::warn("Could not download the level list (code {})", response.code());
            return;
        }
        flagged() = std::unordered_set<int>(ids.begin(), ids.end());
        save();
        Mod::get()->setSavedValue(REVIEWERS_KEY, body["reviewers"].as<std::vector<int>>().unwrapOrDefault());
        Mod::get()->setSavedValue<int64_t>(UPDATED_KEY, now());
        log::info("Downloaded {} flagged levels", ids.size());
    }

    void refresh() {
        static int64_t lastAttempt = 0;
        if (isUpToDate() || now() - lastAttempt < RETRY_SECONDS) return;
        lastAttempt = now();

        async::spawn(
            web::WebRequest().timeout(asp::Duration::fromSecs(20)).get(fmt::format("{}/list", constants::SERVER_URL)),
            [](web::WebResponse response) { applyDownload(response); }
        );
    }

    bool isFlagged(int levelID) {
        return flagged().contains(levelID);
    }

    void add(int levelID) {
        flagged().insert(levelID);
        save();
    }

    bool isReviewer(int accountID) {
        return accountID > 0 && ranges::contains(Mod::get()->getSavedValue<std::vector<int>>(REVIEWERS_KEY), accountID);
    }
}
