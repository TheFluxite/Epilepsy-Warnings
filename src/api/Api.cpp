#include "Api.hpp"
#include "Constants.hpp"

#include <Geode/binding/GJAccountManager.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>

using namespace geode::prelude;

namespace api {
    static constexpr auto TIMEOUT = asp::Duration::fromSecs(20);

    static Response toResponse(std::string_view path, web::WebResponse const& response) {
        auto reply = response.json();
        if (response.ok() && reply.isOk()) {
            return Ok(std::move(reply).unwrap());
        }
        log::warn("{} failed (code {}): {}", path, response.code(), response.errorMessage());
        if (reply.isOk()) {
            if (auto error = reply.unwrap()["error"].asString(); error.isOk()) {
                return Err(std::move(error).unwrap());
            }
        }
        return Err("Could not reach the server. Try again later.");
    }

    static arc::Future<Response> post(argon::AuthFuture auth, std::string path, matjson::Value body) {
        auto token = co_await std::move(auth);
        if (token.isErr()) {
            log::warn("Argon login failed: {}", token.unwrapErr());
            co_return Err("Could not verify your account. Try logging in again.");
        }
        body["token"] = std::move(token).unwrap();

        auto response = co_await web::WebRequest()
            .timeout(TIMEOUT)
            .bodyJSON(body)
            .post(fmt::format("{}{}", constants::SERVER_URL, path));
        co_return toResponse(path, response);
    }

    int currentAccountID() {
        return GJAccountManager::sharedState()->m_accountID;
    }

    bool isLoggedIn() {
        return currentAccountID() > 0;
    }

    void send(Task& task, std::string path, matjson::Value body, Function<void(Response)> callback) {
        // startAuth reads the logged-in account, so it has to run here on the main thread
        task.spawn(post(argon::startAuth(), std::move(path), std::move(body)), std::move(callback));
    }
}
