#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/async.hpp>

namespace api {
    using Response = geode::Result<matjson::Value>;
    using Task = geode::async::TaskHolder<Response>;

    int currentAccountID();
    bool isLoggedIn();

    /// Verifies the account with Argon, then posts `body` to `path`.
    /// The callback gets the server's reply, or an error message to show the player.
    void send(Task& task, std::string path, matjson::Value body, geode::Function<void(Response)> callback);
}
