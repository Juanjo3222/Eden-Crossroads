// SPDX-FileCopyrightText: 2026 tobagin
// SPDX-FileCopyrightText: Copyright 2026 OpenPak
// SPDX-FileCopyrightText: 2026 Eden Emulator Project
// SPDX-License-Identifier: AGPL-3.0-only
// Cut down from OpenPak Harbor 7cfd24cf57 (core/openpak/account.cpp and session.cpp).

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>

#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/x509.h>

#include "common/fs/path_util.h"
#include "common/httplib.h"
#include "common/logging.h"
#include "core/openpak/account.h"
#include "core/openpak/connection.h"
#include "core/openpak/platform.h"

namespace OpenPak::Account {
namespace {

// The console's hostnames; the console server answers to them and routes by SNI.
constexpr const char* DauthHost = "dauth-lp1.ndas.srv.nintendo.net";
constexpr const char* AauthHost = "aauth-lp1.ndas.srv.nintendo.net";
constexpr const char* BaasHost = "e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com";
constexpr const char* BaasClientId = "8f849b5d34778d8e";
// The audience of the account's own id_token (the console's Nintendo Account client).
constexpr const char* LinkClientId = "6ffd70c434d303c8";

std::mutex mutex;
std::string cached_token;
u64 cached_program = 0;
std::chrono::steady_clock::time_point cached_expiry{};

std::filesystem::path Directory() {
    return Common::FS::GetEdenPath(Common::FS::EdenPath::EdenDir) / "openpak";
}

// bearer, device_id, device_password and account_id. Written owner-only.
nlohmann::json Load() {
    const auto doc = nlohmann::json::parse(Platform::ReadFile(Directory() / "session.json"),
                                           nullptr, false);
    return doc.is_object() ? doc : nlohmann::json::object();
}

bool Save(const nlohmann::json& doc) {
    return Platform::WriteAtomically(Directory() / "session.json", doc.dump(2));
}

std::string Text(const nlohmann::json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

/// Logs by name and status only: the answers carry account data.
nlohmann::json Parsed(const httplib::Result& result, const char* what) {
    if (!result || result->status < 200 || result->status >= 300) {
        LOG_WARNING(WebService, "[OpenPak] {} failed ({})", what,
                    result ? std::to_string(result->status) : httplib::to_string(result.error()));
        return nlohmann::json::object();
    }
    auto doc = nlohmann::json::parse(result->body, nullptr, false);
    return doc.is_object() ? doc : nlohmann::json::object();
}

/// The website, verified against public roots only.
std::unique_ptr<httplib::Client> Website() {
    auto client = std::make_unique<httplib::Client>(NetworkProfile::DefaultSite);
    client->set_connection_timeout(10);
    client->set_read_timeout(15);
    Platform::ApplySystemCa(*client);
    client->set_default_headers(
        {{"Accept", "application/json"}, {"X-OpenPak-Client", Platform::ClientHeader()}});
    return client;
}

/// The certificate every console host asks for. Self-signed, one per install.
bool EnsureDeviceCertificate(const std::filesystem::path& cert_path,
                             const std::filesystem::path& key_path) {
    if (std::filesystem::exists(cert_path) && std::filesystem::exists(key_path)) {
        return true;
    }
    EVP_PKEY* const key = EVP_RSA_gen(2048);
    X509* const cert = X509_new();
    bool ok = key != nullptr && cert != nullptr;
    if (ok) {
        ASN1_INTEGER_set(X509_get_serialNumber(cert), 1);
        X509_set_version(cert, 2);
        X509_gmtime_adj(X509_getm_notBefore(cert), -86400);
        X509_gmtime_adj(X509_getm_notAfter(cert), 10L * 365 * 86400);
        X509_set_pubkey(cert, key);
        X509_NAME* const name = X509_NAME_new();
        X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC,
                                   reinterpret_cast<const unsigned char*>("Eden Crossroads device"),
                                   -1, -1, 0);
        ok = X509_set_subject_name(cert, name) != 0 && X509_set_issuer_name(cert, name) != 0 &&
             X509_sign(cert, key, EVP_sha256()) != 0;
        X509_NAME_free(name);
    }
    const auto pem = [](auto&& write) {
        std::string out;
        BIO* const bio = BIO_new(BIO_s_mem());
        if (bio && write(bio)) {
            char* data = nullptr;
            const long size = BIO_get_mem_data(bio, &data);
            out.assign(data, static_cast<std::size_t>(size));
        }
        BIO_free(bio);
        return out;
    };
    if (ok) {
        const std::string cert_pem = pem([&](BIO* bio) { return PEM_write_bio_X509(bio, cert); });
        const std::string key_pem = pem([&](BIO* bio) {
            return PEM_write_bio_PrivateKey(bio, key, nullptr, nullptr, 0, nullptr, nullptr);
        });
        ok = !cert_pem.empty() && !key_pem.empty() &&
             Platform::WriteAtomically(key_path, key_pem) &&
             Platform::WriteAtomically(cert_path, cert_pem);
    }
    X509_free(cert);
    EVP_PKEY_free(key);
    return ok;
}

/// A client for one console hostname that connects to the console server, verified against the
/// pinned CA only.
std::unique_ptr<httplib::SSLClient> Console(const char* host) {
    const auto cert = Directory() / "device.pem";
    const auto key = Directory() / "device.key";
    auto client =
        std::make_unique<httplib::SSLClient>(host, 443, cert.string(), key.string());
    client->set_hostname_addr_map({{host, Connection::ConsoleServer()}});
    client->set_ca_cert_path(Platform::CaPath().string());
    client->enable_server_certificate_verification(true);
    client->set_connection_timeout(10);
    client->set_read_timeout(15);
    client->set_follow_location(false);
    httplib::Headers headers{{"X-OpenPak-Client", Platform::ClientHeader()}};
    if (std::string_view{host} == DauthHost) {
        static const std::string run = [] {
            unsigned char bytes[16]{};
            RAND_bytes(bytes, sizeof(bytes));
            std::string hex;
            for (const unsigned char b : bytes) {
                hex += fmt::format("{:02x}", b);
            }
            return hex;
        }();
        headers.emplace("X-OpenPak-Console-Session", run);
    }
    client->set_default_headers(std::move(headers));
    return client;
}

httplib::Headers Bearer(const std::string& token) {
    return {{"Authorization", "Bearer " + token}};
}

/// dauth, aauth, then the BAAS device account. `account_id_token` links it on the way. Returns the
/// login answer, or an empty object.
nlohmann::json ConsoleLogin(nlohmann::json& session, u64 program_id, const std::string& version,
                            const std::string& account_id_token) {
    if (!EnsureDeviceCertificate(Directory() / "device.pem", Directory() / "device.key")) {
        LOG_ERROR(WebService, "[OpenPak] Could not create the device certificate");
        return nlohmann::json::object();
    }
    auto dauth = Console(DauthHost);
    const auto challenge = Parsed(dauth->Post("/v8/challenge"), "dauth challenge");
    if (Text(challenge, "challenge").empty()) {
        return nlohmann::json::object();
    }
    // The server has no console key to check the MAC with; sent because the shape is the console's.
    unsigned char mac[32]{};
    RAND_bytes(mac, sizeof(mac));
    char mac_text[45]{};
    EVP_EncodeBlock(reinterpret_cast<unsigned char*>(mac_text), mac, sizeof(mac));
    const nlohmann::json request{
        {"system_version", "22.2.0-0.0"},
        {"fw_revision", "0"},
        {"key_generation", 11},
        {"challenge", Text(challenge, "challenge")},
        {"mac", std::string{mac_text}},
        {"ist", false},
        {"token_requests", nlohmann::json::array({{{"client_id", BaasClientId}}})},
    };
    const auto device = Parsed(
        dauth->Post("/v8/device_auth_tokens", request.dump(), "application/json"), "device token");
    if (!device.contains("results") || !device["results"].is_array() || device["results"].empty()) {
        return nlohmann::json::object();
    }
    const std::string device_token = Text(device["results"][0], "device_auth_token");

    std::string application_auth_token;
    if (program_id != 0) {
        const httplib::Params params{{"application_id", fmt::format("{:016x}", program_id)},
                                     {"application_version", version}};
        const auto answer = Parsed(
            Console(AauthHost)->Post("/v5/application_auth_token", Bearer(device_token), params),
            "application auth");
        application_auth_token = Text(answer, "application_auth_token");
    }

    auto baas = Console(BaasHost);
    const httplib::Params exchange{
        {"assertion", device_token},
        {"grant_type", "urn:ietf:params:oauth:grant-type:token-exchange"}};
    const auto application =
        Parsed(baas->Post("/1.0.0/application/token", exchange), "application token");
    const std::string application_token = Text(application, "accessToken");
    if (application_token.empty()) {
        return nlohmann::json::object();
    }

    if (Text(session, "device_id").empty()) {
        const auto created = Parsed(
            baas->Post("/1.0.0/users", Bearer(application_token), "{}", "application/json"),
            "device account");
        if (!created.contains("deviceAccounts") || !created["deviceAccounts"].is_array() ||
            created["deviceAccounts"].empty()) {
            return nlohmann::json::object();
        }
        session["device_id"] = Text(created["deviceAccounts"][0], "id");
        session["device_password"] = Text(created["deviceAccounts"][0], "password");
        if (!Save(session)) {
            return nlohmann::json::object();
        }
    }

    httplib::Params login{{"id", Text(session, "device_id")},
                          {"password", Text(session, "device_password")}};
    if (!account_id_token.empty()) {
        login.emplace("idToken", account_id_token);
    }
    if (!application_auth_token.empty()) {
        login.emplace("appAuthNToken", application_auth_token);
    }
    const char* const path = account_id_token.empty() ? "/1.0.0/login" : "/1.0.0/federation";
    return Parsed(baas->Post(path, Bearer(application_token), login), "console login");
}

u64 UserId(const nlohmann::json& login) {
    if (!login.contains("user") || !login["user"].is_object()) {
        return 0;
    }
    return std::strtoull(Text(login["user"], "id").c_str(), nullptr, 16);
}

} // namespace

// No lock on these reads: the file is replaced atomically, and the lock is held across the game's
// network requests, which would stall the window.
bool SignedIn() {
    return !Text(Load(), "account_id").empty();
}

std::string DisplayName() {
    return Text(Load(), "display_name");
}

void FetchDisplayName() {
    const std::string bearer = Text(Load(), "bearer");
    if (bearer.empty()) {
        return;
    }
    const auto me = Parsed(Website()->Get("/api/v1/me", Bearer(bearer)), "profile");
    const std::string name = Text(me, "display_name");
    std::scoped_lock lock{mutex};
    auto session = Load();
    if (!name.empty() && Text(session, "bearer") == bearer) {
        session["display_name"] = name;
        Save(session);
    }
}

std::string SignIn(std::string_view email, std::string_view password) {
    if (!Connection::Run(Common::FS::GetEdenPath(Common::FS::EdenPath::EdenDir))) {
        return "Could not reach OpenPak.";
    }
    std::scoped_lock lock{mutex};
    auto website = Website();
    const nlohmann::json credentials{{"email", std::string{email}},
                                     {"password", std::string{password}}};
    const auto answer = website->Post("/api/v1/token", credentials.dump(), "application/json");
    if (answer && (answer->status == 401 || answer->status == 403)) {
        return "Wrong email or password.";
    }
    const auto token = Parsed(answer, "sign-in");
    if (token.value("two_factor_required", false)) {
        return "This account uses two-step verification, which is not supported yet.";
    }
    const std::string bearer = Text(token, "token");
    if (bearer.empty()) {
        return "OpenPak did not accept the sign-in.";
    }
    const auto link = Parsed(
        website->Post("/api/v1/me/switch/link", Bearer(bearer),
                      nlohmann::json{{"client_id", LinkClientId}}.dump(), "application/json"),
        "link token");
    const std::string account_token = Text(link, "id_token");
    if (account_token.empty()) {
        return "OpenPak gave no account token. Is the email address verified?";
    }
    // A new sign-in starts its own device account: an old one may belong to someone else.
    nlohmann::json session{{"bearer", bearer}};
    const auto login = ConsoleLogin(session, 0, {}, account_token);
    const u64 account_id = UserId(login);
    if (account_id == 0) {
        return "Signed in to the website, but the console server refused this install.";
    }
    session["account_id"] = fmt::format("{:016x}", account_id);
    const auto me = Parsed(website->Get("/api/v1/me", Bearer(bearer)), "profile");
    session["display_name"] = Text(me, "display_name");
    if (!Save(session)) {
        return "Could not save the session.";
    }
    cached_token.clear();
    LOG_INFO(WebService, "[OpenPak] Signed in and linked");
    return {};
}

void SignOut() {
    std::scoped_lock lock{mutex};
    const std::string bearer = Text(Load(), "bearer");
    if (!bearer.empty()) {
        Website()->Delete("/api/v1/token", Bearer(bearer));
    }
    std::error_code error;
    std::filesystem::remove(Directory() / "session.json", error);
    cached_token.clear();
}

std::string IdToken(u64 program_id, const std::string& version) {
    if (!Connection::Enabled()) {
        return {};
    }
    std::scoped_lock lock{mutex};
    const auto now = std::chrono::steady_clock::now();
    if (!cached_token.empty() && cached_program == program_id && now < cached_expiry) {
        return cached_token;
    }
    auto session = Load();
    if (Text(session, "account_id").empty()) {
        return {};
    }
    const auto login = ConsoleLogin(session, program_id, version, {});
    cached_token = Text(login, "idToken");
    cached_program = program_id;
    const auto expires = login.find("expiresIn");
    const int seconds =
        expires != login.end() && expires->is_number() ? expires->get<int>() : 3600;
    cached_expiry = now + std::chrono::seconds(seconds > 90 ? seconds - 60 : 30);
    return cached_token;
}

u64 AccountId() {
    std::scoped_lock lock{mutex};
    return std::strtoull(Text(Load(), "account_id").c_str(), nullptr, 16);
}

} // namespace OpenPak::Account
