// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <optional>
#include <string>
#include <string_view>

/// Sends a game to Rustendo's or LinkSol's servers: the names they redirect and the certificate
/// trusted there.
namespace Community::Connection {

/// Whether Rustendo or LinkSol is the selected network.
bool Selected();

/// Loads the selected network's settings. Blocking; call before the guest runs.
bool Run();

/// Whether `host` is a Nintendo name, which must never reach the real service while one of these
/// networks is selected.
bool IsNintendoName(std::string_view host);

/// Where to send `host`: empty for names that are not Nintendo's, or before Run() succeeded.
std::optional<std::string> Redirect(std::string_view host);

/// The certificate to trust for redirected names, as loaded by Run(); empty before.
const std::string& CaPem();

} // namespace Community::Connection
