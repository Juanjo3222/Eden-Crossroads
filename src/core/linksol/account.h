// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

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

} // namespace LinkSol::Account
