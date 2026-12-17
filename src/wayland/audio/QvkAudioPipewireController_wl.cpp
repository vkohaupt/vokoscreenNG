/* vokoscreenNG - A desktop recorder
 * Copyright (C) 2017-2026 Volker Kohaupt
 *
 * Author:
 *      Volker Kohaupt <vkohaupt@volkoh.de>
 *
 * This file is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * --End_License--
 */

#include "global.h"
#include "QvkAudioPipewireController_wl.h"
#include "QvkAudioPipewireSingle_wl.h"

#include <QString>
#include <QDebug>
#include <QCheckBox>
#include <QList>
#include <QToolButton>

QvkAudioPipewireController_wl::QvkAudioPipewireController_wl(Ui_formMainWindow_wl *ui_mainwindow)
{
    ui = ui_mainwindow;

    ui->verticalLayoutAudioDevices->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    vkAudioPipewireWatcher_wl = new QvkAudioPipewireWatcher_wl();
    connect(vkAudioPipewireWatcher_wl,
            &QvkAudioPipewireWatcher_wl::signal_audio_added_removed,
            this,
            [=](QString value){
        slot_pluggedInOutDevice(value);
    });
}


QvkAudioPipewireController_wl::~QvkAudioPipewireController_wl()
{
}


void QvkAudioPipewireController_wl::slot_audioDeviceSelected()
{
    bool value = false;
    QList<QCheckBox *> listCheckBox = ui->scrollAreaAudioDevice->findChildren<QCheckBox *>();
    for(int i = 0; i < listCheckBox.count(); i++){
        QCheckBox *checkBox = listCheckBox.at(i);
        if (checkBox->checkState() == Qt::Checked){
            value = true;
            break;
        }
    }
    emit signal_haveAudioDeviceSelected(value);
}


void QvkAudioPipewireController_wl::slot_pluggedInOutDevice(QString string)
{
    QString deviceID    = string.section(":::", 0, 0); // DeviceID
    QString description = string.section(":::", 1, 1); // Beschreibung
    QString type        = string.section(":::", 2, 2); // Microphone or speaker
    QString api         = string.section(":::", 3, 3); // alsa
    QString action      = string.section(":::", 4, 4); // Action: Added or removed
    QString device      = string.section(":::", 5, 5); // DeviceName
    Q_UNUSED(api)
    Q_UNUSED(type)

    if (deviceID == ""){
        qDebug().noquote() << global::nameOutput << "[Audio] DeviceID is empty -> return";
        return;
    }

    QvkAudioPipewireSingle_wl *vkAudioPipewireSingle_wl;
    if (action == "[Audio-device-added]"){
        qDebug().noquote() << global::nameOutput << "[Audio][Controller]"
                           << deviceID
                           << "Added:"
                           << description
                           << device;
        vkAudioPipewireSingle_wl = new QvkAudioPipewireSingle_wl();
        vkAudioPipewireSingle_wl->set_GUIui(ui);
        vkAudioPipewireSingle_wl->setObjectName("AudioPipewireSingle__" + deviceID);
        ui->verticalLayoutAudioDevices->addWidget(vkAudioPipewireSingle_wl);
        vkAudioPipewireSingle_wl->init(string);
        connect(vkAudioPipewireSingle_wl,
                &QvkAudioPipewireSingle_wl::signal_haveAudioDeviceSelected,
                this,
                [this](bool value){

            // ---------- Begin: Im Infobereich den Audiocodec anzeigen
            QList<QCheckBox *> listCheckBox = ui->scrollAreaAudioDevice->findChildren<QCheckBox *>();
            bool check = false;
            for(int x = 0; x < listCheckBox.count(); x++){
                QCheckBox *checkBox = listCheckBox.at(x);
                if (checkBox->isChecked() == true){
                    check = true;
                    break;
                }
            }

            // Label "labelInfoAudiocodec" ermitteln;
            if (check == true){
                ui->labelInfoAudiocodec->setText(ui->comboBoxAudioCodec->currentText());
            } else {
                ui->labelInfoAudiocodec->setText("");
            }
            // ---------- Ende: Im Infobereich den Audiocodec anzeigen

            ui->labelAudioCodec->setEnabled(value);
            ui->comboBoxAudioCodec->setEnabled(value);
            ui->checkBoxSeparatedAudioTracks->setEnabled(value);
            ui->toolButtonSeparatedAudioTracksReset->setEnabled(value);
        });
        connect(this,
                &QvkAudioPipewireController_wl::signal_haveAudioDeviceSelected,
                this,
                [=](bool value){
            ui->labelAudioCodec->setEnabled(value);
            ui->comboBoxAudioCodec->setEnabled(value);
            ui->checkBoxSeparatedAudioTracks->setEnabled(value);
            ui->toolButtonSeparatedAudioTracksReset->setEnabled(value);
        });
    }

    if (action == "[Audio-device-removed]"){
        // Audio Levelmeter ausschalten da das Programm sonst abstürtzt.
        QList<QToolButton *> list = ui->scrollAreaAudioDevice->findChildren<QToolButton *>();
        for(int i = 0; i < list.count(); i++){
            QToolButton *toolButton = list.at(i);
            if(toolButton->objectName().section("--", 1, 1) == device){
                if (toolButton->isChecked()){
                    toolButton->click();
                }
            }
        }

        QList<QvkAudioPipewireSingle_wl *> listQvkAudioPipewireSingle_wl = ui->scrollAreaAudioDevice->findChildren<QvkAudioPipewireSingle_wl *>();
        for(int i = 0; i < listQvkAudioPipewireSingle_wl.count(); i++){
            QvkAudioPipewireSingle_wl *vkAudioPipewireSingle_wl = listQvkAudioPipewireSingle_wl.at(i);
            if (vkAudioPipewireSingle_wl->objectName().section("__", 1, 1) == deviceID){
                vkAudioPipewireSingle_wl->vkAudioPipewireLevelMeter_wl->deleteLater();
                vkAudioPipewireSingle_wl->deleteLater();
                qDebug().noquote() << global::nameOutput << "[Audio][device removed]" << deviceID << description << device;
                break;
            }
        }
    }
    slot_audioDeviceSelected();
}
