#include "Server.hpp"
#include "ReportReviewPopup.hpp"

#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/PlayLayer.hpp>

#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>
#include <chrono>
#include <unordered_set>

using namespace geode::prelude;

// The older Worker name: Cloudflare DNS (1.1.1.1), which Geode often picks, fails to resolve the newer one
static constexpr auto SERVER_URL = "https://epilepsywarningapi.fluxitegmd.workers.dev";
static constexpr int64_t REFRESH_SECONDS = 12 * 60 * 60;
static constexpr int64_t RETRY_SECONDS = 15 * 60;

static int64_t now() {
    using namespace std::chrono;
    return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
}

namespace levels {
    static std::unordered_set<int>& flagged() {
        static std::unordered_set<int> set = [] {
            auto ids = Mod::get()->getSavedValue<std::vector<int>>("levels");
            if (ids.empty()) {
                // Nothing downloaded yet: use the list that ships with the mod
                auto bundled = file::readJson(Mod::get()->getResourcesDir() / "levels.json");
                if (bundled.isOk()) {
                    ids = bundled.unwrap().as<std::vector<int>>().unwrapOrDefault();
                }
                else {
                    log::error("Could not read the bundled list: {}", bundled.unwrapErr());
                }
            }
            return std::unordered_set<int>(ids.begin(), ids.end());
        }();
        return set;
    }

    static void save() {
        Mod::get()->setSavedValue("levels", std::vector<int>(flagged().begin(), flagged().end()));
    }

    void refresh() {
        static int64_t lastAttempt = 0;
        auto age = now() - Mod::get()->getSavedValue<int64_t>("levels-updated");
        // A negative age means the clock was changed
        if (age >= 0 && age < REFRESH_SECONDS) return;
        if (now() - lastAttempt < RETRY_SECONDS) return;
        lastAttempt = now();

        async::spawn(
            web::WebRequest().timeout(asp::Duration::fromSecs(20)).get(fmt::format("{}/list", SERVER_URL)),
            [](web::WebResponse response) {
                auto body = response.json().unwrapOrDefault();
                auto ids = body["levels"].as<std::vector<int>>();
                if (!response.ok() || ids.isErr() || ids.unwrap().empty()) {
                    // Keep warning from the list we already have
                    log::warn("Could not download the level list (code {})", response.code());
                    return;
                }
                auto list = std::move(ids).unwrap();
                flagged() = std::unordered_set<int>(list.begin(), list.end());
                save();
                Mod::get()->setSavedValue("reviewers", body["reviewers"].as<std::vector<int>>().unwrapOrDefault());
                Mod::get()->setSavedValue<int64_t>("levels-updated", now());
                log::info("Downloaded {} flagged levels", list.size());
            }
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
        return accountID > 0 && ranges::contains(Mod::get()->getSavedValue<std::vector<int>>("reviewers"), accountID);
    }
}

namespace server {
    static arc::Future<Response> request(argon::AuthFuture auth, std::string path, matjson::Value body) {
        auto token = co_await std::move(auth);
        if (token.isErr()) {
            log::warn("Argon login failed: {}", token.unwrapErr());
            co_return Err("Could not verify your account. Try logging in again.");
        }
        body["token"] = std::move(token).unwrap();

        auto response = co_await web::WebRequest()
            .timeout(asp::Duration::fromSecs(20))
            .bodyJSON(body)
            .post(fmt::format("{}{}", SERVER_URL, path));

        auto reply = response.json();
        if (response.ok() && reply.isOk()) {
            co_return Ok(std::move(reply).unwrap());
        }
        log::warn("{} failed (code {}): {}", path, response.code(), response.errorMessage());
        if (reply.isOk()) {
            if (auto error = reply.unwrap()["error"].asString(); error.isOk()) {
                co_return Err(std::move(error).unwrap());
            }
        }
        co_return Err("Could not reach the server. Try again later.");
    }

    void send(Task& task, std::string path, matjson::Value body, Function<void(Response)> callback) {
        task.spawn(request(argon::startAuth(), std::move(path), std::move(body)), std::move(callback));
    }
}

namespace reviewers {
    static int s_waiting = 0;

    // Shows the popup once a normal screen is up: not mid-transition (it would vanish with the
    // transition scene) and not while playing or editing (it would interrupt). Retries every frame
    // during a transition; otherwise waits for the next time the main menu opens.
    static void showWhenReady() {
        if (s_waiting < 1) return;
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene || typeinfo_cast<CCTransitionScene*>(scene)) {
            queueInMainThread([] { showWhenReady(); });
            return;
        }
        if (PlayLayer::get() || LevelEditorLayer::get()) return;

        auto count = std::exchange(s_waiting, 0);
        createQuickPopup(
            "Epilepsy Warnings",
            count == 1
                ? std::string("<cy>1</c> Epilepsy-Report is waiting for you!")
                : fmt::format("<cy>{}</c> Epilepsy-Reports are waiting for you!", count),
            "Later", "Review",
            [](FLAlertLayer*, bool review) {
                if (review) ReportReviewPopup::create()->show();
            }
        );
    }

    void announceWaitingReports() {
        static bool asked = false;
        if (s_waiting > 0) {
            showWhenReady();
            return;
        }
        if (asked || !levels::isReviewer(GJAccountManager::sharedState()->m_accountID)) return;
        asked = true;

        // Never destroyed: a static destructor at exit could run after the async runtime is gone
        static auto task = new server::Task();
        server::send(*task, "/review/count", matjson::Value::object(), [](server::Response response) {
            if (response.isErr()) {
                log::warn("Could not check for waiting reports: {}", response.unwrapErr());
                return;
            }
            s_waiting = response.unwrap()["pending"].as<int>().unwrapOr(0);
            showWhenReady();
        });
    }
}
