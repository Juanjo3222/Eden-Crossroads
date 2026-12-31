// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include <array>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <thread>

#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

#include "common/fs/path_util.h"
#include "common/httplib.h"
#include "common/logging.h"
#include "core/openpak/platform.h" // file and public-CA helpers, shared
#include "core/rustendo/account.h"

namespace Rustendo::Account {
namespace {

constexpr const char* Server = "https://rustendo.network";
// Registered for this fork. Public by design: PKCE needs no secret.
constexpr const char* ClientId = "d7281e2292e32dd7";
// No "saves": nothing here touches cloud saves.
constexpr const char* Scope = "identity+friends+presence+game";

std::filesystem::path SessionPath() {
    return Common::FS::GetEdenPath(Common::FS::EdenPath::EdenDir) / "rustendo" / "session.json";
}

// access_token, refresh_token, expires_at and username. Written owner-only.
nlohmann::json Load() {
    const auto doc = nlohmann::json::parse(OpenPak::Platform::ReadFile(SessionPath()), nullptr,
                                           false);
    return doc.is_object() ? doc : nlohmann::json::object();
}

std::string Text(const nlohmann::json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

httplib::Client Website() {
    httplib::Client client{Server};
    client.set_connection_timeout(10);
    client.set_read_timeout(15);
    OpenPak::Platform::ApplySystemCa(client);
    client.set_default_headers(
        {{"Accept", "application/json"}, {"User-Agent", "Eden-Crossroads"}});
    return client;
}

/// Logs by name and status only: the answers carry tokens and account data.
nlohmann::json Parsed(const httplib::Result& result, const char* what) {
    if (!result || result->status < 200 || result->status >= 300) {
        LOG_WARNING(WebService, "[Rustendo] {} failed ({})", what,
                    result ? std::to_string(result->status) : httplib::to_string(result.error()));
        return nlohmann::json::object();
    }
    auto doc = nlohmann::json::parse(result->body, nullptr, false);
    return doc.is_object() ? doc : nlohmann::json::object();
}

std::string Base64Url(const unsigned char* data, std::size_t size) {
    std::string out(4 * ((size + 2) / 3) + 1, '\0');
    const int length = EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()), data,
                                       static_cast<int>(size));
    out.resize(static_cast<std::size_t>(length));
    while (!out.empty() && out.back() == '=') {
        out.pop_back();
    }
    for (char& c : out) {
        c = c == '+' ? '-' : c == '/' ? '_' : c;
    }
    return out;
}

std::string Random() {
    std::array<unsigned char, 48> bytes{};
    if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
        return {};
    }
    return Base64Url(bytes.data(), bytes.size());
}

} // namespace

bool SignedIn() {
    return !Text(Load(), "refresh_token").empty();
}

std::string DisplayName() {
    return Text(Load(), "username");
}

std::string SignIn(const std::function<void(const std::string&)>& open_browser,
                   std::stop_token stop) {
    const std::string verifier = Random();
    const std::string state = Random();
    if (verifier.empty() || state.empty()) {
        return "Could not prepare a secure sign-in.";
    }
    std::array<unsigned char, SHA256_DIGEST_LENGTH> digest{};
    SHA256(reinterpret_cast<const unsigned char*>(verifier.data()), verifier.size(), digest.data());
    const std::string challenge = Base64Url(digest.data(), digest.size());

    std::mutex mutex;
    std::condition_variable received_signal;
    std::string code;
    bool received = false;

    httplib::Server server;
    server.Get("/callback", [&](const httplib::Request& request, httplib::Response& response) {
        response.set_header("Cache-Control", "no-store");
        response.set_header("Referrer-Policy", "no-referrer");
        if (request.get_param_value("state") != state) {
            response.status = 400;
            return;
        }
        {
            std::scoped_lock lock{mutex};
            code = request.get_param_value("code");
            received = true;
        }
        response.set_content(code.empty() ? "Sign-in was not completed. You can close this tab."
                                          : "Done. You can close this tab and go back to Eden.",
                             "text/plain");
        received_signal.notify_all();
    });
    const int port = server.bind_to_any_port("127.0.0.1");
    if (port <= 0) {
        return "Could not open a local port for the sign-in.";
    }
    std::thread listener{[&server] { void(server.listen_after_bind()); }};
    server.wait_until_ready();

    const std::string redirect_uri = fmt::format("http://127.0.0.1:{}/callback", port);
    open_browser(fmt::format("{}/oauth/authorize?response_type=code&client_id={}"
                             "&redirect_uri=http%3A%2F%2F127.0.0.1%3A{}%2Fcallback&scope={}"
                             "&code_challenge_method=S256&code_challenge={}&state={}",
                             Server, ClientId, port, Scope, challenge, state));
    {
        std::unique_lock lock{mutex};
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes{5};
        while (!received && !stop.stop_requested() &&
               std::chrono::steady_clock::now() < deadline) {
            received_signal.wait_for(lock, std::chrono::milliseconds{200});
        }
    }
    server.stop();
    listener.join();

    if (stop.stop_requested()) {
        return "Sign-in cancelled.";
    }
    if (!received) {
        return "Sign-in timed out. Try again.";
    }
    if (code.empty()) {
        return "Sign-in was not allowed.";
    }

    auto website = Website();
    const httplib::Params exchange{{"grant_type", "authorization_code"},
                                   {"code", code},
                                   {"code_verifier", verifier},
                                   {"redirect_uri", redirect_uri},
                                   {"client_id", ClientId}};
    auto answer = website.Post("/oauth/token", exchange);
#ifdef __ANDROID__
    // Android cuts a background app's network, and the browser is still in front when it answers.
    // Retry until the player is back. A failed connection never sent the code, so it is unused.
    for (int i = 0; i < 120 && !answer && answer.error() == httplib::Error::Connection; ++i) {
        std::this_thread::sleep_for(std::chrono::seconds{1});
        answer = website.Post("/oauth/token", exchange);
    }
#endif
    const auto token = Parsed(answer, "token exchange");
    const std::string access = Text(token, "access_token");
    const std::string refresh = Text(token, "refresh_token");
    if (access.empty() || refresh.empty()) {
        return "Rustendo did not accept the sign-in.";
    }
    const auto me = Parsed(
        website.Get("/api/me", httplib::Headers{{"Authorization", "Bearer " + access}}),
        "profile");
    const auto expires = token.find("expires_in");
    const nlohmann::json session{
        {"access_token", access},
        {"refresh_token", refresh},
        {"expires_at", static_cast<long long>(std::time(nullptr)) +
                           (expires != token.end() && expires->is_number()
                                ? expires->get<long long>()
                                : 3600)},
        {"username", Text(me, "username")},
    };
    if (!OpenPak::Platform::WriteAtomically(SessionPath(), session.dump(2))) {
        return "Could not save the session.";
    }
    LOG_INFO(WebService, "[Rustendo] Signed in");
    return {};
}

void SignOut() {
    const std::string refresh = Text(Load(), "refresh_token");
    std::error_code error;
    std::filesystem::remove(SessionPath(), error);
    if (!refresh.empty()) {
        Website().Post("/oauth/revoke", httplib::Params{{"token", refresh}});
    }
}

} // namespace Rustendo::Account
