// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30. PC-only preferences, shared by all games.
#pragma once
#include <QSettings>

class QWidget;

namespace Plus31 {
struct Preferences {
    enum class Load { First, Always, Never };
    bool confirmSave=true;
    Load load=Load::First;
    bool rememberDirect=false;
    bool direct=false;

    bool askLoad(bool alreadyConfirmed) const {
        return load==Load::Always || (load==Load::First && !alreadyConfirmed);
    }

    static Preferences read(QSettings &ini);
    bool store(QSettings &ini) const;
    bool storeDirect(QSettings &ini,bool enabled);
    bool edit(QWidget *parent,QSettings &ini,bool currentDirect);
};
} // namespace Plus31
