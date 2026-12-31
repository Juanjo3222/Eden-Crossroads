// SPDX-FileCopyrightText: 2026 tobagin
// SPDX-FileCopyrightText: 2026 Eden Emulator Project
// SPDX-License-Identifier: AGPL-3.0-only
// Cut down from OpenPak Harbor 7cfd24cf57 (core/openpak/boot_connection.h): only the network
// profile and the pinned CA. No ceiling UI, session, heartbeat or push.

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "core/openpak/network_profile.h"

namespace OpenPak::Connection {

/// Fetches (or loads) the profile and its CA. Blocking, a few seconds at most; call before the
/// guest runs. Once it has succeeded later calls do nothing. Never throws.
bool Run(const std::filesystem::path& user_dir);

/// Whether OpenPak is selected and Run() succeeded.
bool Enabled();

/// How the guest's resolver answers `host`. Blocked names must not reach the real service; that
/// is also the answer for them while the profile could not be loaded.
NetworkProfile::GuestName Resolve(std::string_view host);

/// Whether `host` is one OpenPak answers, so its certificate is checked against the pinned CA.
bool IsRedirected(std::string_view host);

/// The console server's address; empty until Run() succeeds.
std::string ConsoleServer();

/// The pinned CA as loaded by Run(); empty before.
const std::string& CaPem();

} // namespace OpenPak::Connection
