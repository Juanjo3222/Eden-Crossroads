// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later
// Request shapes as used by OpenJinx (KKiiya/OpenJinx, MIT).

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <set>

#include <fmt/format.h>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>

#include "common/fs/path_util.h"
#include "common/httplib.h"
#include "common/logging.h"
#include "core/linksol/account.h"
#include "core/openpak/platform.h" // file helpers, shared

namespace LinkSol::Account {
namespace {

constexpr const char* Host = "e0d67c509fb203858ebcb2fe3f88c2aa.baas.nintendo.com";
constexpr const char* ServerAddress = "89.168.58.206";
// As used by OpenJinx; Pia needs a second address to classify the NAT.
constexpr const char* NatAddress = "145.241.167.178";

// The server's certificate as it was on 2026-12-31 (SHA-256 2C:44:CF:93:...:5E:80:75), issued by
// "SwitchNet Local CA". Only this certificate is accepted; if they replace it, replace it here.
constexpr const char* PinnedCertificate = R"pem(-----BEGIN CERTIFICATE-----
MIIKOjCCCCKgAwIBAgIQJ9mc3OneWgdRua4onkIsFzANBgkqhkiG9w0BAQsFADAx
MRswGQYDVQQDDBJTd2l0Y2hOZXQgTG9jYWwgQ0ExEjAQBgNVBAoMCVN3aXRjaE5l
dDAeFw0yNjExMDMxOTIwMDhaFw0zNjEwMzExOTIwMDhaMB0xGzAZBgNVBAMMEkdS
SUQwIHByaXZhdGUgZWRnZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEB
AM76+pgbMfG0K7HpLxKQP/zNoQKZMlm0ZtozFxJ9neBtni48mkU41oU13xM5xBOA
ffw7w0gkQRDEboXpc2l7G6w9lNhAQVbeMFXJRyTF2mx65j/ppXHOTSCJglKUGUWG
oUmeLvepFK80gAY8EkWUn4M1FvBj/ZkrZk2cP+0lbfTFCGasqznv5xxvcWXPLjRZ
ZKCqal3Z1svnQqscwb2haInlD69OuaDmUe+jAYnfdVfxuYYcODOCF7RmRkekkR/S
oStAP4TctDxAG+jgcfmZi0l62VrskIrmN6pzsPq6wNeuVC+Vqx0bv7+35r7RWkuD
XnXuPA57lFIw2Hic0nmtmoECAwEAAaOCBmAwggZcMAkGA1UdEwQCMAAwDgYDVR0P
AQH/BAQDAgWgMBMGA1UdJQQMMAoGCCsGAQUFBwMBMIIF6AYDVR0RBIIF3zCCBduC
H2RhdXRoLWxwMS5uZGFzLnNydi5uaW50ZW5kby5uZXSCI2RhdXRoLmhhYy5scDEu
bmRhcy5zcnYubmludGVuZG8ubmV0gh9kY2VydC1scDEubmRhcy5zcnYubmludGVu
ZG8ubmV0gh9hYXV0aC1scDEubmRhcy5zcnYubmludGVuZG8ubmV0giNhYXV0aC5o
YWMubHAxLm5kYXMuc3J2Lm5pbnRlbmRvLm5ldIIfYWNlcnQtbHAxLm5kYXMuc3J2
Lm5pbnRlbmRvLm5ldIIyZTBkNjdjNTA5ZmIyMDM4NThlYmNiMmZlM2Y4OGMyYWEu
YmFhcy5uaW50ZW5kby5jb22CF20tbHAxLmJhYXMubmludGVuZG8uY29tgjxjZG4t
aW1hZ2UtZTBkNjdjNTA5ZmIyMDM4NThlYmNiMmZlM2Y4OGMyYWEuYmFhcy5uaW50
ZW5kby5jb22CFWFjY291bnRzLm5pbnRlbmRvLmNvbYIZYXBpLmFjY291bnRzLm5p
bnRlbmRvLmNvbYIRbW9vbi5uaW50ZW5kby5jb22CKXByb2JsZW0tZGV0YWlscy5l
bm5vdmF0ZS5zcnYubmludGVuZG8ubmV0giJhcGkuaGFjLmxwMS5jdGVzdC5zcnYu
bmludGVuZG8ubmV0ghxhcGktbHAxLmZycy5zcnYubmludGVuZG8ubmV0ghlhcHAu
bHAxLmZpdmUubmludGVuZG8ubmV0ghljYXBpLmxwMS5vcDIubmludGVuZG8ubmV0
giRkcmFnb25zLmhhYy5scDEuZHJhZ29ucy5uaW50ZW5kby5uZXSCH3B1YmtleS5s
cDEuZHJhZ29ucy5uaW50ZW5kby5uZXSCJXN0b3JhZ2UuaGFjLmxwMS5zY3NpLnNy
di5uaW50ZW5kby5uZXSCImdvZC5oYWMubHAxLnBlbm5lLnNydi5uaW50ZW5kby5u
ZXSCImNvbnN1bWVyLmxwMS5ucG5zLnNydi5uaW50ZW5kby5uZXSCIGJlYWNoLmhh
Yy5scDEuZXNob3AubmludGVuZG8ubmV0ghxidmMtaGFjLWxwMS5jZG4ubmludGVu
ZG8ubmV0giNzZXJ2aWNlLXN0YXR1cy1scDEuY2RuLm5pbnRlbmRvLm5ldIIcYXBp
LWxwMS56bmMuc3J2Lm5pbnRlbmRvLm5ldIIZYXBpLnNlY3Quc3J2Lm5pbnRlbmRv
Lm5ldIIkcGVybWlzc2lvbi5scDEuc2F0YS5zcnYubmludGVuZG8ubmV0giZndy5o
YWMubHAxLnZlcm1pbGxpb24uc3J2Lm5pbnRlbmRvLm5ldIIidmFsLmhhYy5scDEu
cGVubmUuc3J2Lm5pbnRlbmRvLm5ldIIkZnJvLTEuaGFjLmxwMS5wZW5uZS5zcnYu
bmludGVuZG8ubmV0giRmcm8tMi5oYWMubHAxLnBlbm5lLnNydi5uaW50ZW5kby5u
ZXSCJGZyby0zLmhhYy5scDEucGVubmUuc3J2Lm5pbnRlbmRvLm5ldIIkZnJvLTQu
aGFjLmxwMS5wZW5uZS5zcnYubmludGVuZG8ubmV0gip0LWRjZTkzNzdiLWxwMS5s
cDEudC5ucGxuLnNydi5uaW50ZW5kby5uZXSCKnQtNTRhNjY2ZjUtbHAxLmxwMS50
Lm5wbG4uc3J2Lm5pbnRlbmRvLm5ldIIaZ2FtZXN5bmMubnBsbi5uaW50ZW5kby5u
ZXSCImcyZGYzM2QwMS1scDEucy5uLnNydi5uaW50ZW5kby5uZXSCH3JlY2VpdmUt
bHAxLmRnLnNydi5uaW50ZW5kby5uZXSCH3JlY2VpdmUtbHAxLmVyLnNydi5uaW50
ZW5kby5uZXSCHmJjYXQtbGlzdC1scDEuY2RuLm5pbnRlbmRvLm5ldIIeYmNhdC1k
YXRhLWxwMS5jZG4ubmludGVuZG8ubmV0giBiY2F0LXRvcGljcy1scDEuY2RuLm5p
bnRlbmRvLm5ldDAdBgNVHQ4EFgQUfgdJ4PVrcp1BLiui/gZp92h0qTgwHwYDVR0j
BBgwFoAUHA1v0vx9whl2p+VOVjM/NmS3/LIwDQYJKoZIhvcNAQELBQADggIBAJz8
DraVvM6WG8eQd1eyIXJlyYflbPuAkVCE+YoAuHftvdWsODL0ugS7XprANIuLWuBh
jjM+/UJRqgu9hT0nDJxS3C1AFEJcoq5EYQabZKY/W3goLGjuVVo1UfRaSD7xUhoG
HyNHEvE0M1weoJ1T0ZlTvlwYlqtU/vqJeO6/w8aIgkC4JUO6MFfs47vzZ52fdMV6
eZD/eBkrNgIi+ZVi8T8Y2gwUltlIbov+TGpx5NloFFSyvo74SdMnCJuyR3Y6IXLn
ZGnFZr9J9iyecU9KBLCB+Oatokyl2M0T4MX4YaBbifUoPP7oLS6dkd3E9hvhSuGP
n/t+ycxt1vkUfTK/3sRHJTkTmZHIy8qTsPd6n43LKL5EWxWZgG4DC93XUU+sK2lk
EdZN/9/GJ8xWBJ4OTJdaxePseNVlmmMCb2ybvvSIrmtVg3c7WSHQYAG1a0/wJ/Uc
mN/dhWLF17eDVLkAQfFEkJImG+0hv9z/wHH4r7yWkPhIQdr6zxlJ2wh9x/XO4bwK
BnNlvtUVqdw829ziqn5zhTlhNOTiceIIZaCKER5HP4G+bz7QYumS7QWB0alHezZL
glHoxeNPjLSvC7W8xIx9FrvzzWmzI/OfoL1+hiP3vPmPXJOigfM0lVfiFM/7waVL
1RcnauwB2bItvWjR55YwwpsqLMVe0QIDyg5CalEH
-----END CERTIFICATE-----
)pem";

std::filesystem::path Directory() {
    return Common::FS::GetEdenPath(Common::FS::EdenPath::EdenDir) / "linksol";
}

// account_id, username, id_token and access_token. Written owner-only.
nlohmann::json Load() {
    const auto doc = nlohmann::json::parse(
        OpenPak::Platform::ReadFile(Directory() / "session.json"), nullptr, false);
    return doc.is_object() ? doc : nlohmann::json::object();
}

std::string Text(const nlohmann::json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

/// The `exp` claim of a JWT, or 0.
long long Expiry(const std::string& jwt) {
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
    if (!claims.is_object()) {
        return 0;
    }
    const auto exp = claims.find("exp");
    return exp != claims.end() && exp->is_number() ? exp->get<long long>() : 0;
}

/// A client that accepts only LinkSol's pinned certificate; null if the pin cannot be written.
std::unique_ptr<httplib::SSLClient> Client() {
    const auto pin = Directory() / "server.pem";
    if (!OpenPak::Platform::WriteAtomically(pin, PinnedCertificate)) {
        return nullptr;
    }
    auto client = std::make_unique<httplib::SSLClient>(Host, 443);
    client->set_hostname_addr_map({{Host, ServerAddress}});
    client->set_ca_cert_path(pin.string());
    // The pinned certificate is not a root: trust it as it is.
    X509_VERIFY_PARAM_set_flags(SSL_CTX_get0_param(client->ssl_context()),
                                X509_V_FLAG_PARTIAL_CHAIN);
    client->enable_server_certificate_verification(true);
    client->set_follow_location(false);
    client->set_connection_timeout(10);
    client->set_read_timeout(15);
    return client;
}

/// A name from the server that is safe to use as one path component.
bool SafeName(const std::string& name) {
    return !name.empty() && name.size() <= 64 && name != "." && name != ".." &&
           name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
                                  "0123456789_.-") == std::string::npos;
}

std::string Sha256Hex(const std::string& data) {
    unsigned char digest[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(data.data()), data.size(), digest);
    std::string out;
    for (const unsigned char byte : digest) {
        out += fmt::format("{:02x}", byte);
    }
    return out;
}

} // namespace

const char* NatHost() {
    return NatAddress;
}

void SyncDeliveryCache(std::uint64_t title_id, const std::filesystem::path& directory) {
    const std::string access = Text(Load(), "access_token");
    auto client = Client();
    if (access.empty() || !client) {
        return;
    }
    const httplib::Headers headers{{"Authorization", "Bearer " + access}};
    const std::string base = fmt::format("/emulator/v1/bcat/{:016x}", title_id);
    const auto answer = client->Get(base, headers);
    if (!answer || answer->status != 200) {
        LOG_WARNING(WebService, "[LinkSol] No delivery data ({})",
                    answer ? std::to_string(answer->status) : httplib::to_string(answer.error()));
        return;
    }
    const auto manifest = nlohmann::json::parse(answer->body, nullptr, false);
    if (!manifest.is_object() || !manifest.contains("directories") ||
        !manifest["directories"].is_array()) {
        LOG_WARNING(WebService, "[LinkSol] Unreadable delivery data list");
        return;
    }
    int downloaded = 0;
    for (const auto& entry : manifest["directories"]) {
        const std::string name = entry.is_object() ? Text(entry, "name") : std::string{};
        if (!SafeName(name) || !entry.contains("files") || !entry["files"].is_array()) {
            continue;
        }
        std::set<std::string> wanted;
        for (const auto& item : entry["files"]) {
            const std::string file = item.is_object() ? Text(item, "name") : std::string{};
            if (!SafeName(file)) {
                continue;
            }
            wanted.insert(file);
            const std::string hash = Text(item, "sha256");
            const auto path = directory / name / file;
            if (!hash.empty() && Sha256Hex(OpenPak::Platform::ReadFile(path)) == hash) {
                continue;
            }
            const auto data = client->Get(fmt::format("{}/{}/{}", base, name, file), headers);
            if (!data || data->status != 200 ||
                (!hash.empty() && Sha256Hex(data->body) != hash)) {
                LOG_WARNING(WebService, "[LinkSol] Could not download {}/{}", name, file);
                continue;
            }
            if (OpenPak::Platform::WriteAtomically(path, data->body)) {
                ++downloaded;
            }
        }
        std::error_code error;
        for (const auto& old : std::filesystem::directory_iterator{directory / name, error}) {
            if (!wanted.contains(old.path().filename().string())) {
                std::filesystem::remove(old.path(), error);
            }
        }
    }
    LOG_INFO(WebService, "[LinkSol] Delivery data ready, {} file(s) downloaded", downloaded);
}

const char* ServerHost() {
    return ServerAddress;
}

const char* ServerCertificate() {
    return PinnedCertificate;
}

std::string IdToken() {
    const std::string token = Text(Load(), "id_token");
    if (token.empty() || std::time(nullptr) >= Expiry(token)) {
        LOG_WARNING(WebService, "[LinkSol] The sign-in has expired: sign in again");
        return {};
    }
    return token;
}

std::uint64_t AccountId() {
    return std::strtoull(Text(Load(), "account_id").c_str(), nullptr, 16);
}

bool SignedIn() {
    return !Text(Load(), "account_id").empty();
}

std::string DisplayName() {
    return Text(Load(), "username");
}

std::string SignIn(std::string_view username, std::string_view password) {
    const auto client = Client();
    if (!client) {
        return "Could not write the server certificate.";
    }

    const httplib::Params login{{"username", std::string{username}},
                                {"password", std::string{password}}};
    const auto answer = client->Post("/login", login);
    if (!answer) {
        LOG_WARNING(WebService, "[LinkSol] sign-in failed ({})", httplib::to_string(answer.error()));
        return "Could not reach LinkSol, or its certificate changed.";
    }
    if (answer->status == 401 || answer->status == 403) {
        return "Wrong username or password.";
    }
    const auto doc = nlohmann::json::parse(answer->body, nullptr, false);
    if (answer->status != 200 || !doc.is_object()) {
        LOG_WARNING(WebService, "[LinkSol] sign-in failed ({})", answer->status);
        return fmt::format("LinkSol did not accept the sign-in ({}).", answer->status);
    }
    const auto user = doc.find("user");
    const std::string id =
        user != doc.end() && user->is_object() ? Text(*user, "id") : std::string{};
    const std::string token = Text(doc, "idToken");
    if (token.empty() || std::strtoull(id.c_str(), nullptr, 16) == 0) {
        return "LinkSol answered without an account.";
    }
    const std::string nickname = Text(*user, "nickname");
    const nlohmann::json session{
        {"account_id", id},
        {"username", nickname.empty() ? std::string{username} : nickname},
        {"id_token", token},
        {"access_token", Text(doc, "accessToken")},
    };
    if (!OpenPak::Platform::WriteAtomically(Directory() / "session.json", session.dump(2))) {
        return "Could not save the session.";
    }
    LOG_INFO(WebService, "[LinkSol] Signed in");
    return {};
}

void SignOut() {
    std::error_code error;
    std::filesystem::remove(Directory() / "session.json", error);
}

} // namespace LinkSol::Account
