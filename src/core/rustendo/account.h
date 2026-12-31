// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later
// Written against the account API documented by Rustendo (RustendoNetwork/Backend, AGPL-3.0).

#pragma once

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

} // namespace Rustendo::Account
