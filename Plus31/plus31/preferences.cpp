// SPDX-License-Identifier: GPL-3.0-or-later
// 2026-12-30. Save/load prompts and optional direct mode restoration.
#include "preferences.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace Plus31 {
namespace {
const char saveKey[]="confirmation/save";
const char loadKey[]="confirmation/load";
const char rememberKey[]="startup/rememberDirectMode";
const char directKey[]="startup/directMode";
QString loadValue(Preferences::Load load) {
    if(load==Preferences::Load::Always) return "always";
    if(load==Preferences::Load::Never) return "never";
    return "first";
}
Preferences::Load parseLoad(const QString &s) {
    if(s=="always") return Preferences::Load::Always;
    if(s=="never") return Preferences::Load::Never;
    return Preferences::Load::First;
}

// QSettings can retry a failed sync later, including at application exit.
// Restore our cached keys on failure so a rejected edit cannot silence prompts.
bool persist(QSettings &ini,const QSettings::SettingsMap &changes) {
    if(ini.status()!=QSettings::NoError || !ini.isWritable()) return false;
    QSettings::SettingsMap previous;
    for(auto i=changes.cbegin();i!=changes.cend();++i)
        previous.insert(i.key(),ini.value(i.key()));
    if(ini.status()!=QSettings::NoError) return false;
    const auto apply=[&ini](const QSettings::SettingsMap &values) {
        for(auto i=values.cbegin();i!=values.cend();++i) {
            if(i.value().isValid()) ini.setValue(i.key(),i.value());
            else ini.remove(i.key());
        }
    };
    apply(changes);
    ini.sync();
    if(ini.status()==QSettings::NoError) return true;
    apply(previous);
    return false;
}
}

Preferences Preferences::read(QSettings &ini) {
    Preferences p;
    // Require explicit values. An old file or unknown strings keep the old prompts.
    p.confirmSave=ini.value(saveKey).toString()!="never";
    p.load=parseLoad(ini.value(loadKey).toString());
    p.rememberDirect=ini.value(rememberKey).toString()=="true";
    p.direct=p.rememberDirect && ini.value(directKey).toString()=="true";
    return ini.status()==QSettings::NoError ? p : Preferences{};
}

bool Preferences::store(QSettings &ini) const {
    return persist(ini,{{saveKey,confirmSave ? QStringLiteral("always") : QStringLiteral("never")},
                        {loadKey,loadValue(load)}, {rememberKey,rememberDirect},
                        {directKey,rememberDirect ? QVariant(direct) : QVariant()}});
}

bool Preferences::storeDirect(QSettings &ini,bool enabled) {
    if(!rememberDirect) return true;
    if(!persist(ini,{{directKey,enabled}})) return false;
    direct=enabled;
    return true;
}

bool Preferences::edit(QWidget *parent,QSettings &ini,bool currentDirect) {
    QDialog dialog(parent);
    dialog.setObjectName("optionsDialog");
    dialog.setWindowTitle("操作設定");
    dialog.setWindowFlag(Qt::WindowContextHelpButtonHint,false);
    auto layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(20,18,20,16);
    layout->setSpacing(12);
    auto heading=new QLabel("実行前の確認メッセージ");
    QFont title=heading->font();
    title.setBold(true);
    heading->setFont(title);
    layout->addWidget(heading);
    auto form=new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setHorizontalSpacing(24);
    form->setVerticalSpacing(10);
    auto save=new QComboBox;
    save->setObjectName("saveConfirmation");
    save->setAccessibleName("セーブ前の確認");
    save->addItem("毎回表示","always");
    save->addItem("表示しない","never");
    auto loadBox=new QComboBox;
    loadBox->setObjectName("loadConfirmation");
    loadBox->setAccessibleName("ロード前の確認");
    loadBox->addItem("ゲームごとに初回のみ","first");
    loadBox->addItem("毎回表示","always");
    loadBox->addItem("表示しない","never");
    form->addRow("セーブ（F9・直接操作）",save);
    form->addRow("ロード（F5・ダブルクリック）",loadBox);
    layout->addLayout(form);
    auto note=new QLabel("直接操作の F9 は SD の4番を上書きします。\n"
                         "F5 は直接操作で現在の場面を、手動操作で一時データを置き換えます。");
    note->setTextFormat(Qt::PlainText);
    layout->addWidget(note);
    auto line=new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    layout->addWidget(line);
    auto remember=new QCheckBox("「Windows から直接操作」の ON／OFF を次回も復元する");
    remember->setObjectName("rememberDirectMode");
    layout->addWidget(remember);
    auto info=new QLabel("設定は全ゲーム共通で Plus31.ini に保存されます。\n"
                         "転送エラーやスロット復帰失敗の通知は常に表示します。");
    info->setTextFormat(Qt::PlainText);
    layout->addWidget(info);
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel|
                                       QDialogButtonBox::RestoreDefaults);
    buttons->button(QDialogButtonBox::Save)->setText("保存");
    buttons->button(QDialogButtonBox::Cancel)->setText("キャンセル");
    auto restore=buttons->button(QDialogButtonBox::RestoreDefaults);
    restore->setText("初期設定に戻す");
    layout->addWidget(buttons);
    const auto setFields=[&](const Preferences &p) {
        save->setCurrentIndex(p.confirmSave ? 0 : 1);
        loadBox->setCurrentIndex(loadBox->findData(loadValue(p.load)));
        remember->setChecked(p.rememberDirect);
    };
    setFields(*this);
    QObject::connect(restore,&QPushButton::clicked,&dialog,[&]{setFields(Preferences{});});
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        Preferences next;
        next.confirmSave=save->currentData().toString()!="never";
        next.load=parseLoad(loadBox->currentData().toString());
        next.rememberDirect=remember->isChecked();
        next.direct=next.rememberDirect && currentDirect;
        if(!next.store(ini)) {
            QMessageBox::warning(&dialog,"設定の保存に失敗しました",
                "Plus31.ini への書き込みを確認できません。設定は変更していません。\n"
                "空き容量と書き込み権限を確認し、アプリを再起動してください。");
            return;
        }
        *this=next;
        dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}
} // namespace Plus31
