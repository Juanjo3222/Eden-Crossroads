// SPDX-FileCopyrightText: Copyright 2026 Eden Emulator Project
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QObject>

class QWidget;

// New-release notice: checks the Eden Crossroads releases on GitHub and offers to open the
// download page. It never downloads or replaces anything by itself.
class OnlineUpdater : public QObject {
    Q_OBJECT

public:
    explicit OnlineUpdater(QWidget* parent);

    // Startup check: silent unless a newer release exists (and wasn't skipped).
    void CheckInBackground();
    // Menu check: always reports the result.
    void CheckInteractive();

private:
    void Check(bool interactive);
    void Offer(const QString& tag, const QString& url, const QString& notes);

    QWidget* parent_widget;
    bool busy = false;
};
