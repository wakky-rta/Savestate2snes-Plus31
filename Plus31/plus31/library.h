// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 fork, added 2026-12-28. No warranty.
#pragma once
#include "handlestuff.h"
#include "bridge.h"

// Keep the upstream game/category tree, .svt storage, ordering and view.
// This class handles PC records only. The bridge owns all device operations.
class PracticeLibrary final : public HandleStuff {
    QString id, category;
    bool committed = false;
    QByteArray loaded;
    bool saveState(bool trigger) override;
    void loadState(QByteArray data) override { loaded = data; }
    bool saveState(QString) override { return false; }
    bool loadState(QString) override { return false; }
    bool hasPostSaveScreenshot() override { return false; }
    bool doScreenshot() override { return false; }
    bool needByteData() override { return true; }
public:
    PracticeLibrary();
    static bool valid(const QString &name);
    bool select(const QString &root, const QString &game, const QString &group);
    // After loadGames() / loadCategories(), use the selected tree node.
    bool choose(const QString &root,const QString &folder,const QString &game,const QString &path);
    QStringList names() { return loadSaveStates(category); }
    QString directory() const { return category; }
    QString store(const QString &name, const Plus31::Result &result);
    QString retrieve(const QString &name, QByteArray &bytes);
    QString renamePair(int row,const QString &name);

    QByteArray getScreenshotData() override { return {}; }
    bool hasShortcutsEdit() override { return false; }
    bool hasScreenshots() override { return false; }
    void setShortcutSave(quint16) override {}
    void setShortcutLoad(quint16) override {}
    quint16 shortcutSave() override { return 0; }
    quint16 shortcutLoad() override { return 0; }
    bool hasMemoryWatch() override { return false; }
    void startMemoryWatch() override {}
    void stopMemoryWatch() override {}
    void controllerLoadState() override {}
    void controllerSaveState() override {}
};
