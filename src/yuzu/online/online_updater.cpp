// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#include "yuzu/online/online_updater.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>

#include <QDesktopServices>
#include <QFutureWatcher>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <QtConcurrent/QtConcurrent>

#include "common/fs/path_util.h"
#include "common/logging.h"
#include "common/pandont_version.h"
#include "web_service/github_releases.h"

namespace {

namespace fs = std::filesystem;

fs::path SkipFile() {
    return Common::FS::GetEdenPath(Common::FS::EdenPath::ConfigDir) / "nx_update_skip.txt";
}

std::string ReadSkippedTag() {
    std::ifstream in{SkipFile()};
    std::string tag;
    std::getline(in, tag);
    return tag;
}

void WriteSkippedTag(const std::string& tag) {
    std::ofstream out{SkipFile(), std::ios::trunc};
    out << tag;
}

} // namespace

OnlineUpdater::OnlineUpdater(QWidget* parent) : QObject(parent), parent_widget(parent) {}

void OnlineUpdater::CheckInBackground() {
#ifdef ENABLE_WEB_SERVICE
    // Give the window and the game list time to settle first.
    QTimer::singleShot(std::chrono::seconds(5), this, [this] { Check(false); });
#endif
}

void OnlineUpdater::CheckInteractive() {
#ifdef ENABLE_WEB_SERVICE
    Check(true);
#else
    QMessageBox::information(parent_widget, tr("Updates"),
                             tr("This build has no network support."));
#endif
}

void OnlineUpdater::Check(bool interactive) {
#ifdef ENABLE_WEB_SERVICE
    if (busy) {
        return;
    }
    busy = true;
    using Result = std::pair<std::optional<WebService::GitHubReleases::Release>, std::string>;
    auto* watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, interactive] {
        watcher->deleteLater();
        busy = false;
        const auto [release, error] = watcher->result();
        if (!release) {
            LOG_WARNING(Frontend, "[Online] Update check failed: {}", error);
            if (interactive) {
                QMessageBox::warning(parent_widget, tr("Updates"),
                                     tr("Could not check for updates:\n%1")
                                         .arg(QString::fromStdString(error)));
            }
            return;
        }
        if (!PanDont::IsNewer(release->tag)) {
            if (interactive) {
                QMessageBox::information(parent_widget, tr("Updates"),
                                         tr("You are on the latest version (%1).")
                                             .arg(QString::fromLatin1(PanDont::Tag)));
            }
            return;
        }
        if (!interactive && release->tag == ReadSkippedTag()) {
            return;
        }
        Offer(QString::fromStdString(release->tag), QString::fromStdString(release->html_url),
              QString::fromStdString(release->body));
    });
    watcher->setFuture(QtConcurrent::run([]() -> Result {
        std::string error;
        auto release = WebService::GitHubReleases::GetLatest(PanDont::RepoOwner,
                                                             PanDont::RepoName, &error);
        return {std::move(release), std::move(error)};
    }));
#else
    (void)interactive;
#endif
}

void OnlineUpdater::Offer(const QString& tag, const QString& url, const QString& notes) {
    QMessageBox box(QMessageBox::Information, tr("Update available"),
                    tr("Version %1 is available (you have %2).")
                        .arg(tag, QString::fromLatin1(PanDont::Tag)),
                    QMessageBox::NoButton, parent_widget);
    if (!notes.trimmed().isEmpty()) {
        box.setDetailedText(notes);
    }
    QPushButton* open = box.addButton(tr("Open download page"), QMessageBox::AcceptRole);
    box.addButton(tr("Later"), QMessageBox::RejectRole);
    QPushButton* skip = box.addButton(tr("Skip this version"), QMessageBox::DestructiveRole);
    box.setDefaultButton(open);
    box.exec();

    if (box.clickedButton() == skip) {
        WriteSkippedTag(tag.toStdString());
    } else if (box.clickedButton() == open) {
        QDesktopServices::openUrl(QUrl(url));
    }
}
