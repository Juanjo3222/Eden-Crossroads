// SPDX-FileCopyrightText: 2026 tobagin
// SPDX-FileCopyrightText: 2026 Eden Emulator Project
// SPDX-License-Identifier: AGPL-3.0-only
// Cut down from OpenPak Harbor 7cfd24cf57 (core/openpak/boot_connection.cpp).

#include <mutex>

#include "common/logging.h"
#include "common/scm_rev.h"
#include "common/settings.h"
#include "core/openpak/connection.h"
#include "core/openpak/platform.h"

namespace OpenPak::Connection {
namespace {

constexpr const char* PlatformName = "switch";

std::mutex mutex;
bool connected = false;
std::string console_server;
std::string ca_pem;

bool Selected() {
    return Settings::values.online_network.GetValue() == Settings::OnlineNetwork::OpenPak;
}

std::string Server() {
    std::scoped_lock lock{mutex};
    return connected ? console_server : std::string{};
}

} // namespace

bool Run(const std::filesystem::path& user_dir) {
    std::scoped_lock lock{mutex};
    if (connected) {
        return true;
    }
    try {
        Platform::SetDirectories(user_dir / "openpak", user_dir / "cache" / "openpak");
        Platform::SetClient("eden-crossroads", Common::g_build_version);
        NetworkProfile::SetSite(NetworkProfile::DefaultSite);

        const auto fetched = NetworkProfile::Fetch(PlatformName);
        const std::string pem = Platform::ReadFile(Platform::CaPath());
        // The CA is only trusted as the exact bytes the profile pins.
        if (fetched.source == NetworkProfile::Source::BuiltIn ||
            fetched.profile.ca_sha256.empty() || fetched.profile.server_address.empty() ||
            !NetworkProfile::CaMatchesPin(pem, fetched.profile.ca_sha256)) {
            LOG_WARNING(WebService, "[OpenPak] Not connected: {}",
                        fetched.error.empty() ? "no usable profile and CA" : fetched.error);
            return false;
        }
        console_server = fetched.profile.server_address;
        ca_pem = pem;
        connected = true;
        LOG_INFO(WebService, "[OpenPak] Connected: profile {} v{}, console server {}",
                 NetworkProfile::SourceName(fetched.source), fetched.profile.version,
                 console_server);
    } catch (const std::exception& error) {
        LOG_ERROR(WebService, "[OpenPak] Connection failed: {}", error.what());
    }
    return connected;
}

bool Enabled() {
    if (!Selected()) {
        return false;
    }
    std::scoped_lock lock{mutex};
    return connected;
}

NetworkProfile::GuestName Resolve(std::string_view host) {
    return NetworkProfile::ClassifyGuestName(std::string{host}, PlatformName, Server());
}

bool IsRedirected(std::string_view host) {
    return Enabled() &&
           Resolve(host).kind == NetworkProfile::GuestNameKind::Redirect;
}

std::string ConsoleServer() {
    return Server();
}

const std::string& CaPem() {
    // Written once by Run(), before the guest can ask.
    return ca_pem;
}

} // namespace OpenPak::Connection
