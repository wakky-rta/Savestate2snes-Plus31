// SPDX-License-Identifier: GPL-3.0-or-later
// Savestate2snes Plus31 fork, added 2026-12-28. No warranty.
#include "library.h"
#include <QRegularExpression>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
using namespace Plus31;

PracticeLibrary::PracticeLibrary() {
    connect(this,&HandleStuff::addSaveStateFinished,this,[this](bool ok){committed=ok;});
}
bool PracticeLibrary::valid(const QString &s) {
    static const QRegularExpression invalid(R"xx([\x00-\x1f<>:"/\\|?*]|^(CON|AUX|PRN|NUL|COM[0-9]|LPT[0-9])(\.|$))xx",
                                            QRegularExpression::CaseInsensitiveOption);
    return !s.isEmpty() && s==s.trimmed() && s.size()<=64 && !s.endsWith('.') &&
           !s.startsWith('.') && !invalid.match(s).hasMatch() && s.compare("ScreenShots",Qt::CaseInsensitive);
}
bool PracticeLibrary::select(const QString &root,const QString &game,const QString &group) {
    category.clear();
    id.clear();
    if (!valid(group) || !QRegularExpression("^[a-f0-9]{64}$").match(game).hasMatch()) return false;
    QDir dest(root);
    if (QFileInfo(root).isSymLink() || QFileInfo(dest.filePath(game)).isSymLink() ||
        QFileInfo(dest.filePath(game+"/"+group)).isSymLink() || !dest.mkpath(game+"/"+group)) return false;
    setSaveStateDir(dest.absolutePath());
    loadGames();
    for (auto c : loadCategories(game)) {
        if (c->name==group) {
            id=game;
            category=c->path;
            loadSaveStates(category);
            return true;
        }
    }
    return false;
}
bool PracticeLibrary::choose(const QString &root,const QString &folder,const QString &game,const QString &path) {
    id.clear();
    category.clear();
    if(!valid(folder) || (!game.isEmpty() &&
        !QRegularExpression("^[a-f0-9]{64}$").match(game).hasMatch())) return false;
    QDir parent(root);
    if (QFileInfo(root).isSymLink() || QFileInfo(parent.filePath(folder)).isSymLink() || !parent.cd(folder)) return false;
    const QString relative=parent.relativeFilePath(path);
    for (const auto &s : relative.split('/')) {
        if (!valid(s) || QFileInfo(parent.filePath(s)).isSymLink() || !parent.cd(s)) return false;
    }
    if(parent.absolutePath()!=path || !knownCategory(path)) return false;
    id=game;
    category=path;
    loadSaveStates(category);
    return true;
}
bool PracticeLibrary::saveState(bool trigger) {
    if (trigger || !sane(saveStateData)) return false;
    emit saveStateFinished(true);
    return committed;
}
QString PracticeLibrary::store(const QString &name,const Result &r) {
    if (category.isEmpty() || !valid(name) || !r.ok() || id!=r.gameId || !sane(r.payload))
        return "名前・ゲーム・データを確認してください。";
    const QString path=getSavestatePath(name);
    if (QFileInfo::exists(path) || QFileInfo::exists(path+".json")) return "同名のデータがあります。別の名前にしてください。";
    const auto json=QJsonDocument(QJsonObject{
        {"format","plus31-1"},{"firmware","3.1"},{"game",id},{"path",r.path},{"core",r.core},
        {"size",Plus31::size},{"sha256",sha(r.payload)},
        {"savedUtc",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}
    }).toJson();
    QFile meta(path+".json");
    if (!meta.open(QIODevice::WriteOnly|QIODevice::NewOnly)) return "管理ファイルを作成できません。書込権限とパス長を確認してください。";
    if (meta.write(json)!=json.size() || !meta.flush()) {
        meta.remove();
        return "管理ファイルの書き込みに失敗しました。";
    }
    meta.close();
    committed=false;
    saveStateData=r.payload;
    const bool ok=addSaveState(name,false) && committed;
    saveStateData.clear();
    if (!ok) {
        meta.remove();
        return "ステートを書き込めません。空き容量とアクセス権を確認してください。";
    }
    QByteArray check;
    return retrieve(name,check);
}
QString PracticeLibrary::retrieve(const QString &name,QByteArray &bytes) {
    bytes.clear();
    loaded.clear();
    if (category.isEmpty() || !valid(name)) return "ステート名が不正です。";
    if (id.isEmpty()) return "実機との接続を確認してください。";
    const QString path=getSavestatePath(name);
    const QFileInfo svt(path);
    QFile meta(path+".json");
    if (svt.isSymLink() || !svt.isFile() || svt.size()!=Plus31::size || QFileInfo(meta).isSymLink() ||
        !meta.open(QIODevice::ReadOnly) || meta.size()>4096)
        return "対応する .svt と .svt.json を確認できません。原版の .svt 単体は一覧表示のみです。";
    const auto obj=QJsonDocument::fromJson(meta.readAll()).object();
    if (obj["format"]!="plus31-1" || obj["game"]!=id || obj["firmware"]!="3.1" ||
        obj["size"].toInt()!=Plus31::size || !loadSaveState(name) || !sane(loaded) ||
        obj["sha256"].toString()!=sha(loaded)) return "ゲーム識別子または SHA-256 が一致しません。";
    bytes=loaded;
    return {};
}
QString PracticeLibrary::renamePair(int row,const QString &name) {
    if (!valid(name) || row<0 || row>=names().size()) return "名前を確認してください。";
    const auto old=getSavestatePath(names().at(row))+".json", next=getSavestatePath(name)+".json";
    if (QFileInfo::exists(getSavestatePath(name)) || !QFile::rename(old,next)) return "同名ファイルまたは管理ファイルを確認してください。";
    if (renameSaveState(row,name)) return {};
    if (!QFile::rename(next,old)) return "管理ファイル名の復元が必要です。フォルダーを確認してください。";
    return "名前を変更できません。";
}
