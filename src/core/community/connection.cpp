// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include <algorithm>
#include <array>
#include <mutex>

#include "common/logging.h"
#include "common/settings.h"
#include "core/community/connection.h"
#include "core/linksol/account.h"
#include "core/rustendo/account.h"

namespace Community::Connection {
namespace {

std::mutex mutex;
Rustendo::Account::NetworkConfig config;

} // namespace

bool Selected() {
    const auto network = Settings::values.online_network.GetValue();
    return network == Settings::OnlineNetwork::Rustendo ||
           network == Settings::OnlineNetwork::LinkSol;
}

bool Run() {
    Rustendo::Account::NetworkConfig fetched;
    if (Settings::values.online_network.GetValue() == Settings::OnlineNetwork::LinkSol) {
        // No published settings: the addresses are built in.
        fetched = {LinkSol::Account::ServerHost(), LinkSol::Account::NatHost(),
                   LinkSol::Account::ServerCertificate()};
    } else {
        fetched = Rustendo::Account::FetchNetworkConfig();
    }
    std::scoped_lock lock{mutex};
    if (fetched.server_host.empty() || fetched.ca_pem.empty()) {
        LOG_WARNING(WebService, "[Online] Not connected: sign in first, or the network cannot be reached");
        return false;
    }
    config = std::move(fetched);
    LOG_INFO(WebService, "[Online] Connected: server {}", config.server_host);
    return true;
}

bool IsNintendoName(std::string_view host) {
    constexpr std::array<std::string_view, 5> suffixes{
        ".nintendo.net", ".nintendo.com", ".nintendo.co.jp", ".nintendowifi.net",
        ".nintendo-europe.com"};
    return std::ranges::any_of(suffixes,
                               [host](std::string_view suffix) { return host.ends_with(suffix); });
}

std::optional<std::string> Redirect(std::string_view host) {
    std::scoped_lock lock{mutex};
    if (config.server_host.empty() || !IsNintendoName(host)) {
        return std::nullopt;
    }
    // Pia compares the answers of two NAT check servers, so the second needs its own address.
    if (host.starts_with("nncs2-") && !config.nat_host.empty()) {
        return config.nat_host;
    }
    return config.server_host;
}

const std::string& CaPem() {
    // Written by Run(), before the guest can ask.
    return config.ca_pem;
}

} // namespace Community::Connection
