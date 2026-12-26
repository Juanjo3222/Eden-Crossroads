// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "common/fs/path_util.h"
#include "common/logging.h"

namespace WebService {

// Android has no single CA bundle file, only a directory of certificates whose names OpenSSL 3
// does not look up. Join them into one file, once per run. Empty on failure.
inline const std::string& AndroidCaBundle() {
    static const std::string bundle = [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path source{"/apex/com.android.conscrypt/cacerts"};
        if (!fs::is_directory(source, ec)) {
            source = "/system/etc/security/cacerts";
        }
        std::string pem;
        std::size_t count = 0;
        for (fs::directory_iterator it{source, ec}, end; !ec && it != end; it.increment(ec)) {
            std::ifstream certificate{it->path(), std::ios::binary};
            pem.append(std::istreambuf_iterator<char>{certificate}, {});
            pem += '\n';
            ++count;
        }
        const auto directory = Common::FS::GetEdenPath(Common::FS::EdenPath::CacheDir);
        std::error_code create_error;
        fs::create_directories(directory, create_error); // may not exist yet
        const auto path = directory / "ca-bundle.pem";
        std::ofstream out{path, std::ios::binary | std::ios::trunc};
        out << pem;
        out.close();
        if (count == 0 || !out) {
            LOG_ERROR(WebService, "CA bundle: {} certificates from {}, write to {} failed", count,
                      source.string(), path.string());
            return std::string{};
        }
        return path.string();
    }();
    return bundle;
}

} // namespace WebService
