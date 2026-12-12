/* vokoscreenNG - A desktop recorder
 * Copyright (C) 2017-2022 Volker Kohaupt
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

#include "QvkSystray_wl.h"
#include "global.h"

#include <QDebug>
#include <QAction>
#include <QMenu>
#include <QIcon>
#include <QCheckBox>

QvkSystray_wl::QvkSystray_wl(Ui_formMainWindow_wl *ui_mainwindow )
{
    ui = ui_mainwindow;
}


QvkSystray_wl::~QvkSystray_wl()
{
}


void QvkSystray_wl::init()
{
    QAction *titleAction = new QAction( this );
    titleAction->setIcon( QIcon( ":pictures/systray/systray.png" ) );
    titleAction->setText( global::name + " " + global::version );
    titleAction->setEnabled( false );

    startAction = new QAction( this );
    startAction->setIcon( QIcon( ":pictures/player/start.png" ) );
    startAction->setData( "Start" );

    stopAction = new QAction( this );
    stopAction->setIcon( QIcon( ":pictures/player/stop.png" ) );
    stopAction->setData( "Stop" );
    stopAction->setEnabled( false );

    pauseAction = new QAction( this );
    pauseAction->setIcon( QIcon( ":pictures/player/pause.png" ) );
    pauseAction->setData( "Pause" );
    pauseAction->setEnabled( false );

    continueAction = new QAction( this );
    continueAction->setIcon( QIcon( ":pictures/player/start.png" ) );
    continueAction->setData( "Continue" );
    continueAction->setEnabled( false );

    snapshotAction = new QAction( this );
    snapshotAction->setIcon( QIcon( ":pictures/systray/snapshot.png" ) );
    snapshotAction->setText( "Snapshot" );
    snapshotAction->setData( "Snapshot" );

    exitAction = new QAction( this );
    exitAction->setIcon( QIcon( ":pictures/systray/exit.png" ) );
    exitAction->setData( "Exit" );

    connect(ui->pushButtonStart_wl, &QPushButton::clicked, this, [=](){startAction->setDisabled(true);});
    connect(ui->pushButtonStart_wl, &QPushButton::clicked, this, [=](){stopAction->setDisabled(true);});
    connect(ui->pushButtonStart_wl, &QPushButton::clicked, this, [=](){pauseAction->setDisabled(true);});
    connect(ui->pushButtonStart_wl, &QPushButton::clicked, this, [=](){continueAction->setDisabled(true);});
    connect(ui->pushButtonStart_wl, &QPushButton::clicked, this, [=](){slot_setSystrayIcon();});

    connect(this, &QvkSystray_wl::signal_gstPipelineFinished, this, [=](){startAction->setEnabled(true);});
    connect(this, &QvkSystray_wl::signal_gstPipelineFinished, this, [=](){stopAction->setDisabled(true);});
    connect(this, &QvkSystray_wl::signal_gstPipelineFinished, this, [=](){pauseAction->setDisabled(true);});
    connect(this, &QvkSystray_wl::signal_gstPipelineFinished, this, [=](){continueAction->setDisabled(true);});
    connect(this, &QvkSystray_wl::signal_gstPipelineFinished, this, [=](){slot_setSystrayIcon();});

    connect(ui->pushButtonPause_wl, &QPushButton::clicked, this, [=](){startAction->setDisabled(true);});
    connect(ui->pushButtonPause_wl, &QPushButton::clicked, this, [=](){stopAction->setDisabled(true);});
    connect(ui->pushButtonPause_wl, &QPushButton::clicked, this, [=](){pauseAction->setDisabled(true);});
    connect(ui->pushButtonPause_wl, &QPushButton::clicked, this, [=](){continueAction->setEnabled(true);});
    connect(ui->pushButtonPause_wl, &QPushButton::clicked, this, [=](){slot_setPauseIcon();});

    connect(ui->pushButtonContinue_wl, &QPushButton::clicked, this, [=](){startAction->setDisabled(true);});
    connect(ui->pushButtonContinue_wl, &QPushButton::clicked, this, [=](){stopAction->setEnabled(true);});
    connect(ui->pushButtonContinue_wl, &QPushButton::clicked, this, [=](){pauseAction->setEnabled(true);});
    connect(ui->pushButtonContinue_wl, &QPushButton::clicked, this, [=](){continueAction->setDisabled(true);});
    connect(ui->pushButtonContinue_wl, &QPushButton::clicked, this, [=](){slot_setRecordIcon();});

    connect(startAction,    &QAction::triggered, this, [=](){ui->pushButtonStart_wl->click();});
    connect(stopAction,     &QAction::triggered, this, [=](){ui->pushButtonStop_wl->click();});
    connect(pauseAction,    &QAction::triggered, this, [=](){ui->pushButtonPause_wl->click();});
    connect(continueAction, &QAction::triggered, this, [=](){ui->pushButtonContinue_wl->click();});

    connect(snapshotAction, &QAction::triggered, this, [=](){ui->pushButtonSnapshot->click();});
    connect(exitAction,     &QAction::triggered, this, [=](){slot_hide();});

    menu = new QMenu();
    menu->addAction( titleAction );
    menu->addSeparator();
    menu->addAction( startAction );
    menu->addAction( stopAction );
    menu->addAction( pauseAction );
    menu->addAction( continueAction );
    menu->addSeparator();
    menu->addAction( snapshotAction );
    menu->addSeparator();
    menu->addAction( exitAction );

    setIcon( QIcon( ":/pictures/systray/systray.png" ) );
    setContextMenu ( menu );
    setToolTip( global::name );

    setMenuText();
}


void QvkSystray_wl::slot_gstPipelineFinished()
{
    emit signal_gstPipelineFinished();
}


void QvkSystray_wl::set_cameraAdded(QCheckBox *checkBoxOnOff)
{
    cameraAction = new QAction(this);
    cameraAction->setIcon(QIcon(":pictures/systray/camera.png"));
    cameraAction->setData(checkBoxOnOff->objectName());
    cameraAction->setCheckable(true);
    cameraAction->setEnabled(true);
    cameraAction->setText(checkBoxOnOff->text().left(30));

    // Vierten Seperator entfernen wenn Kamera hinzugefügt wird
    int counter = 0;
    QList<QAction *> listAction = menu->actions();
    for (int i = 0; i < listAction.count(); i++){
        QAction *action = listAction.at(i);
        if (action->isSeparator() == true){
            counter++;
            if (counter == 4){
                menu->removeAction(action);
            }
        }
    }

    menu->insertAction(exitAction, cameraAction);
    menu->insertAction(exitAction, menu->addSeparator());

    connect(cameraAction,
            &QAction::triggered,
            this,
            [=](bool bo){
        Q_UNUSED(bo)
        emit signal_cameraOnOff(checkBoxOnOff);
    });
}


void QvkSystray_wl::setMenuText()
{
    startAction->setText( tr( "Start" ) );
    stopAction->setText( tr( "Stop" ) );
    pauseAction->setText( tr( "Pause" ) );
    continueAction->setText( tr( "Continue" ) );
    exitAction->setText( tr( "Exit" ) );
}


void QvkSystray_wl::slot_hide()
{
    hide();
    emit signal_SystemtrayIsClose();
}


void QvkSystray_wl::slot_closeSystray()
{
    hide();
}


void QvkSystray_wl::slot_setRecordIcon()
{
    setIcon( QIcon( ":/pictures/systray/record.png" ) );
}


void QvkSystray_wl::slot_setSystrayIcon()
{
    setIcon( QIcon( ":/pictures/systray/systray.png" ) );
}


void QvkSystray_wl::slot_setPauseIcon()
{
    setIcon( QIcon( ":/pictures/systray/pause.png" ) );
}
