/*
    This file is part of the SaveState2snes software
    Copyright (C) 2017  Sylvain "Skarsnik" Colinet <scolinet@gmail.com>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.
    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.
    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Modified 2026-12-30. Add Plus31.ini confirmation preferences.
// Modified 2026-12-28. Original Qt window with the Plus31 communication backend.
#pragma once
#include <QMainWindow>
#include <QStandardItemModel>
#include <QSettings>
#include <QThread>
#include <atomic>
#include "plus31/library.h"
#include "plus31/preferences.h"

namespace Ui { class Savestate2snesw; }
class QCheckBox;
class QComboBox;
class QLabel;
class Savestate2snesw;
#ifdef PLUS31_GUI_TEST
int testGui(Savestate2snesw &,int);
#endif

class Savestate2snesw : public QMainWindow
{
    Q_OBJECT
public:
    explicit Savestate2snesw(const QString &base, QWidget *parent=nullptr);
    ~Savestate2snesw() override;
private slots:
    void categoryListShowContextMenu(QPoint point);
    void on_actionRemoveCategory_triggered();
    void on_actionAddCategory_triggered();
    void on_actionAddSubCategory_triggered();
    void on_newGamePushButton_clicked();
    void on_addSaveStatePushButton_clicked();
    void saveStateItemChanged(QStandardItem* item);
    void on_upSavePushButton_clicked();
    void on_downSavePushButton_clicked();
    void on_loadStatePushButton_clicked();
    void on_deleteSavePushButton_clicked();
    void on_renameSavePushButton_clicked();
    void on_savestateListView_doubleClicked(const QModelIndex &index);
    void on_saveSaveStatePushButton_clicked();
    void on_pathPushButton_clicked();
    void on_editShortcutButton_clicked();
    void on_actionReload_last_savestate_triggered();
    void on_actionMake_a_savestate_triggered();
    void on_actionSave_a_savestate_triggered();
    void on_actionCategorySetIcon_triggered();
private:
    Ui::Savestate2snesw *ui;
    QCheckBox *directMode;
    QLabel *modeHint;
    QComboBox *savePad, *slotPad;
    QStandardItemModel *saveStateModel, *repStateModel;
    PracticeLibrary library;
    QSettings settings;
    Plus31::Preferences preferences;
    QString gamesFolder, folder, group, bound, confirmed, directConfirmed, log, pendingName;
    Plus31::Result connected;
    QPersistentModelIndex indexCatUnderMenu;
    QString uncertainId;
    quint32 uncertainSeq=0;
    bool busy=false, waiting=false;
    std::atomic_bool cancel{false};
    QThread *worker=nullptr;
    void updateActions();
    void showMode();
    void message(QString text, bool error=false);
    void diagnostic();
    void reset();
    void scan();
    void begin(Plus31::Action action);
    void finished(Plus31::Action action,bool direct,const Plus31::Result &result);
    void loadGames(const QString &preferred={});
    void selectGame(int index);
    void loadCategory(QStandardItem *cat);
    void addCategory(bool child);
    void setStateTitle(QStandardItem *cat);
    void refresh(int selected=-1);
    void setRoot(const QString &directory);
    bool matchesGame() const;
    QString idOf(const QString &name) const;
    QString recycle();
    bool activeCategory();
    void closeEvent(QCloseEvent *event) override;
#ifdef PLUS31_GUI_TEST
    friend int testGui(Savestate2snesw &,int);
#endif
};
