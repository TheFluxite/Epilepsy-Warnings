#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>

// The list of levels is downloaded once and checked locally, so opening a level never needs a request.
namespace levels {
    /// Downloads the list again if the saved one is old. Main thread only.
    void refresh();
    bool isFlagged(int levelID);
    /// Flags a level right away, without waiting for the next download
    void add(int levelID);
    /// Only decides whether to show the review button; the server checks for itself
    bool isReviewer(int accountID);
}

namespace reviewers {
    /// Once per launch: asks the server how many reports wait and tells a reviewer about them. Main thread only.
    void announceWaitingReports();
}

namespace server {
    using Response = geode::Result<matjson::Value>;
    using Task = geode::async::TaskHolder<Response>;

    /// Verifies the player's account with Argon, then sends `body` to the server.
    /// Main thread only. The callback gets the server's reply, or an error to show the player.
    void send(Task& task, std::string path, matjson::Value body, geode::Function<void(Response)> callback);
}
