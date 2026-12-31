// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace LinkSol::Account {

/// Whether a sign-in is kept on this computer.
bool SignedIn();

/// The account's name; empty when signed out. Does not block.
std::string DisplayName();

/// Signs in with a LinkSol login. Returns an empty string, or a message to show. Blocking. The
/// password is sent once over the pinned connection and never stored or logged.
std::string SignIn(std::string_view username, std::string_view password);

/// Forgets the sign-in on this computer.
void SignOut();

/// LinkSol's server, and the one certificate accepted from it.
const char* ServerHost();
const char* ServerCertificate();

/// The address of LinkSol's second NAT check server.
const char* NatHost();

/// Downloads a game's delivery cache (stage schedules and the like) into `directory`, as
/// `directory/<name>/<file>`. Blocking. Keeps what is there if LinkSol cannot be reached.
void SyncDeliveryCache(std::uint64_t title_id, const std::filesystem::path& directory);

/// The id_token from the sign-in; empty once it has expired, as only a new sign-in renews it.
std::string IdToken();

/// The signed-in account's id; 0 when signed out.
std::uint64_t AccountId();

} // namespace LinkSol::Account
