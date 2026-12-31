// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include <array>
#include <charconv>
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

std::filesystem::path NetworkPath() {
    return Common::FS::GetEdenPath(Common::FS::EdenPath::EdenDir) / "rustendo" / "network.json";
}

// Guards the session file, which a refresh rewrites, and the cached id_token.
std::mutex session_mutex;
std::string id_token;
std::chrono::steady_clock::time_point id_token_expiry{};
std::uint64_t account_id = 0;

/// A usable access token, renewing it first if it is about to expire. Empty when signed out or
/// Rustendo refuses. Call with `session_mutex` held.
std::string AccessToken() {
    auto session = Load();
    const auto expires = session.find("expires_at");
    const bool fresh = expires != session.end() && expires->is_number_integer() &&
                       std::time(nullptr) < expires->get<long long>() - 60;
    if (fresh) {
        return Text(session, "access_token");
    }
    const std::string refresh = Text(session, "refresh_token");
    if (refresh.empty()) {
        return {};
    }
    const auto token = Parsed(Website().Post("/oauth/token",
                                             httplib::Params{{"grant_type", "refresh_token"},
                                                             {"refresh_token", refresh},
                                                             {"client_id", ClientId}}),
                              "session refresh");
    const std::string access = Text(token, "access_token");
    const std::string rotated = Text(token, "refresh_token");
    if (access.empty() || rotated.empty()) {
        return {};
    }
    const auto lifetime = token.find("expires_in");
    session["access_token"] = access;
    session["refresh_token"] = rotated; // the old one stops working
    session["expires_at"] = static_cast<long long>(std::time(nullptr)) +
                            (lifetime != token.end() && lifetime->is_number()
                                 ? lifetime->get<long long>()
                                 : 3600);
    if (!OpenPak::Platform::WriteAtomically(SessionPath(), session.dump(2))) {
        LOG_ERROR(WebService, "[Rustendo] Could not save the renewed session");
    }
    return access;
}

nlohmann::json Authorized(const std::string& path, const char* what) {
    const std::string access = AccessToken();
    if (access.empty()) {
        return nlohmann::json::object();
    }
    return Parsed(
        Website().Get(path, httplib::Headers{{"Authorization", "Bearer " + access}}), what);
}

/// The `sub` claim (16 hex digits) of a JWT, or 0.
std::uint64_t Subject(const std::string& jwt) {
    const auto first = jwt.find('.');
    const auto second = first == std::string::npos ? first : jwt.find('.', first + 1);
    if (second == std::string::npos) {
        return 0;
    }
    std::string body = jwt.substr(first + 1, second - first - 1);
    for (char& c : body) {
        c = c == '-' ? '+' : c == '_' ? '/' : c;
    }
    body.append((4 - body.size() % 4) % 4, '=');
    std::string decoded(body.size(), '\0');
    const int length = EVP_DecodeBlock(reinterpret_cast<unsigned char*>(decoded.data()),
                                       reinterpret_cast<const unsigned char*>(body.data()),
                                       static_cast<int>(body.size()));
    if (length <= 0) {
        return 0;
    }
    decoded.resize(static_cast<std::size_t>(length));
    const auto claims = nlohmann::json::parse(decoded.c_str(), nullptr, false);
    const std::string sub = claims.is_object() ? Text(claims, "sub") : std::string{};
    std::uint64_t value = 0;
    const auto [end, error] = std::from_chars(sub.data(), sub.data() + sub.size(), value, 16);
    return error == std::errc{} && end == sub.data() + sub.size() ? value : 0;
}

} // namespace

NetworkConfig FetchNetworkConfig() {
    std::scoped_lock lock{session_mutex};
    auto doc = Authorized("/api/developers/network-config", "network settings");
    const bool answered = !Text(doc, "server_host").empty() && !Text(doc, "ca_pem").empty();
    if (answered) {
        OpenPak::Platform::WriteAtomically(NetworkPath(), doc.dump(2));
    } else {
        doc = nlohmann::json::parse(OpenPak::Platform::ReadFile(NetworkPath()), nullptr, false);
        if (!doc.is_object()) {
            return {};
        }
    }
    return {Text(doc, "server_host"), Text(doc, "nat_host"), Text(doc, "ca_pem")};
}

std::string IdToken() {
    std::scoped_lock lock{session_mutex};
    const auto now = std::chrono::steady_clock::now();
    if (!id_token.empty() && now < id_token_expiry) {
        return id_token;
    }
    const auto doc = Authorized("/api/game/id-token", "game token");
    id_token = Text(doc, "id_token");
    const auto lifetime = doc.find("expires_in");
    const long long seconds =
        lifetime != doc.end() && lifetime->is_number() ? lifetime->get<long long>() : 0;
    id_token_expiry = now + std::chrono::seconds{seconds > 120 ? seconds - 60 : 30};
    if (!id_token.empty()) {
        account_id = Subject(id_token);
    }
    return id_token;
}

std::uint64_t AccountId() {
    {
        std::scoped_lock lock{session_mutex};
        if (account_id != 0) {
            return account_id;
        }
    }
    IdToken();
    std::scoped_lock lock{session_mutex};
    return account_id;
}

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
    std::string refresh;
    {
        std::scoped_lock lock{session_mutex};
        refresh = Text(Load(), "refresh_token");
        std::error_code error;
        std::filesystem::remove(SessionPath(), error);
        id_token.clear();
        account_id = 0;
    }
    if (!refresh.empty()) {
        Website().Post("/oauth/revoke", httplib::Params{{"token", refresh}});
    }
}

} // namespace Rustendo::Account
