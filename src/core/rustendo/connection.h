// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <optional>
#include <string>
#include <string_view>

/// Sends a game to Rustendo's servers: the names it redirects and the CA it trusts there.
namespace Rustendo::Connection {

/// Loads Rustendo's network settings. Blocking; call before the guest runs.
bool Run();

/// Whether `host` is a Nintendo name, which must never reach the real service while Rustendo is
/// selected.
bool IsNintendoName(std::string_view host);

/// Where to send `host`: empty for names that are not Nintendo's, or before Run() succeeded.
std::optional<std::string> Redirect(std::string_view host);

/// Rustendo's CA as loaded by Run(); empty before.
const std::string& CaPem();

} // namespace Rustendo::Connection
