// SPDX-FileCopyrightText: Copyright 2026 eden-nx-linux
// SPDX-License-Identifier: GPL-3.0-or-later

// Port of MainWindow::OnlinePrepareOnlinePatches and OnlineByamlDownload.

#include <array>
#include <exception>
#include <filesystem>
#include <fstream>

#include <fmt/format.h>

#include "common/fs/path_util.h"
#include "common/hex_util.h"
#include "common/logging.h"
#include "common/settings.h"
#include "core/core.h"
#include "core/loader/loader.h"
#include "jni/online_boot.h"
#include "web_service/npln_patch_catalog.h"
#include "web_service/online_api.h"
#include "yuzu/online/online_bcat_titles.h"
#include "yuzu/online/online_package_bcat.h"
#include "yuzu/online/online_splatoon3_bcat.h"

namespace {

void RefreshBcat(u64 title_id) {
    using namespace Online::BcatTitles;
    using WebService::OnlineApi::BcatSeedStatus;

    const auto title = fmt::format("{:016X}", title_id);
    const auto cache = Common::FS::GetEdenPath(Common::FS::EdenPath::NANDDir) /
                       fmt::format("system/save/bcat/{}", title);
    Online::PackageBcat::RecoverInterrupted(cache);

    std::string active_hash;
    std::getline(std::ifstream{cache / Online::PackageBcat::HashFileName}, active_hash);
    std::error_code ec;
    if (!active_hash.empty() && !std::filesystem::is_directory(cache, ec)) {
        active_hash.clear();
    }

    const auto seed = WebService::OnlineApi::DownloadBcatSeed(title_id, active_hash);
    if (!seed || seed->status == BcatSeedStatus::NotPublished ||
        seed->status == BcatSeedStatus::Current) {
        return;
    }
    try {
        if (title_id == Online::Splatoon3Bcat::TitleId) {
            if (!Online::Splatoon3Bcat::Install(seed->bytes, cache)) {
                return;
            }
        } else {
            const std::string_view required_file =
                IsSplatoon2(title_id) ? "vsdata/VSSetting_0.byaml" : "";
            Online::PackageBcat::Install(seed->bytes, cache, seed->sha256, required_file);
        }
        LOG_INFO(Frontend, "Online BCAT: installed for {}", title);
    } catch (const std::exception& error) {
        LOG_ERROR(Frontend, "Online BCAT: kept the previous cache for {}: {}", title, error.what());
    }
}

void PreparePatches(Core::System& system, Loader::AppLoader& loader, u64 title_id) {
    namespace Catalog = WebService::NplnPatchCatalog;
    Catalog::RefreshTitleIndexForGame();
    if (!Catalog::IsCompatibleTitle(title_id) && !Catalog::RequiresVersionPolicy(title_id)) {
        return;
    }
    std::array<u8, 0x20> build_id{};
    if (loader.ReadMainBuildId(system, build_id) != Loader::ResultStatus::Success) {
        LOG_WARNING(Frontend, "[Online] Could not identify main build for online patch");
        Catalog::PrepareForGame(title_id, {});
        return;
    }
    Catalog::PrepareForGame(title_id, Common::HexToString(build_id));
}

} // Anonymous namespace

void OnlineBeforeBoot(Core::System& system, const std::string& path, std::size_t program_index) {
    WebService::NplnPatchCatalog::EndGame();
    if (!Settings::values.enable_online.GetValue()) {
        return;
    }
    try {
        const auto file = Core::GetGameFileFromPath(system.GetFilesystem(), path);
        auto loader = Loader::GetLoader(system, file, 0, program_index);
        u64 title_id = 0;
        if (!loader || loader->ReadProgramId(title_id) != Loader::ResultStatus::Success ||
            title_id == 0) {
            return;
        }
        PreparePatches(system, *loader, title_id);
        RefreshBcat(title_id);
    } catch (const std::exception& error) {
        // Never keep a game from starting because the online side failed.
        LOG_ERROR(Frontend, "[Online] Could not prepare the game: {}", error.what());
    }
}

void OnlineAfterShutdown() {
    WebService::NplnPatchCatalog::EndGame();
}
