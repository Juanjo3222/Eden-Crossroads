// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <array>
#include <charconv>
#include <optional>
#include <string_view>

// Version of the Eden Crossroads builds, used by the new-release notice on every platform.
// Releases are tagged "vX.Y.Z-rN": bump Tag in the commit that gets released.
namespace PanDont {

inline constexpr const char* Tag = "v1.4.8-r4";
inline constexpr const char* Repo = "Juanjo3222/Eden-Crossroads";
inline constexpr const char* RepoOwner = "Juanjo3222";
inline constexpr const char* RepoName = "Eden-Crossroads";

// "v1.4.8-r2" -> {1, 4, 8, 2}; nullopt for any other shape.
inline std::optional<std::array<int, 4>> ParseTag(std::string_view tag) {
    if (tag.empty() || tag.front() != 'v') {
        return std::nullopt;
    }
    tag.remove_prefix(1);
    constexpr std::array<std::string_view, 4> separators{".", ".", "-r", ""};
    std::array<int, 4> parts{};
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const auto [end, error] = std::from_chars(tag.data(), tag.data() + tag.size(), parts[i]);
        if (error != std::errc{} || parts[i] < 0) {
            return std::nullopt;
        }
        tag.remove_prefix(static_cast<std::size_t>(end - tag.data()));
        if (!tag.starts_with(separators[i])) {
            return std::nullopt;
        }
        tag.remove_prefix(separators[i].size());
    }
    return tag.empty() ? std::optional{parts} : std::nullopt;
}

inline bool IsNewer(std::string_view candidate, std::string_view current = Tag) {
    const auto a = ParseTag(candidate);
    const auto b = ParseTag(current);
    return a && b && *a > *b;
}

} // namespace PanDont
