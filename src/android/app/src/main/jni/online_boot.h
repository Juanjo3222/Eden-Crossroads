// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <string>

namespace Core {
class System;
}

// What the desktop frontend does around a game when online is enabled: online patches (NPLN)
// and the game's delivery data (BCAT). Both block on the network; call off the UI thread.
void OnlineBeforeBoot(Core::System& system, const std::string& path, std::size_t program_index);
void OnlineAfterShutdown();
