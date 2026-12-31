// SPDX-FileCopyrightText: 2026 tobagin
// SPDX-FileCopyrightText: Copyright 2026 OpenPak
// SPDX-FileCopyrightText: 2026 Eden Emulator Project
// SPDX-License-Identifier: AGPL-3.0-only
// Cut down from OpenPak Harbor 7cfd24cf57 (core/openpak/account.cpp and session.cpp): sign-in
// and the game's token. No registration, friends, presence or invitations.

#pragma once

#include <string>
#include <string_view>

#include "common/common_types.h"

namespace OpenPak::Account {

/// Whether a sign-in is kept on this computer.
bool SignedIn();

/// Signs in with an OpenPak account and links this install to it. Returns an empty string, or a
/// message to show. Blocking. The password is used once and never stored or logged.
std::string SignIn(std::string_view email, std::string_view password);

/// Forgets the sign-in here and ends the website session.
void SignOut();

/// The id_token a title asks acc for; empty when signed out or the server does not answer.
/// Blocking.
std::string IdToken(u64 program_id, const std::string& version);

/// The network service account id that goes with the token; 0 when signed out.
u64 AccountId();

} // namespace OpenPak::Account
