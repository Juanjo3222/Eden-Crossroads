// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later
// Written against the account API documented by Rustendo (RustendoNetwork/Backend, AGPL-3.0).

#pragma once

#include <cstdint>
#include <functional>
#include <stop_token>
#include <string>

namespace Rustendo::Account {

/// Whether a sign-in is kept on this computer.
bool SignedIn();

/// The account's username; empty when signed out. Does not block.
std::string DisplayName();

/// Signs in through the browser (OAuth 2.0 with PKCE, loopback redirect). `open_browser` is called
/// on this thread with the page to open. Blocks until the browser answers, `stop` is requested or
/// five minutes pass. Returns an empty string, or a message to show.
std::string SignIn(const std::function<void(const std::string&)>& open_browser,
                   std::stop_token stop);

/// Forgets the sign-in here and asks Rustendo to revoke it. Blocking.
void SignOut();

/// Where Rustendo's game servers are, and the CA a game trusts there.
struct NetworkConfig {
    std::string server_host; ///< IPv4 of the servers
    std::string nat_host;    ///< IPv4 of the second NAT check
    std::string ca_pem;
};

/// Asks Rustendo for its network settings and keeps a copy for when it cannot be reached.
/// Empty fields when signed out and nothing was kept. Blocking.
NetworkConfig FetchNetworkConfig();

/// A game id_token for the signed-in account; empty on failure. Cached until shortly before it
/// expires. Blocking.
std::string IdToken();

/// The account id inside the last id_token (its `sub`); 0 before one was fetched.
std::uint64_t AccountId();

} // namespace Rustendo::Account
