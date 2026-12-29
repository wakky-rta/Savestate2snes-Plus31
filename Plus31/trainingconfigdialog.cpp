// SPDX-License-Identifier: GPL-3.0-or-later
// Modified 2026-12-28 for SD2SNES+ 3.1 from Savestate2snes v0.9.1.
// Copyright (C) 2017 Sylvain "Skarsnik" Colinet
#include <QPushButton>
#include "trainingconfigdialog.h"
#include "ui_trainingconfigdialog.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>

TrainingConfigDialog::TrainingConfigDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::TrainingConfigDialog)
{
    ui->setupUi(this);
    setWindowTitle(tr("Set memory to watch"));
    ui->label_3->setText(tr("WRAM:address (hex):size (1–8 bytes)   e.g. WRAM:50:2"));
    ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);

}

TrainingConfigDialog::~TrainingConfigDialog()
{
    delete ui;
}

bool TrainingConfigDialog::loadPresets(const QString& path)
{
    ui->platformComboBox->clear();
    presets.clear();
    m_plateforms.clear();
    QFile jsonFile(path);
    qDebug() << "Processing memorypreset file";
    jsonFile.open(QIODevice::ReadOnly | QIODevice::Text);
    QByteArray jsonStr = jsonFile.readAll();
    QJsonDocument jsonDoc = QJsonDocument::fromJson(jsonStr);
    if (jsonDoc.isNull())
        return false;
    QJsonObject jsonObj = jsonDoc.object();
    for (auto key : jsonObj.keys())
    {
        qDebug() << "New plateform :" << key;
        m_plateforms.append(key);
        ui->platformComboBox->addItem(key);
        QJsonArray gameList = jsonObj.value(key).toArray();
        for (auto gameRef : gameList)
        {
            bool ok;
            QJsonObject gameInfos = gameRef.toObject();
            MemoryPreset newPreset{};
            newPreset.gameName = gameInfos.value("name").toString();
            newPreset.domain = gameInfos.value("domain").toString();
            newPreset.address = gameInfos.value("address").toString().toUInt(&ok, 16);
            const int size=gameInfos.value("size").toInt();
            if (!ok || newPreset.domain!="WRAM" || size<1 || size>8 || newPreset.address>quint64(0x20000-size)) continue;
            newPreset.size = quint8(size);
            qDebug() << "New preset : " << newPreset.gameName << newPreset.domain << newPreset.address << newPreset.size;
            presets[key].append(newPreset);
        }
        if (m_plateforms.size() == 1)
            on_platformComboBox_currentTextChanged(key);
    }
    return true;
}

MemoryPreset TrainingConfigDialog::currentPreset() const
{
    return m_currentPreset;
}

void TrainingConfigDialog::setPreset(const MemoryPreset preset)
{
    m_currentPreset = preset;
    if (!preset.size) m_currentPreset=presets.value(ui->platformComboBox->currentText()).value(0,MemoryPreset{});
    ui->gameComboBox->setCurrentIndex(-1);
    setLineEdit(m_currentPreset);
}

void TrainingConfigDialog::on_platformComboBox_currentTextChanged(const QString &plateform)
{
    ui->gameComboBox->clear();
    for (auto preset : presets[plateform])
    {
        ui->gameComboBox->addItem(preset.gameName);
    }
}

void    TrainingConfigDialog::setLineEdit(const MemoryPreset preset)
{
    ui->lineEdit->setText(preset.size ? QString("%1:%2:%3").arg(preset.domain).arg(preset.address,0,16).arg(preset.size) : QString());
    on_lineEdit_textEdited(ui->lineEdit->text());
}

void TrainingConfigDialog::on_gameComboBox_currentIndexChanged(int index)
{
    if (index<0 || index>=presets[ui->platformComboBox->currentText()].size()) return;
    m_currentPreset = presets[ui->platformComboBox->currentText()][index];
    setLineEdit(m_currentPreset);
}


void TrainingConfigDialog::on_lineEdit_textEdited(const QString &text)
{
    const bool valid=parseLineEdit(text);
    ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(valid);
    if (valid)
        ui->validLabel->setText(tr("Valid"));
}

bool TrainingConfigDialog::parseLineEdit(const QString& text)
{
    QStringList list = text.split(':');
    if (list.size() != 3)
    {
        ui->validLabel->setText(tr("Invalid format, missing some data"));
        return false;
    }
    bool    ok;
    QString domain = list.at(0);
    unsigned int address = list.at(1).toUInt(&ok, 16);
    if (!ok || domain!="WRAM" || address>=0x20000)
    {
        ui->validLabel->setText(tr("Invalid format for address"));
        return false;
    }
    unsigned int size = list.at(2).toUInt(&ok);
    if (!ok || size<1 || size>8 || address+size>0x20000)
    {
        ui->validLabel->setText(tr("Invalid format for size"));
        return false;
    }
    m_currentPreset.gameName = "Manual";
    m_currentPreset.domain = domain;
    m_currentPreset.address = address;
    m_currentPreset.size = size;
    return true;
}

void TrainingConfigDialog::accept()
{
    if (parseLineEdit(ui->lineEdit->text()))
        QDialog::accept();
}
