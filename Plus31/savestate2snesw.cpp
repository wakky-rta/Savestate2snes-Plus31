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

// Modified 2026-12-30. Configurable save/load confirmation and direct mode restore.
// Modified 2026-12-28. SD2SNES+ 3.1 USB mode for the original v0.9.1 form.
#include "savestate2snesw.h"
#include "ui_savestate2snesw.h"
#include <QCheckBox>
#include <QComboBox>
#include <QStandardPaths>
#include <QClipboard>
#include <QCloseEvent>
#include <QDateTime>
#include <QFileDialog>
#include <QInputDialog>
#include <QLoggingCategory>
#include <QMessageBox>
#include <QMenu>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QShortcut>
#include <QTextCursor>
#include <QTimer>
#include <QUuid>
#include <memory>

using namespace Plus31;
Q_LOGGING_CATEGORY(log_MainUI, "MainUI")
#define sDebug() qCDebug(log_MainUI)
namespace {
const QRegularExpression gameKey("^[0-9a-f]{64}$");
QString categoryKey(const QString &dir,const QString &folder) {
    return "category/"+sha((dir+"/"+folder).toUtf8());
}
QString actionName(Action a) {
    switch(a) {
        case Action::Scan: return "接続確認";
        case Action::Make: return "Make savestate / F9";
        case Action::Push: return "Load savestate / F5";
        case Action::Pull: return "Save savestate / F7";
        case Action::PullSD: return "Save from SD";
    }
    return {};
}
}

Savestate2snesw::Savestate2snesw(const QString &base,QWidget *parent) :
    QMainWindow(parent), ui(new Ui::Savestate2snesw),
    settings(base+"/Plus31.ini",QSettings::IniFormat)
{
    ui->setupUi(this);
    setWindowTitle(qApp->applicationName()+" - "+qApp->applicationVersion()+"  [Unofficial / USB2Snes]");
    if (settings.contains("windowGeometry")) restoreGeometry(settings.value("windowGeometry").toByteArray());
    ui->pathPushButton->setIcon(style()->standardPixmap(QStyle::SP_DialogOpenButton));
    ui->newGamePushButton->setIcon(style()->standardPixmap(QStyle::SP_FileIcon));
    ui->upSavePushButton->setIcon(style()->standardPixmap(QStyle::SP_ArrowUp));
    ui->downSavePushButton->setIcon(style()->standardPixmap(QStyle::SP_ArrowDown));
    ui->deleteSavePushButton->setIcon(style()->standardPixmap(QStyle::SP_TrashIcon));
    // Read original application preferences only on first use. All writes go to Plus31.ini.
    QString chosen=settings.value("lastSaveStateDir").toString();
#ifndef PLUS31_GUI_TEST
    if(chosen.isEmpty()) {
        QSettings legacy("skarsnik.nyo.fr","SaveState2SNES");
        const auto path=QDir::fromNativeSeparators(legacy.value("lastSaveStateDir").toString());
        if(!path.isEmpty() && QDir::isAbsolutePath(path) && QDir(path).exists() &&
           !QDir(path).isRoot() && !QFileInfo(path).isSymLink()) {
            chosen=path;
            settings.setValue("lastGameLoaded",legacy.value("lastGameLoaded").toString());
            settings.setValue("legacyCategory",QDir::fromNativeSeparators(legacy.value("lastCategoryLoaded").toString()));
        } else if(QFileInfo(base+"/States").isDir() && !QFileInfo(base+"/States").isSymLink()) {
            chosen=base+"/States";
        }
    }
#endif
    if(chosen.isEmpty() || !QDir::isAbsolutePath(chosen) || QDir(chosen).isRoot() || QFileInfo(chosen).isSymLink()) {
        const auto docs=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
        chosen=(docs.isEmpty()?base:docs)+"/Savestates";
    }
    gamesFolder=QDir::cleanPath(QDir::fromNativeSeparators(chosen));
    ui->pathLineEdit->setText(QDir::toNativeSeparators(gamesFolder));
    ui->pathLineEdit->setToolTip(ui->pathLineEdit->text());
    ui->pathPushButton->setToolTip("ゲーム別フォルダーをまとめて置いている親フォルダーを選びます。");
    ui->categoryTreeView->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->savestateListView->setContextMenuPolicy(Qt::CustomContextMenu);
    saveStateModel = new QStandardItemModel(this);
    repStateModel = new QStandardItemModel(this);
    ui->savestateListView->setModel(saveStateModel);
    ui->savestateListView->setHandleStuff(&library);
    ui->categoryTreeView->setModel(repStateModel);
    ui->label->setText(tr("Categories  (right-click for options)"));
    ui->savestateTitleLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    ui->savestateTitleLabel->setTextFormat(Qt::PlainText);
    ui->gameComboBox->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ui->gameComboBox->setMinimumContentsLength(8);
    ui->editShortcutButton->setText("Shortcuts");
    ui->editShortcutButton->setToolTip("実機側の設定を表示します。変更する場合は実機で操作してください。");
    ui->newGamePushButton->setToolTip("指定した保存先に、入力した名前のゲームフォルダーを作成します。");
    // Restore only if the user explicitly opted in to remembering this mode.
    preferences=Preferences::read(settings);
    auto modeLine=new QHBoxLayout;
    directMode=new QCheckBox("Windows から直接操作",this);
    directMode->setObjectName("directMode");
    directMode->setChecked(preferences.direct);
    directMode->setToolTip("通常コアのオフライン練習専用です。実機で「2Pでも操作」を ON にしてください。\n"
                           "4番を自動選択し、終了時に元の番号に戻します。実パッド側の設定は変更しません。");
    modeHint=new QLabel(this);
    modeHint->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    modeHint->setMinimumWidth(modeHint->fontMetrics().horizontalAdvance("F9 で SD 4番を上書き")+8);
    modeHint->setTextFormat(Qt::PlainText);
    modeLine->addWidget(directMode);
    modeLine->addWidget(modeHint,1);
    ui->verticalLayout_4->insertLayout(1,modeLine);
    auto sourceLine=new QHBoxLayout;
    auto addPad=[&](const QString &label,const QString &id) {
        auto box=new QComboBox(this);
        box->setObjectName(id);
        box->addItem("2P",2);
        box->addItem("1P",1);
        box->setCurrentIndex(settings.value(id,2).toInt()==1?1:0);
        box->setAccessibleName(label);
        box->setToolTip("Windows からの操作に使う入力元です。標準は 2P です。\n"
                        "1P は実験機能です。実機がパッドを読み直す場合は操作が届かないことがあります。");
        sourceLine->addWidget(new QLabel(label,this));
        sourceLine->addWidget(box,1);
        connect(box,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this,box,id]{
            settings.setValue(id,box->currentData().toInt());
            directConfirmed.clear();
            showMode();
            updateActions();
        });
        return box;
    };
    savePad=addPad("保存・ロード","savePad");
    sourceLine->addSpacing(10);
    slotPad=addPad("番号変更・復帰","slotPad");
    ui->verticalLayout_4->insertLayout(2,sourceLine);
    connect(directMode,&QCheckBox::toggled,this,[this](bool enabled){
        confirmed.clear();
        directConfirmed.clear();
        updateActions();
        showMode();
        if(!preferences.storeDirect(settings,enabled))
            message("直接操作の状態を Plus31.ini に保存できません。次回起動時に設定を確認してください。",true);
    });
    for(auto button : {ui->loadStatePushButton,ui->addSaveStatePushButton,ui->saveSaveStatePushButton})
        button->setAutoRepeat(false);
    ui->saveSaveStatePushButton->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->saveSaveStatePushButton,&QWidget::customContextMenuRequested,this,[this](QPoint pt){
        QMenu menu(this);
        auto card=menu.addAction("Save from SD  /  SD の4番を取り込む（4番選択時のみ）");
        if(menu.exec(ui->saveSaveStatePushButton->mapToGlobal(pt))==card) begin(Action::PullSD);
    });
    connect(ui->gameComboBox,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&Savestate2snesw::selectGame);
    connect(ui->categoryTreeView,&QWidget::customContextMenuRequested,this,&Savestate2snesw::categoryListShowContextMenu);
    connect(saveStateModel,&QStandardItemModel::itemChanged,this,&Savestate2snesw::saveStateItemChanged);
    connect(ui->categoryTreeView->selectionModel(),&QItemSelectionModel::currentChanged,this,[this](const QModelIndex &i){
        if(!busy && i.isValid()) loadCategory(repStateModel->itemFromIndex(i));
    });
    connect(ui->savestateListView->selectionModel(),&QItemSelectionModel::currentChanged,this,[this](const QModelIndex &idx){
        updateActions();
        if(idx.isValid() && !busy && !(idx.flags()&Qt::ItemIsEditable))
            message(".svt 単体を表示中です。実機への転送には Plus31 の .svt.json が必要です。");
    });
    connect(ui->savestateListView,&QWidget::customContextMenuRequested,this,[this](QPoint pt){
        auto list=ui->savestateListView;
        auto index=list->indexAt(pt);
        if(!index.isValid() || busy) return;
        list->setCurrentIndex(index);
        QMenu menu(this);
        menu.addAction(ui->actionRemoveSavestate);
        menu.exec(list->viewport()->mapToGlobal(pt));
    });
    connect(ui->actionRemoveSavestate,&QAction::triggered,this,&Savestate2snesw::on_deleteSavePushButton_clicked);
    for(auto action : {ui->actionReload_last_savestate,ui->actionMake_a_savestate,ui->actionSave_a_savestate}) {
        action->setAutoRepeat(false);
        addAction(action);
    }
    auto esc=new QShortcut(QKeySequence(Qt::Key_Escape),this);
    connect(esc,&QShortcut::activated,this,[this]{ if(waiting) on_addSaveStatePushButton_clicked(); });
    auto pane=ui->consoleSwitcher;
    connect(pane->options,&QPushButton::clicked,this,[this]{
        if(busy) return;
        const auto previous=preferences.load;
        if(!preferences.edit(this,settings,directMode->isChecked())) return;
        if(previous!=preferences.load) {
            confirmed.clear();
            directConfirmed.clear();
        }
        updateActions();
        showMode();
        if(!connected.ok()) message("操作設定を Plus31.ini に保存しました。");
    });
    pane->port->setValue(settings.value("port",23074).toInt());
    connect(pane->scan,&QPushButton::clicked,this,&Savestate2snesw::scan);
    connect(pane->usb.statusPushButton,&QPushButton::clicked,this,&Savestate2snesw::scan);
    connect(pane->diag,&QPushButton::clicked,this,&Savestate2snesw::diagnostic);
    connect(pane->port,QOverload<int>::of(&QSpinBox::valueChanged),this,[this](int value){
        settings.setValue("port",value);
        reset();
        message("ポートを変更しました。「接続確認」を押してください。");
    });
    if(!ui->trainingTimer->loadPreset(qApp->applicationDirPath()+"/memorypreset.json"))
        ui->trainingTimer->setToolTip("memorypreset.json を確認してください。");
    loadGames();
    QTimer::singleShot(0,this,&Savestate2snesw::scan);
}

Savestate2snesw::~Savestate2snesw()
{
    if(worker) { cancel=true; worker->wait(); delete worker; }
    delete ui;
}

void Savestate2snesw::closeEvent(QCloseEvent *event)
{
    if (busy) {
        if(waiting) on_addSaveStatePushButton_clicked();
        event->ignore();
        return;
    }
    ui->trainingTimer->clearSession();
    settings.setValue("windowGeometry",saveGeometry());
    settings.setValue("lastSaveStateDir",gamesFolder);
    QMainWindow::closeEvent(event);
}

void Savestate2snesw::message(QString text,bool error)
{
    ui->statusBar->setStyleSheet(error?"QStatusBar { color:#bd3e22; font-weight:bold; }":QString());
    ui->statusBar->setToolTip(text);
    ui->statusBar->showMessage(text.replace('\n',' '));
}

void Savestate2snesw::diagnostic()
{
    QDialog d(this);
    d.setWindowTitle("診断ログ  /  "+qApp->applicationName()+" "+qApp->applicationVersion());
    auto v=new QVBoxLayout(&d);
    v->addWidget(new QLabel("ファイル名や接続情報が含まれる場合があります。共有前に個人情報を伏せてください。"));
    auto history=new QPlainTextEdit(log+"\n"+ui->statusBar->currentMessage());
    history->setReadOnly(true);
    history->moveCursor(QTextCursor::End);
    v->addWidget(history);
    auto copy=new QPushButton("ログ全体をコピー");
    copy->setObjectName("copyLog");
    v->addWidget(copy);
    connect(copy,&QPushButton::clicked,&d,[history,copy]{
        QApplication::clipboard()->setText(history->toPlainText());
        copy->setText("コピーしました");
    });
    v->addWidget(new QLabel("Based on Savestate2snes v0.9.1 © 2017 Sylvain Colinet. GPL-3.0-or-later. No warranty."));
    d.resize(710,450);
    d.exec();
}

void Savestate2snesw::showMode() {
    if(!connected.ok()) return;
    if(connected.direct && !connected.restored) {
        ui->consoleSwitcher->light("yellow");
        return message("番号の復帰が未確認です。診断ログと実機を確認し、「接続確認」を押してください。",true);
    }
    const bool direct=directMode->isChecked();
    const bool usable=direct ? connected.core=="SNES" : connected.preparation.isEmpty();
    ui->consoleSwitcher->light(usable && connected.warning.isEmpty()?"green":"yellow");
    if(folder.isEmpty()) return message("保存先を選び、既存のゲームを開くか「New Game」で作成してください。");
    if(group.isEmpty()) return message("カテゴリを選択してください。作成する場合は中央の空白を右クリックします。");
    if(!matchesGame())
        return message("別のゲームです。一覧の編集のみ可能です。");
    if(direct) {
        if(connected.core!="SNES")
            return message("このコアでは直接操作を使えません。チェックを外すと手動で操作できます。",true);
        if(connected.initialWait) {
            ui->consoleSwitcher->light("yellow");
            return message("初回入力待ちです。実機で開始する番号を選び、手を離して「接続確認」を押してください。");
        }
        if(connected.padSelect2) {
            if(connected.slot!=4 && !connected.externalSlots) {
                ui->consoleSwitcher->light("yellow");
                return message("Windows 直接操作   2P限定で自動切替を確認できません。実機の2Pで4番を選び、接続確認してください。",true);
            }
            if(savePad->currentData().toInt()!=2 || (connected.slot!=4 && slotPad->currentData().toInt()!=2)) {
                ui->consoleSwitcher->light("yellow");
                return message("Windows 直接操作   実機は2P限定です。使用する操作の入力元を2Pにしてください。",true);
            }
            return message(connected.externalSlots ?
                "Windows 直接操作   2P限定   番号の自動切替・復帰対応   F9 は SD 4番を上書き" :
                "Windows 直接操作   2P限定   4番選択済み・自動切替なし   F9 は SD 4番を上書き");
        }
        if(savePad->currentData().toInt()==1 || slotPad->currentData().toInt()==1)
            return message("Windows 直接操作   1P は実験機能です。ゲームがパッドを読み直すと入力が届かない場合があります。",true);
        return message("Windows 直接操作    F5  選択地点へ復元     F9  SD 4番を上書きして PC に保存     F7  既存の4番を取り込み");
    }
    if(!connected.preparation.isEmpty())
        return message(connected.preparation+(connected.preparation.startsWith("現在")?QString(" セーブ前に F9 で待機できます。"):QString()));
    message("手動操作    F5  転送後に実機でロード     F9  次の4番を待機     F7  現在の4番を PC に保存");
}

void Savestate2snesw::updateActions()
{
    const bool linked=matchesGame();
    const auto index=ui->savestateListView->currentIndex();
    const bool selected=index.isValid() && (index.flags()&Qt::ItemIsEditable);
    const bool direct=directMode->isChecked();
    const bool supported=connected.ok() && connected.core=="SNES";
    // Leave the opt-in visible across a reconnect. A new unsupported game must
    // not turn an intended direct load into a manual transfer behind the user's back.
    directMode->setEnabled(!busy && (supported || direct));
    savePad->setEnabled(!busy && direct && supported);
    slotPad->setEnabled(!busy && direct && supported);
    modeHint->setText(!connected.ok()?"未接続":!supported?"手動のみ":direct?"F9 で SD 4番を上書き":"手動操作");
    modeHint->setStyleSheet(direct?"color:#a64714;font-weight:bold;":QString());
    const bool ready=linked && !group.isEmpty() && !busy && (!direct || supported)
        && (!connected.direct || connected.restored);
    ui->loadStatePushButton->setToolTip(direct?
        "F5 / ダブルクリック  選択地点を4番の一時データに転送し、実機をその場面に戻します。":
        "F5 / ダブルクリック  選択地点を4番の一時データに転送します。照合後、実機でロードしてください。");
    ui->addSaveStatePushButton->setToolTip(direct?
        (preferences.confirmSave ? "F9  確認後、今の場面を SD の4番に上書きし、PC に取り込みます。" :
         "F9  確認なしで今の場面を SD の4番に上書きし、PC に取り込みます。"):
        "F9  待機開始後、実機で4番にセーブすると PC に取り込みます。Esc で待機解除。");
    ui->saveSaveStatePushButton->setToolTip(direct?
        "F7  4番を自動選択して既存データを取り込みます。SD から直接取り込むには4番選択中に右クリックします。":
        "F7  現在の4番を PC に保存します。右クリックで SD の4番も選べます。");
    for(auto button:ui->saveActionButtonGroup->buttons()) button->setEnabled(selected && !busy);
    ui->actionRemoveSavestate->setEnabled(selected && !busy);
    ui->actionMake_a_savestate->setEnabled(ready);
    ui->actionReload_last_savestate->setEnabled(ready && selected);
    ui->actionSave_a_savestate->setEnabled(ready);
    ui->loadStatePushButton->setEnabled(ready && selected);
    ui->addSaveStatePushButton->setEnabled(ready || waiting);
    ui->addSaveStatePushButton->setText(waiting?"Cancel (Esc)":"Make savestate");
    ui->saveSaveStatePushButton->setEnabled(ready);
    ui->categoryTreeView->setEnabled(!busy && !folder.isEmpty());
    ui->savestateListView->setEnabled(!busy);
    ui->pathPushButton->setEnabled(!busy);
    ui->gameComboBox->setEnabled(!busy);
    ui->newGamePushButton->setEnabled(!busy);
    ui->editShortcutButton->setEnabled(!busy && connected.ok());
    ui->consoleSwitcher->scan->setEnabled(!busy);
    ui->consoleSwitcher->diag->setEnabled(!busy);
    ui->consoleSwitcher->options->setEnabled(!busy);
    ui->consoleSwitcher->port->setEnabled(!busy);
    ui->consoleSwitcher->usb.statusPushButton->setEnabled(!busy);
}

void Savestate2snesw::reset() {
    connected={};
    confirmed.clear();
    directConfirmed.clear();
    ui->trainingTimer->clearSession();
    ui->consoleSwitcher->reset();
    updateActions();
}

bool Savestate2snesw::matchesGame() const {
    return connected.ok() && !folder.isEmpty() && (bound.isEmpty() || bound==connected.gameId);
}

QString Savestate2snesw::idOf(const QString &name) const {
    if(!PracticeLibrary::valid(name)) return {};
    QFileInfo dir(gamesFolder+"/"+name);
    if(!dir.isDir() || dir.isSymLink() || QFileInfo(gamesFolder).isSymLink()) return {};
    if(gameKey.match(name).hasMatch()) return name;
    QFile ref(dir.filePath()+"/.plus31-game");
    if(!ref.exists() && !QFileInfo(ref).isSymLink()) return {};
    if(QFileInfo(ref).isSymLink() || !ref.open(QIODevice::ReadOnly) || ref.size()!=64) return "!invalid";
    QString key=QString::fromLatin1(ref.readAll());
    return gameKey.match(key).hasMatch()?key:QString("!invalid");
}

void Savestate2snesw::loadGames(const QString &preferred)
{
    library.setSaveStateDir(gamesFolder);
    auto box=ui->gameComboBox;
    QSignalBlocker block(box);
    box->clear();
    QString last=preferred.isEmpty()?settings.value("lastGameLoaded").toString():preferred;
    auto games=library.loadGames();
    for (const QString &game:games) {
        QString key=idOf(game);
        if(game.compare(".Plus31-Recycle",Qt::CaseInsensitive)==0 || !PracticeLibrary::valid(game)) continue;
        QString label=game;
        if(game==key) label=settings.value("rom/"+key,"旧 Plus31  "+key.left(8)).toString();
        if(box->findText(label)>=0) label+="  ["+game.left(7)+"]";
        box->addItem(library.getGameIcon(game),label,game);
        box->setItemData(box->count()-1,QDir::toNativeSeparators(gamesFolder+"/"+game),Qt::ToolTipRole);
    }
    const int n=box->findData(last);
    box->setCurrentIndex(n<0?box->count()?0:-1:n);
    selectGame(box->currentIndex());
}

void createChildItems(QVector<Category*> cats, QStandardItem *parent)
{
    foreach (Category* cat, cats)
    {
        QStandardItem *newItem = new QStandardItem(cat->name);
        if (!cat->icon.isNull())
            newItem->setIcon(cat->icon);
        newItem->setData(cat->path, MyRolePath);
        parent->appendRow(newItem);
        createChildItems(cat->children, newItem);
    }
}

void Savestate2snesw::selectGame(int index)
{
    group.clear();
    saveStateModel->clear();
    repStateModel->clear();
    ui->savestateTitleLabel->setText(tr("Category name"));
    folder=ui->gameComboBox->itemData(index).toString();
    bound=idOf(folder);
    if (!folder.isEmpty()) {
        settings.setValue("lastGameLoaded",folder);
        createChildItems(library.loadCategories(folder),repStateModel->invisibleRootItem());
        ui->categoryTreeView->expandAll();
        const QString legacy=settings.value("legacyCategory").toString();
        const QString prefix=gamesFolder+"/"+folder+"/";
        const QString fallback=legacy.startsWith(prefix)?legacy.mid(prefix.size()):QString();
        QString last=settings.value(categoryKey(gamesFolder,folder),fallback).toString();
        QModelIndex first=repStateModel->index(0,0);
        if(first.isValid()) {
            auto found=repStateModel->match(first,MyRolePath,gamesFolder+"/"+folder+"/"+last,1,Qt::MatchExactly|Qt::MatchRecursive);
            ui->categoryTreeView->setCurrentIndex(found.isEmpty()?first:found.first());
        }
        showMode();
    }
    updateActions();
}

void    Savestate2snesw::setStateTitle(QStandardItem* cat)
{
    QString title = ui->gameComboBox->currentText();
    QString catStr;
    while (cat != NULL)
    {
        catStr = cat->text() + " " + catStr;
        qDebug() << catStr;
        cat = cat->parent();
    }
    ui->savestateTitleLabel->setText(title + " - " + catStr);
    ui->savestateTitleLabel->setToolTip(title + " - " + catStr);
}

bool Savestate2snesw::activeCategory() {
    return !group.isEmpty() && !folder.isEmpty() && idOf(folder)==bound &&
           library.choose(gamesFolder,folder,matchesGame()?connected.gameId:QString(),group);
}
void Savestate2snesw::loadCategory(QStandardItem* cat)
{
    if (!cat || busy) return;
    group=cat->data(MyRolePath).toString();
    if(!activeCategory()){
        group.clear();
        saveStateModel->clear();
        updateActions();
        return message("カテゴリを開けません。フォルダーを確認してください。",true);
    }
    settings.setValue(categoryKey(gamesFolder,folder),QDir(gamesFolder+"/"+folder).relativeFilePath(group));
    setStateTitle(cat);
    refresh();
    showMode();
}
void Savestate2snesw::refresh(int selected) {
    saveStateModel->clear();
    if(!group.isEmpty())
        for (const auto &name:library.names()) {
            auto *item=new QStandardItem(name);
            const QString path=library.getSavestatePath(name);
            item->setToolTip(QDir::toNativeSeparators(path));
            if(!QFileInfo(path+".json").isFile()) {
                item->setEditable(false);
                item->setToolTip(item->toolTip()+"\n原版の .svt 単体は一覧表示のみです。");
                item->setForeground(QColor("#737373"));
            }
            saveStateModel->appendRow(item);
        }
    if(selected>=0 && saveStateModel->rowCount())
        ui->savestateListView->setCurrentIndex(saveStateModel->index(qMin(selected,saveStateModel->rowCount()-1),0));
    updateActions();
}

void Savestate2snesw::on_pathPushButton_clicked()
{
    const QString start=QDir(gamesFolder).exists()?gamesFolder:QFileInfo(gamesFolder).absolutePath();
    const auto path=QFileDialog::getExistingDirectory(this,tr("Choose Games Directory"),start,QFileDialog::ShowDirsOnly);
    if(!path.isEmpty()) setRoot(path);
}

void Savestate2snesw::setRoot(const QString &directory)
{
    if(busy) return;
    const QString path=QDir::cleanPath(QDir::fromNativeSeparators(directory));
    if(!QDir::isAbsolutePath(path) || QFileInfo(path).isSymLink() || QDir(path).isRoot() || !QFileInfo(path).isDir())
        return message("ゲームを格納する親フォルダーを選んでください。",true);
    gamesFolder=path;
    settings.setValue("lastSaveStateDir",gamesFolder);
    ui->pathLineEdit->setText(QDir::toNativeSeparators(gamesFolder));
    ui->pathLineEdit->setToolTip(ui->pathLineEdit->text());
    confirmed.clear();
    directConfirmed.clear();
    loadGames();
    if(folder.isEmpty()) message("ゲームがありません。親フォルダーを選ぶか「New Game」で作成してください。");
    else showMode();
}

void Savestate2snesw::on_newGamePushButton_clicked()
{
    if(busy) return;
    bool ok=false;
    auto name=QInputDialog::getText(this,tr("Enter a new game"),"ゲームフォルダー名",QLineEdit::Normal,
                                    connected.ok()?QFileInfo(connected.path).completeBaseName():tr("New game"),&ok).trimmed();
    if(!ok || busy) return;
    QDir root(gamesFolder);
    if(!PracticeLibrary::valid(name) || gameKey.match(name).hasMatch() ||
       QStringList{"SNESClassic","USB2Snes","NWAccess"}.contains(name,Qt::CaseInsensitive) ||
       QFileInfo(gamesFolder).isSymLink() || root.isRoot() ||
       (!root.exists() && !root.mkpath(".")) || !root.mkdir(name))
        return message("フォルダー名が使えないか、既に存在します。保存先の書き込み権限も確認してください。",true);
    loadGames(name);
    message("ゲームフォルダーを作成しました。中央の空白を右クリックし「Add category」でカテゴリを追加してください。");
}

void Savestate2snesw::categoryListShowContextMenu(QPoint point) {
    auto tree=ui->categoryTreeView;
    indexCatUnderMenu=tree->indexAt(point);
    QMenu menu(this);
    if(indexCatUnderMenu.isValid()) {
        tree->setCurrentIndex(indexCatUnderMenu);
        menu.addSection(indexCatUnderMenu.data().toString());
        menu.addAction(ui->actionAddSubCategory);
        menu.addAction(ui->actionRemoveCategory);
        menu.addAction(ui->actionCategorySetIcon);
    }
    menu.addAction(ui->actionAddCategory);
    menu.exec(tree->viewport()->mapToGlobal(point));
    indexCatUnderMenu=QModelIndex();
}
void Savestate2snesw::on_actionAddCategory_triggered() { addCategory(false); }
void Savestate2snesw::on_actionAddSubCategory_triggered() { addCategory(true); }
void Savestate2snesw::addCategory(bool child) {
    if(busy || folder.isEmpty() || idOf(folder)!=bound || QFileInfo(gamesFolder).isSymLink() ||
       QFileInfo(gamesFolder+"/"+folder).isSymLink()) return;
    bool ok;
    const QString name=QInputDialog::getText(this,child?tr("Add sub category"):tr("Add category"),
                          tr("Category name:"),QLineEdit::Normal,tr("New Category"),&ok).trimmed();
    if(!ok) return;
    if(!PracticeLibrary::valid(name) || name.compare("ScreenShots",Qt::CaseInsensitive)==0) return message("カテゴリ名が使えません。",true);
    auto parent=repStateModel->invisibleRootItem();
    if(indexCatUnderMenu.isValid()) {
        if(!activeCategory()) return;
        auto clicked=repStateModel->itemFromIndex(indexCatUnderMenu);
        if(child) parent=clicked;
        else if(clicked->parent()) parent=clicked->parent();
    } else if(child) return;
    auto cat=library.addCategory(name,parent->data(MyRolePath).toString());
    if(!cat) return message("カテゴリが既にあるか、作成できません。",true);
    auto item=new QStandardItem(name);
    item->setData(cat->path,MyRolePath);
    parent->appendRow(item);
    ui->categoryTreeView->expandAll();
    ui->categoryTreeView->setCurrentIndex(item->index());
}

void Savestate2snesw::on_actionCategorySetIcon_triggered() {
    if(!activeCategory() || !indexCatUnderMenu.isValid()) return;
    const QString src=QFileDialog::getOpenFileName(this,tr("Select an icon"),{},tr("Images (*.png *.bmp *.jpg)"));
    if(src.isEmpty()) return;
    QImage image(src);
    const QString path=group+"/icon.png";
    if(image.isNull() || QFileInfo(path).isSymLink() || !image.save(path,"PNG"))
        return message("アイコンを保存できません。",true);
    library.setCategoryIcon(group,path);
    repStateModel->itemFromIndex(indexCatUnderMenu)->setIcon(QPixmap::fromImage(image));
}

QString Savestate2snesw::recycle() {
    QDir root(gamesFolder);
    if(QFileInfo(root.filePath(".Plus31-Recycle")).isSymLink()) return {};
    QString path=".Plus31-Recycle/"+QUuid::createUuid().toString(QUuid::WithoutBraces);
    return root.mkpath(path)?root.filePath(path)+"/":QString();
}
void Savestate2snesw::on_actionRemoveCategory_triggered() {
    if(busy || !activeCategory() || !indexCatUnderMenu.isValid()) return;
    if(QMessageBox::question(this,tr("Remove category"),"カテゴリ「"+indexCatUnderMenu.data().toString()+
        "」と配下の全データを .Plus31-Recycle に移動しますか？",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    const QString dest=recycle();
    if(dest.isEmpty() || !QDir().rename(group,dest+QFileInfo(group).fileName()))
        return message("カテゴリを移動できません。",true);
    loadGames(folder);
}
void Savestate2snesw::on_deleteSavePushButton_clicked() {
    if (busy || !activeCategory()) return;
    const auto index=ui->savestateListView->currentIndex();
    if(!index.isValid()) return;
    const QString name=index.data().toString();
    if(QMessageBox::question(this,tr("Remove savestate"),"「"+name+"」を .Plus31-Recycle に移動しますか？",
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
    QString src=library.getSavestatePath(name);
    const QString bin=recycle(), dest=bin+name+".svt";
    if(bin.isEmpty() || QFileInfo(src).isSymLink() || QFileInfo(src+".json").isSymLink() ||
       !QFile::rename(src+".json",dest+".json")) return message("管理ファイルを移動できません。",true);
    if(!QFile::rename(src,dest)) {
        if(!QFile::rename(dest+".json",src+".json")) return message("管理ファイルを "+bin+" から戻してください。",true);
        return message("ステートを移動できません。",true);
    }
    const int row=index.row();
    loadGames(folder);
    refresh(row);
}
void Savestate2snesw::saveStateItemChanged(QStandardItem *item)
{
    if(!item || busy) return;
    auto row=item->row();
    QString old=library.names().value(row), name=item->text().trimmed();
    QString err;
    if(!activeCategory() || old.isEmpty()) err="保存先を確認してください。";
    else if(name!=old) err=library.renamePair(row,name);
    const QSignalBlocker block(saveStateModel);
    item->setText(err.isEmpty()?name:old);
    if(!err.isEmpty()) message(err,true);
}
void Savestate2snesw::on_upSavePushButton_clicked()
{
    if (busy || !activeCategory()) return;
    if (!ui->savestateListView->currentIndex().isValid())
        return;
    sDebug() << "item move up" << ui->savestateListView->currentIndex();
    int row = ui->savestateListView->currentIndex().row();
    if (row == 0)
        return ;
    QList<QStandardItem*> lItem = saveStateModel->takeRow(row);
    saveStateModel->insertRow(row - 1, lItem.at(0));
    ui->savestateListView->setCurrentIndex(saveStateModel->indexFromItem(lItem.at(0)));
    library.changeStateOrder(row, row - 1);
}

void Savestate2snesw::on_downSavePushButton_clicked()
{
    if (busy || !activeCategory()) return;
    if (!ui->savestateListView->currentIndex().isValid())
        return;
    sDebug() << "item move down" << ui->savestateListView->currentIndex();
    int row = ui->savestateListView->currentIndex().row();
    if (row == saveStateModel->rowCount() - 1)
        return ;
    QList<QStandardItem*> lItem = saveStateModel->takeRow(row);
    saveStateModel->insertRow(row + 1, lItem.at(0));
    ui->savestateListView->setCurrentIndex(saveStateModel->indexFromItem(lItem.at(0)));
    library.changeStateOrder(row, row + 1);
}


void Savestate2snesw::on_renameSavePushButton_clicked()
{
    if (!ui->savestateListView->currentIndex().isValid())
        return;
    ui->savestateListView->edit(ui->savestateListView->currentIndex());
}

void Savestate2snesw::on_savestateListView_doubleClicked(const QModelIndex &index)
{
    Q_UNUSED(index)
    if (ui->loadStatePushButton->isEnabled())
        on_loadStatePushButton_clicked();
}


void Savestate2snesw::on_actionReload_last_savestate_triggered()
{
    if (ui->loadStatePushButton->isEnabled())
        on_loadStatePushButton_clicked();
}

void Savestate2snesw::on_actionMake_a_savestate_triggered()
{
    if (ui->addSaveStatePushButton->isEnabled())
        on_addSaveStatePushButton_clicked();
}

void Savestate2snesw::on_actionSave_a_savestate_triggered()
{
    if (ui->saveSaveStatePushButton->isEnabled())
        on_saveSaveStatePushButton_clicked();
}

void Savestate2snesw::on_editShortcutButton_clicked() {
    if(connected.ok()) QMessageBox::information(this,tr("Shortcuts"),
            connected.keys+"\n\n"+(directMode->isChecked()?
            "F5  選択地点へ復元（ダブルクリックも可）\nF9  SD の4番に上書きして PC に保存\nF7  既存の4番を PC に取り込み\n\n"
            "通常コア専用です。実機の1Pボタンも有効です。通信中はゲーム内メニューを閉じ、マウスとパッドを操作しないでください。":
            "F5  転送後、実機でロード\nF9  実機の次のセーブを待機（Esc で中止）\nF7  既存の4番を PC に取り込み\n\n"
            "実機のボタン設定は SD2SNES+ 側で変更してください。"));
}
void Savestate2snesw::scan() { begin(Action::Scan); }
void Savestate2snesw::on_addSaveStatePushButton_clicked() {
    if(waiting) {
        cancel=true;
        waiting=false;
        updateActions();
        return message("待機を中止しています…");
    }
    begin(Action::Make);
}
void Savestate2snesw::on_saveSaveStatePushButton_clicked() { begin(Action::Pull); }
void Savestate2snesw::on_loadStatePushButton_clicked() { begin(Action::Push); }

void Savestate2snesw::begin(Action action) {
    if(busy) return;
    if(action!=Action::Scan && connected.direct && !connected.restored)
        return message("番号の復帰が未確認です。診断ログと実機を確認してから「接続確認」を押してください。",true);
    auto pane=ui->consoleSwitcher;
    if(auto edit=ui->savestateListView->findChild<QLineEdit*>()) {
        if(edit->isVisible()) return message("地点名を Enter で確定してください。");
    }
    Job job;
    job.action=action;
    job.port=pane->port->value();
    job.guardRoot=gamesFolder;
    pendingName.clear();
    if(action!=Action::Scan) {
        if(!matchesGame() || !activeCategory())
            return message("接続中のゲームのカテゴリを選択してください。",true);
        job.direct=directMode->isChecked() && action!=Action::PullSD;
        if(job.direct && connected.core!="SNES")
            return message("通常コア専用です。チェックを外すと手動で操作できます。",true);
        job.pad=savePad->currentData().toInt();
        job.slotPad=slotPad->currentData().toInt();
        job.gameId=connected.gameId;
        job.device=connected.device;
        if(action==Action::Push) {
            const auto cur=ui->savestateListView->currentIndex();
            if(!cur.isValid()) return;
            pendingName=cur.data().toString();
            const auto error=library.retrieve(pendingName,job.payload);
            if(!error.isEmpty()) return message(error,true);
            if(job.direct && preferences.askLoad(directConfirmed==connected.gameId)) {
                const QString repeat=preferences.load==Preferences::Load::First ?
                    "\n\nこのゲームでは次回から F5 またはダブルクリックですぐに復元します。" : "";
                auto answer=QMessageBox::question(this,"Load savestate  /  Windows 直接操作",
                    "「"+pendingName+"」を実機の4番に転送し、その場面に戻しますか？\n\n"
                    "今のプレイ状況と実機の一時データは失われます。SD の4番のファイルは上書きしません。\n"
                    "完了後は元の番号に戻します。メニューを閉じ、完了まで実機を操作しないでください。"+repeat,
                    QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
                if(answer!=QMessageBox::Yes) return;
                directConfirmed=connected.gameId;
            } else if(!job.direct && preferences.askLoad(confirmed==connected.gameId)) {
                auto answer=QMessageBox::question(this,"Load savestate",
                    "4 番の一時データを「"+pendingName+"」で置き換えます。SD カードには書き込みません。\n"
                    "ゲーム中メニューを閉じ、転送が終わるまで実機を操作しないでください。\n"
                    "このゲームで 4 番を練習用に使い、転送を開始しますか？",
                    QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
                if(answer!=QMessageBox::Yes) return;
                confirmed=connected.gameId;
            }
        } else {
            if(job.direct && action==Action::Make && preferences.confirmSave) {
                const auto answer=QMessageBox::warning(this,"Make savestate  /  Windows 直接操作",
                    "現在の場面を SD カードの4番に上書きし、PC に取り込みますか？\n\n"
                    "4番の以前のデータは失われます。処理に失敗しても元に戻せない場合があります。\n"
                    "ゲーム内メニューを閉じ、完了までマウスやパッドを操作せず、電源を切らないでください。",
                    QMessageBox::Yes|QMessageBox::No,QMessageBox::No);
                if(answer!=QMessageBox::Yes) return;
            }
            const auto names=library.names();
            pendingName=tr("New Savestate");
            for(int n=2;names.contains(pendingName,Qt::CaseInsensitive) ||
                     QFileInfo::exists(library.getSavestatePath(pendingName)+".json");++n)
                pendingName=tr("New Savestate")+" "+QString::number(n);
        }
    }
    cancel=false;
    busy=true;
    waiting=false;
    ui->trainingTimer->pause();
    ui->trainingTimer->setEnabled(false);
    updateActions();
    pane->light("yellow");
    log+="\n["+QDateTime::currentDateTime().toString(Qt::ISODate)+"] "+qApp->applicationName()+" "+
         qApp->applicationVersion()+" / 127.0.0.1:"+QString::number(job.port)+"\n"+
         actionName(action)+(action==Action::Scan?"  [read only]":job.direct?QString("  [Windows / %1P / slot %2P]").arg(job.pad).arg(job.slotPad):"  [manual]")+"\n";
    message(action==Action::Scan?"接続を確認しています…":job.direct?
            "実機を確認しています。完了まで実機を操作せず、電源を切らないでください。":action==Action::Make?
            "準備中です。待機中と表示されてから実機でセーブしてください。":
            "通信中です。完了まで実機を操作せず、メニューを閉じたままにしてください。");
    job.progress=[this](QString text) {
        QMetaObject::invokeMethod(this,[this,text]{
            if(!busy || text.isEmpty()) return;
            log+=text+"\n";
            message(text);
        },Qt::QueuedConnection);
    };
    if(action==Action::Make && !job.direct) {
        job.cancelled=[this]{return cancel.load();};
        job.waiting=[this](bool armed) {
            QMetaObject::invokeMethod(this,[this,armed]{
                if(!busy || cancel) return;
                waiting=armed;
                updateActions();
                message(armed?"待機中  ｜  "+connected.slotKeys+" で 4 番を選び、離して "+connected.saveKeys+
                         " でセーブ（4 番上書き）。Esc で中止。":
                         "4 番の新しいセーブを検出しました。取り込み・照合中は実機を操作しないでください。");
            },Qt::QueuedConnection);
        };
    }
    auto result=std::make_shared<Result>();
    worker=QThread::create([job,result]{ *result=Plus31::run(job); });
    connect(worker,&QThread::finished,this,[this,result,action,direct=job.direct]{
        worker->wait();
        worker->deleteLater();
        worker=nullptr;
        finished(action,direct,*result);
    },Qt::QueuedConnection);
    worker->start();
}

void Savestate2snesw::finished(Action action,bool direct,const Result &r) {
    busy=waiting=false;
    auto pane=ui->consoleSwitcher;
    log+=r.log+(r.log.endsWith('\n')?"":"\n");
    if(direct) {
        log+=QString("direct=%1  original slot=%2  restored=%3  incomplete state PUT=%4\n")
                .arg(r.direct).arg(r.slot).arg(r.restored).arg(r.putStarted);
    } else log+=QString("PUT started = ")+(r.putStarted?"yes":"no")+"\n";
    if(!r.warning.isEmpty()) log+="注意  "+r.warning+"\n";
    if(!r.error.isEmpty()) log+="停止  "+r.error+"\n";
    if(!direct && (r.cancelled || (action==Action::Make && cancel && r.ok()))) {
        updateActions();
        pane->light(connected.preparation.isEmpty()?"green":"yellow");
        ui->trainingTimer->resume();
        return message(r.cancelled?r.error:"取り込みを中止しました。");
    }
    if(!r.ok()) {
        if(r.putStarted) { uncertainId=connected.gameId; uncertainSeq=r.saveEvent; }
        reset();
        if(direct) {
            const auto text=r.error+(r.warning.isEmpty()?QString():"\n"+r.warning);
            message("直接操作を停止しました。「診断ログ」を確認してください。 "+text,true);
            QMessageBox::critical(this,actionName(action)+"  /  直接操作を停止",text);
            return;
        }
        // A partial transfer can never be retried automatically.
        message(r.putStarted?"転送失敗。ロード禁止。ゲームを再起動し、実機で 4 番に保存し直してください。":r.error,true);
        if(r.putStarted) QMessageBox::critical(this,"Load savestate",r.error);
        return;
    }
    if(action==Action::Scan && r.gameId==uncertainId) {
        if(!r.saveEvent || r.saveEvent==uncertainSeq) {
            reset();
            return message("前の転送が未完了です。ロードせずに、実機で 4 番へ保存し直してください。",true);
        }
        uncertainId.clear();
    }
    if(connected.gameId!=r.gameId || connected.device!=r.device) {
        confirmed.clear();
        directConfirmed.clear();
    }
    connected=r;
    connected.payload.clear();
    pane->usb.romNameLabel->setText(pane->fontMetrics().elidedText(r.path.section('/',-1),Qt::ElideMiddle,142));
    pane->usb.romNameLabel->setToolTip(r.path+"\n"+r.device+"\n"+r.gameId);
    const auto slotText=(r.direct && !r.restored) || !r.slot ? QString("?") : QString::number(r.slot);
    pane->usb.romPatchedLabel->setText(r.core+QString("  Menu ")+(r.menuEnabled?"ON":"OFF")+"  #"+slotText);
    pane->usb.romPatchedLabel->setToolTip("最後に確認した選択番号です。実機で切り替えた後は「接続確認」で更新します。");
    pane->usb.shortcutLabel->setText(r.keys);
    pane->light(r.warning.isEmpty() && (directMode->isChecked() || r.preparation.isEmpty())?"green":"yellow");
    if(action==Action::Scan) {
        settings.setValue("rom/"+r.gameId,r.path.section('/',-1));
        // USB identification never changes the user-selected path or creates a game.
        loadGames(folder);
    }
    ui->trainingTimer->begin(pane->port->value(),r.device,r.path,r.gameId,settings.fileName());
    updateActions();
    if(action==Action::Scan) {
        return showMode();
    }
    const auto report=[&](QString text,bool error=false) {
        if(direct && action!=Action::PullSD && r.restored)
            text+=r.slot==4?"  4番を選択中です。":QString("  %1番に戻しました。").arg(r.slot);
        log+=text+"\n";
        if(!r.warning.isEmpty()) {
            text=r.warning+"  "+text;
            if(!r.restored || error) {
                directConfirmed.clear();
                QMessageBox::warning(this,actionName(action),text);
            }
        }
        message(text,error || !r.warning.isEmpty());
    };
    if(action==Action::Push) {
        if(direct) {
            ui->trainingTimer->directLoadCompleted();
            report("「"+pendingName+"」を転送し、ロード処理の完了を確認しました。");
        }
        else report("転送・照合済み。4 番を選び直さず、メニューも開かずに "+r.loadKeys+" でロードしてください。");
        return;
    }
    if(!activeCategory() || !matchesGame())
        return report("保存先が変わったため、PC への取り込みを中止しました。",true);
    const auto err=library.store(pendingName,r);
    if(!err.isEmpty()) {
        refresh();
        return report((direct && action==Action::Make?QString("SD の4番は保存済みです。PC への取り込みに失敗しました。 "):QString())+err,true);
    }
    refresh(library.names().indexOf(pendingName));
    auto list=ui->savestateListView;
    report(QString(action==Action::PullSD?"SD 上の 4 番":direct && action==Action::Make?"SD に新しく保存した4番":"実機の 4 番")+
           "を PC に保存・照合しました。地点名を入力して Enter で確定してください。");
    list->setFocus();
    list->edit(list->currentIndex());
}
#ifdef PLUS31_GUI_TEST
#include "tests/gui.inc"
#endif
