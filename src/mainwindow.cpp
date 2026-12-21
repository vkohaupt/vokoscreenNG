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

#include <QDebug>
#include <QDateTime>
#include <QStandardPaths>
#include <QDir>
#include <QFileDialog>
#include <QDesktopServices>
#include <QStringList>
#include <QLibraryInfo>
#include <QThread>
#include <QMessageBox>
#include <QStyleFactory>
#include <QAbstractItemView>
#include <QComboBox>
#include <QCheckBox>
#include <QList>
#include <QScreen>
#include <QGuiApplication>
#include <QtConcurrent/QtConcurrent>

#include "mainwindow.h"
#include "ui_formMainWindow.h"
#include "QvkInformation.h"
#include "global.h"
#include "QvkImageFromTabs.h"
#include "QvkDirDialog.h"
#include "QvkVirtual.h"
#include "QvkSnapshot.h"
#include "QvkPadsAndCaps.h"
#include "QvkSpezialCheckbox.h"
#include "QvkCameraOneController.h"

#ifdef Q_OS_UNIX
  #include "QvkScreenManager.h"
  #include "QvkComposite.h"
#endif

#ifdef Q_OS_WIN
  #include "QvkScreenManagerWindows.h"
#endif

QvkMainWindow::QvkMainWindow(QWidget *parent) : QMainWindow(parent),
                                                ui(new Ui::formMainWindow),
                                                vkWinInfo(new QvkWinInfo)
{
    bool bo = translator.load( QLocale::system().name(), ":/language" );
    if ( bo == true ) {
        QCoreApplication::installTranslator( &translator );
    }

    bo = qtTranslator.load( "qt_" + QLocale::system().name(), QLibraryInfo::path( QLibraryInfo::TranslationsPath ) );
    if ( bo == true ) {
        QCoreApplication::installTranslator( &qtTranslator );
    }

    ui->setupUi(this);

    // Inhalt von tab Video in Tab 1 verschieben und Tab Video ausblenden
    ui->verticalLayout_7->insertWidget( 4, ui->widget );
    ui->tabWidgetScreencast->removeTab(1);

    ui->frameVideoCodecx264->setVisible( false );
    ui->frameVideoCodecOpenh264->setVisible( false );
    ui->frameVideoCodecGIF->setVisible( false );

    oldPaletteDarkMode = qApp->palette();

    QFile fileCSS( ":/pictures/css/css.qss" );
    bo = fileCSS.open( QFile::ReadOnly | QFile::Text );
    if ( bo == false ) {
        qDebug().noquote() << global::nameOutput << "Can not open" << fileCSS.fileName();
    }

    QTextStream streamCSS( &fileCSS );
    qApp->setStyleSheet( streamCSS.readAll() );
    fileCSS.close();

    sliderScreencastCountDown = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_60->insertWidget( 1, sliderScreencastCountDown );
    sliderScreencastCountDown->setObjectName( "sliderScreencastCountDown" );
    sliderScreencastCountDown->setTracking( true );
    sliderScreencastCountDown->setMinimum( 0 );
    sliderScreencastCountDown->setMaximum( 30 );
    sliderScreencastCountDown->setValue( 0 );
    sliderScreencastCountDown->setPageStep( 1 );
    sliderScreencastCountDown->show();

    sliderFrames = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_33->insertWidget( 0, sliderFrames );
    sliderFrames->setObjectName( "sliderFrames" );
    sliderFrames->setTracking( true );
    sliderFrames->setMinimum( 10 );
    sliderFrames->setMaximum( 144 );
    sliderFrames->setValue( 25 );
    sliderFrames->show();

    sliderX264 = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_26->insertWidget( 1, sliderX264 );
    sliderX264->setObjectName( "sliderX264" );
    sliderX264->setTracking( true );
    sliderX264->setMinimum( 0 );
    sliderX264->setMaximum( 50 );
    sliderX264->setValue( 17 );
    sliderX264->show();

    sliderOpenh264 = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_openh264->insertWidget( 1, sliderOpenh264 );
    sliderOpenh264->setObjectName( "sliderOpenh264" );
    sliderOpenh264->setTracking( true );
    sliderOpenh264->setMinimum( 1 ); // we need minimum 1, with 0 we get wrong colors.
    sliderOpenh264->setMaximum( 51 );
    sliderOpenh264->setValue( 23 );
    sliderOpenh264->show();

    sliderLimitOfFreeDiskSpace = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_27->insertWidget( 2, sliderLimitOfFreeDiskSpace );
    sliderLimitOfFreeDiskSpace->setObjectName( "sliderLimitOfFreeDiskSpace" );
    sliderLimitOfFreeDiskSpace->setMinimum( 100 );
    sliderLimitOfFreeDiskSpace->setMaximum( 999 );
    sliderLimitOfFreeDiskSpace->setValue( 250 );
    sliderLimitOfFreeDiskSpace->show();

    sliderHour = new QvkSpezialSlider( Qt::Horizontal );
    ui->verticalLayout_14->addWidget( sliderHour );
    sliderHour->setObjectName( "sliderHour" );
    sliderHour->setMinimum( 0 );
    sliderHour->setMaximum( 23 );
    sliderHour->setValue( 0 );
    sliderHour->show();

    sliderMinute = new QvkSpezialSlider( Qt::Horizontal );
    ui->verticalLayout_14->addWidget( sliderMinute );
    sliderMinute->setObjectName( "sliderMinute" );
    sliderMinute->setMinimum( 0 );
    sliderMinute->setMaximum( 59 );
    sliderMinute->setValue( 0 );
    sliderMinute->show();

    sliderSecondWaitBeforeRecording = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_7->insertWidget( 1, sliderSecondWaitBeforeRecording );
    sliderSecondWaitBeforeRecording->setObjectName( "sliderSecondWaitBeforeRecording" );
    sliderSecondWaitBeforeRecording->setMinimum( 0 );
    sliderSecondWaitBeforeRecording->setMaximum( 3 );
    sliderSecondWaitBeforeRecording->setValue( 1 );
    sliderSecondWaitBeforeRecording->setPageStep( 1 );
    sliderSecondWaitBeforeRecording->show();

    sliderStopRecordingAfterHouers = new QvkSpezialSlider( Qt::Horizontal );
    ui->verticalLayout_29->addWidget( sliderStopRecordingAfterHouers );
    sliderStopRecordingAfterHouers->setObjectName( "sliderStopRecordingAfterHouers" );
    sliderStopRecordingAfterHouers->setMinimum( 0 );
    sliderStopRecordingAfterHouers->setMaximum( 99 );
    sliderStopRecordingAfterHouers->setValue( 0 );
    sliderStopRecordingAfterHouers->show();

    sliderStopRecordingAfterMinutes = new QvkSpezialSlider( Qt::Horizontal );
    ui->verticalLayout_29->addWidget( sliderStopRecordingAfterMinutes );
    sliderStopRecordingAfterMinutes->setObjectName( "sliderStopRecordingAfterMinutes" );
    sliderStopRecordingAfterMinutes->setMinimum( 0 );
    sliderStopRecordingAfterMinutes->setMaximum( 99 );
    sliderStopRecordingAfterMinutes->setValue( 0 );
    sliderStopRecordingAfterMinutes->show();

    sliderStopRecordingAfterSeconds = new QvkSpezialSlider( Qt::Horizontal );
    ui->verticalLayout_29->addWidget( sliderStopRecordingAfterSeconds );
    sliderStopRecordingAfterSeconds->setObjectName( "sliderStopRecordingAfterSeconds" );
    sliderStopRecordingAfterSeconds->setMinimum( 0 );
    sliderStopRecordingAfterSeconds->setMaximum( 99 );
    sliderStopRecordingAfterSeconds->setValue( 15 );
    sliderStopRecordingAfterSeconds->show();

    sliderWaitBeforeSnapshot = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_59->insertWidget( 1, sliderWaitBeforeSnapshot );
    sliderWaitBeforeSnapshot->setObjectName( "sliderWaitBeforeSnapshot" );
    sliderWaitBeforeSnapshot->setMinimum( 0 );
    sliderWaitBeforeSnapshot->setMaximum( 30 );
    sliderWaitBeforeSnapshot->setValue( 4 );
    sliderWaitBeforeSnapshot->setDecimalPoint( true );
    sliderWaitBeforeSnapshot->show();

    sliderGstDebugLevel = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_36->insertWidget( 1, sliderGstDebugLevel );
    sliderGstDebugLevel->setObjectName( "sliderGstDebugLevel" );
    sliderGstDebugLevel->setMinimum( 0 );
    sliderGstDebugLevel->setMaximum( 9 );
    sliderGstDebugLevel->setValue( 0 );
    sliderGstDebugLevel->setDecimalPoint( false );
    sliderGstDebugLevel->setEnabled( false );
    sliderGstDebugLevel->setPageStep( 1 );
    sliderGstDebugLevel->show();

    vkSpezialCheckboxDarkMode = new QvkSpezialCheckbox();
    connect( vkSpezialCheckboxDarkMode, SIGNAL( signal_clicked(bool) ), this, SLOT( slot_darkMode(bool) ) );
    vkSpezialCheckboxDarkMode->setObjectName( "spezialCheckboxDarkMode" );
    vkSpezialCheckboxDarkMode->setMinimumHeight( 28 );
    vkSpezialCheckboxDarkMode->set_colorChecked( QColor( QString ( "#3DAEE9" ) ) );
    vkSpezialCheckboxDarkMode->set_colorUnChecked( QColor( QString ( "#3DAEE9" ) ) );
    vkSpezialCheckboxDarkMode->set_waitBeforeTrigger( 100 );
    ui->horizontalLayout_darkMode->insertWidget( 1, vkSpezialCheckboxDarkMode );

    ui->comboBox_shortcut_start->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    ui->comboBox_shortcut_pause->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    ui->comboBox_shortcut_magnification->view()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    setWindowTitle( global::name + " " + global::version );
    QIcon icon( QString::fromUtf8( ":/pictures/logo/logo.png" ) );
    setWindowIcon( icon );

    vkMagnifierController = new QvkMagnifierController(ui);
    Q_UNUSED(vkMagnifierController);
    ui->label_magnifier_on_screen->setText( "" );

    vkPlayerController = new QvkPlayerController( ui );
    vkPlayerController->init();
    set_CornerWidget( ui->tabWidgetPlayer );

    vkHelp = new QvkHelp( ui );

    vkLicenses = new QvkLicenses( ui->pushButtonLicense );

    vkRegionChoise = new QvkRegionChoise(ui);
    vkComposite = new QvkComposite(this);
    connect(vkComposite,
            &QvkComposite::signal_compositeEnabled,
            this,
            [this](bool bo){
        vkRegionChoise->set_compositeEnabled(bo);
    });
    vkComposite->start_detect_compositeEnabled();

    vkCountdown = new QvkCountdown();
    vkCountdown->init();

    QvkVirtual *vkVirtual = new QvkVirtual();

    QvkInformation *vkInformation = new QvkInformation( this, ui, sliderScreencastCountDown, sliderSecondWaitBeforeRecording );
    connect( this, SIGNAL( signal_newVideoFilename(QString) ), vkInformation, SLOT( slot_newVideoFilename(QString) ) );

    vkLimitDiskFreeSpace = new QvkLimitDiskFreeSpace( ui, sliderLimitOfFreeDiskSpace );

    qDebug().noquote() << global::nameOutput << "Version:" << global::version;
    qDebug().noquote() << global::nameOutput << "Packageformat:" << get_stringPackageFormat();
    qDebug().noquote() << global::nameOutput << "Locale:" << QLocale::system().name();
    QDateTime dateTime = QDateTime::currentDateTime();
    qDebug().noquote() << global::nameOutput << "Log from:" << dateTime.toString( "yyyy-MM-dd hh:mm:ss" );
    QLocale locale;
    qDebug().noquote() << global::nameOutput << "Country:" << QLocale::territoryToString( locale.territory() );
    qDebug().noquote() << global::nameOutput << "Qt:" << qVersion();
    qDebug().noquote() << global::nameOutput << gst_version_string();
    qDebug().noquote() << global::nameOutput << "Virtual Maschine:" << vkVirtual->isVirtualMaschine();
    qDebug().noquote() << global::nameOutput << "Operating system:" << QSysInfo::prettyProductName();
    qDebug().noquote() << global::nameOutput << "KernelVersion:"  << QSysInfo::kernelVersion();
    qDebug().noquote() << global::nameOutput << "CPU Architecture:" << QSysInfo::currentCpuArchitecture();
    qDebug().noquote() << global::nameOutput << "Count CPU:" << QThread::idealThreadCount();
    qDebug().noquote() << global::nameOutput << global::name << "running as:" << QGuiApplication::platformName() << "client";
#ifdef Q_OS_UNIX
    qDebug().noquote() << global::nameOutput << global::name << "running on:" << qgetenv( "XDG_SESSION_TYPE" ).toLower();
#endif
    qDebug().noquote() << global::nameOutput << "Desktop:" << qgetenv( "XDG_CURRENT_DESKTOP" );
    qDebug().noquote() << global::nameOutput << "Icon-Theme:" << QIcon::themeName();
    qDebug().noquote() << global::nameOutput << "Styles:" << QApplication::style()->metaObject()->className();
    qDebug().noquote() << global::nameOutput << "ExecutablePath:     " << QCoreApplication::applicationDirPath();
    qDebug().noquote() << global::nameOutput << "Qt-PluginsPath:     " << QLibraryInfo::path( QLibraryInfo::PluginsPath );
    qDebug().noquote() << global::nameOutput << "Qt-TranslationsPath:" << QLibraryInfo::path( QLibraryInfo::TranslationsPath );
    qDebug().noquote() << global::nameOutput << "Qt-LibraryPath:     " << QLibraryInfo::path( QLibraryInfo::LibrariesPath );
    qDebug().noquote() << global::nameOutput << "Settings:" << vkSettings.getFileName();
    qDebug().noquote() << global::nameOutput << "Log:" << vkLogController->get_log_filePath();

    // Clear all settings if checkBoxResetAtNextStart is set
    QSettings setting( QSettings::IniFormat, QSettings::UserScope, global::name, global::name, nullptr );
    QList<QCheckBox *> listCheckBoxReset = ui->centralWidget->findChildren<QCheckBox *>();
    for ( int i = 0; i < listCheckBoxReset.count(); i++ ) {
        QCheckBox *checkBox = listCheckBoxReset.at(i);
        if ( ( checkBox->objectName() == "checkBoxResetAtNextStart" ) and
             ( setting.value( checkBox->objectName(), false ).toBool() == true ) )
        {
            setting.clear();
        }
    }
    qDebug().noquote() << global::nameOutput << "Default Videopath:" << QStandardPaths::writableLocation( QStandardPaths::MoviesLocation );
    if ( vkSettings.getVideoPath().isEmpty() == true ) {
        qDebug().noquote() << global::nameOutput << "User Videopath:" << QStandardPaths::writableLocation( QStandardPaths::MoviesLocation );;
    } else {
        qDebug().noquote() << global::nameOutput << "User Videopath:" << vkSettings.getVideoPath();
    }
    qDebug().noquote() << global::nameOutput << "Default Picturepath:" << QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );
    if ( vkSettings.getPicturePath().isEmpty() == true ) {
        qDebug().noquote() << global::nameOutput << "User Picturepath:" << QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );;
    } else {
        qDebug().noquote() << global::nameOutput << "User Picturepath:" << vkSettings.getPicturePath();
    }
    qDebug();

#ifdef Q_OS_UNIX
    get_distributions_info();
#endif

#ifdef Q_OS_WIN
    QByteArray GST_PLUGIN_PATH_1_0 = qgetenv( "GST_PLUGIN_PATH_1_0" );
    qDebug().noquote() << global::nameOutput << "GST_PLUGIN_PATH_1_0:"<< GST_PLUGIN_PATH_1_0;

    QByteArray PATH = qgetenv( "PATH" );
    qDebug().noquote() << global::nameOutput << "PATH:"<< PATH;

    QByteArray GST_REGISTRY_1_0 = qgetenv( "GST_REGISTRY_1_0" );
    qDebug().noquote() << global::nameOutput << "GST_REGISTRY_1_0:"<< GST_REGISTRY_1_0;
    qDebug();
#endif

    set_CornerWidget( ui->tabWidgetScreencast );

    // Sidebar
    connect( ui->toolButtonScreencast, &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(0); } );
    connect( ui->toolButtonCameraOne,  &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(1); } );
    connect( ui->toolButtonShowclick,  &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(2); } );
    connect( ui->toolButtonSnapshot,   &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(3); } );
    connect( ui->toolButtonShortcut,   &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(4); } );
    connect( ui->toolButtonPlayer,     &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(5); } );
    connect( ui->toolButtonLog,        &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(6);
        ui->pushButton_log_refresh->click();
    } );

    ui->tabWidgetSideBar->tabBar()->hide();
    ui->toolButtonScreencast->click();

    // Bar for start, stop etc.
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->pushButtonStart,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->pushButtonStop,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->pushButtonPause,       SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->pushButtonContinue,    SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->pushButtonPlay,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->radioButtonScreencastFullscreen, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), this, SLOT( slot_comboBoxScreencastScreenCountdown(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->radioButtonScreencastWindow,     SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->radioButtonScreencastArea,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->comboBoxScreencastScreen,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->labelScreencastCountdownText,    SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), sliderScreencastCountDown,           SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->scrollAreaAudioDevice,           SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->labelAudioCodec,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->comboBoxAudioCodec,    SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->labelFrames,           SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameFrames,           SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->labelFormat,           SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->comboBoxFormat,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->labelVideoCodec,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->comboBoxVideoCodec,    SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), this, SLOT( slot_IfStartAudioCodecWidgetsSetEnabled() ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameVideoCodecx264,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameVideoCodecOpenh264,   SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->checkBoxMouseCursorOnOff,SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameVideoPath,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameLimitOfFreeDiskSpace, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameStartTime,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->checkBoxStopRecordingAfter, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->frameStopRecordingAfter, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->checkBoxMinimizedWhenRecordingStarts, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->checkBoxShowInSystray, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), this,                      SLOT( slot_preStart() ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->comboBoxScreencastScreenArea, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStart, SIGNAL( clicked(bool) ), ui->toolButtonScreencastAreaReset, SLOT( setEnabled(bool) ) );

    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->pushButtonStop,        SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->pushButtonStart,       SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->pushButtonPause,       SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->pushButtonPlay,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->radioButtonScreencastFullscreen, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->radioButtonScreencastWindow,     SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->radioButtonScreencastArea,       SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->comboBoxScreencastScreen,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->labelScreencastCountdownText,    SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), sliderScreencastCountDown,           SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->scrollAreaAudioDevice,           SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->labelAudioCodec,       SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->comboBoxAudioCodec,    SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->labelFrames,           SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameFrames,           SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->labelFormat,           SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->comboBoxFormat,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->labelVideoCodec,       SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->comboBoxVideoCodec,    SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), this, SLOT( slot_IfStopAudioCodecWidgetsSetDisabled() ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameVideoCodecx264,      SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameVideoCodecOpenh264,  SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->checkBoxMouseCursorOnOff,SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameVideoPath,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameLimitOfFreeDiskSpace, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->frameStartTime,        SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->checkBoxStopRecordingAfter, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->checkBoxMinimizedWhenRecordingStarts, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->checkBoxShowInSystray, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), this,                      SLOT( slot_preStop() ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), this,                      SLOT( slot_Stop() ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->comboBoxScreencastScreenArea, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, SIGNAL( clicked(bool) ), ui->toolButtonScreencastAreaReset, SLOT( setDisabled(bool) ) );
    connect( ui->pushButtonStop, &QPushButton::clicked, this, [=]() {
        if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
            ui->comboBoxScreencastScreenArea->setDisabled( true );
        }
        if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
            ui->comboBoxScreencastScreenArea->setDisabled( true );
            ui->comboBoxScreencastScreen->setDisabled( true );
            ui->toolButtonScreencastAreaReset->setDisabled( true );
        }
        if ( ui->radioButtonScreencastArea->isChecked() == true ) {
            ui->comboBoxScreencastScreen->setDisabled( true );
        }
    } );

    connect( ui->pushButtonPause, SIGNAL( clicked(bool) ), this,                   SLOT( slot_Pause() ) );
    connect( ui->pushButtonPause, SIGNAL( clicked(bool) ), ui->pushButtonPause,    SLOT( hide() ) );
    connect( ui->pushButtonPause, SIGNAL( clicked(bool) ), ui->pushButtonContinue, SLOT( show() ) );
    connect( ui->pushButtonPause, SIGNAL( clicked(bool) ), ui->pushButtonStop,     SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonPause, SIGNAL( clicked(bool) ), ui->pushButtonContinue, SLOT( setDisabled(bool) ) );

    connect( ui->pushButtonContinue, SIGNAL( clicked(bool) ), this,                   SLOT( slot_Continue() ) );
    connect( ui->pushButtonContinue, SIGNAL( clicked(bool) ), ui->pushButtonContinue, SLOT( setEnabled(bool) ) );
    connect( ui->pushButtonContinue, SIGNAL( clicked(bool) ), ui->pushButtonContinue, SLOT( hide() ) );
    connect( ui->pushButtonContinue, SIGNAL( clicked(bool) ), ui->pushButtonPause,    SLOT( show() ) );
    connect( ui->pushButtonContinue, SIGNAL( clicked(bool) ), ui->pushButtonStop,     SLOT( setDisabled(bool) ) );
    ui->pushButtonContinue->hide();

    connect( ui->pushButtonPlay,   SIGNAL( clicked(bool) ), this,               SLOT( slot_Play() ) );
    connect( ui->pushButtonPlayer, SIGNAL( clicked(bool) ), vkPlayerController, SLOT( show() ) );

    connect( ui->pushButtonScreencastOpenfolder, SIGNAL( clicked(bool) ), this, SLOT(slot_FolderScreencast()));
    connect( ui->pushButtonSnapshotOpenfolder_2, SIGNAL( clicked(bool) ), this, SLOT(slot_FolderSnapshot()));
    connect( ui->pushButton_log_openfolder, SIGNAL( clicked(bool) ), this, SLOT( slot_logFolder() ) );

    connect(ui->pushButtonDonate, &QPushButton::clicked, this, [this](){
        QDesktopServices::openUrl(QUrl("https://linuxecke.volkoh.de/vokoscreen/vokoscreen-donate.html"));
    });

    // Tab 1 Screen
    connect( ui->radioButtonScreencastFullscreen, SIGNAL( toggled(bool) ), ui->toolButtonScreencastAreaReset, SLOT( setDisabled(bool) ) );
    connect( ui->radioButtonScreencastFullscreen, SIGNAL( toggled(bool) ), ui->comboBoxScreencastScreenArea, SLOT( setDisabled(bool) ) );

    connect( ui->radioButtonScreencastWindow, SIGNAL( toggled(bool) ), ui->comboBoxScreencastScreen, SLOT( setDisabled(bool) ) );
    connect( ui->radioButtonScreencastWindow, SIGNAL( toggled(bool) ), ui->comboBoxScreencastScreenArea, SLOT( setDisabled(bool) ) );
    connect( ui->radioButtonScreencastWindow, SIGNAL( toggled(bool) ), ui->toolButtonScreencastAreaReset, SLOT( setDisabled(bool) ) );

    connect( ui->radioButtonScreencastArea,   SIGNAL( toggled(bool) ), vkRegionChoise, SLOT( slot_init() ) );
    connect( ui->radioButtonScreencastArea,   SIGNAL( toggled(bool) ), vkRegionChoise, SLOT( setVisible(bool) ) );
    connect( ui->radioButtonScreencastArea,   SIGNAL( toggled(bool) ), ui->comboBoxScreencastScreen, SLOT( setDisabled(bool) ) );
    connect( ui->radioButtonScreencastArea,   SIGNAL( toggled(bool) ), ui->toolButtonScreencastAreaReset, SLOT( setEnabled(bool) ) );
    connect( ui->radioButtonScreencastArea,   SIGNAL( toggled(bool) ), ui->comboBoxScreencastScreenArea, SLOT( setEnabled(bool) ) );

    connect( ui->toolButtonScreencastAreaReset, SIGNAL( clicked(bool) ), vkRegionChoise, SLOT( slot_areaReset() ) );

    connect( ui->comboBoxScreencastScreen, SIGNAL( currentIndexChanged(int) ), this, SLOT( slot_setMaxFPS(int) ) );

    connect( ui->radioButtonScreencastWindow, SIGNAL( toggled(bool) ), this, SLOT( slot_disableShowclickHalo(bool) ) );

    // Tab 2 Audio and Videocodec
#ifdef Q_OS_WIN
    vkAudioWindowsController = new QvkAudioWindowsController(ui);
    connect(vkAudioWindowsController,
            &QvkAudioWindowsController::signal_haveAudioDeviceSelected,
            this, [=](bool bo){
                slot_haveAudioDeviceSelected(bo);
            });
#endif

#ifdef Q_OS_UNIX
    vkAudioController = new QvkAudioPipewireController(ui);
    connect(vkAudioController,
            &QvkAudioPipewireController::signal_haveAudioDeviceSelected,
            this, [=](bool bo){
                slot_haveAudioDeviceSelected(bo);
            });
#endif

    connect( ui->toolButtonFramesReset, SIGNAL( clicked(bool) ), this, SLOT( slot_framesReset() ) );

    connect( ui->comboBoxVideoCodec, SIGNAL( currentTextChanged(QString) ), this, SLOT( slot_videoCodecChanged(QString) ) );
    connect( ui->toolButtonx264Reset, SIGNAL( clicked(bool) ), this, SLOT( slot_x264Reset() ) );
    connect( ui->toolButtonOpenh264Reset, SIGNAL( clicked(bool) ), this, SLOT( slot_openh264Reset() ) );

    connect( ui->comboBoxFormat, SIGNAL( currentTextChanged(QString) ), this, SLOT( slot_currentTextChangedToGIF(QString) ) );

    // Tab 3 Time
    connect( ui->checkBoxStartTime, SIGNAL( toggled(bool) ), this, SLOT( slot_StartTimer(bool) ) );
    timerStartTimer = new QTimer();
    timerStartTimer->setTimerType( Qt::PreciseTimer );
    connect( timerStartTimer,       SIGNAL( timeout() ),           this,                SLOT( slot_startTime() ) );
    connect( ui->checkBoxStartTime, SIGNAL( clicked(bool) ),     ui->pushButtonStart, SLOT( setHidden(bool) ) );
    connect( ui->checkBoxStartTime, SIGNAL( clicked(bool) ),     ui->labelScreencastCountdownText,  SLOT( setDisabled(bool) ) );
    connect( ui->checkBoxStartTime, SIGNAL( clicked(bool) ),     sliderScreencastCountDown,         SLOT( setDisabled(bool) ) );

    connect( ui->checkBoxStopRecordingAfter, SIGNAL( toggled(bool) ), ui->frameStopRecordingAfter, SLOT( setEnabled(bool) ) );
    connect( timerStopRecordingAfter,        SIGNAL( timeout() ),       ui->pushButtonStop, SLOT( click() ) );

    // Tab 4 Misc
    videoFileSystemWatcher = new QFileSystemWatcher();
    connect( ui->toolButtonVideoPath, SIGNAL( clicked(bool) ),        this, SLOT( slot_newVideoPath() ) );
    connect( ui->lineEditVideoPath,   SIGNAL( textChanged(QString) ), this, SLOT( slot_videoFileSystemWatcherSetNewPath() ) );
    connect( ui->lineEditVideoPath,   SIGNAL( textChanged(QString) ), this, SLOT( slot_videoFileSystemWatcherSetButtons() ) );
    connect( videoFileSystemWatcher,  SIGNAL( directoryChanged(const QString&) ), this, SLOT( slot_videoFileSystemWatcherSetButtons() ) );
    ui->lineEditVideoPath->setText( QStandardPaths::writableLocation( QStandardPaths::MoviesLocation ) );
    connect( ui->checkBoxGstreamerDebugLevel, SIGNAL( toggled(bool) ), this, SLOT( slot_GstreamerDebugLevel(bool) ) );
    connect( ui->pushButtonGstreamerDebugLevel, SIGNAL( clicked(bool) ), this, SLOT( slot_GstreamerOpenFolder(bool) ) );
    connect( ui->checkBoxGstreamerDebugLevel, SIGNAL( clicked(bool) ), this, SLOT( slot_GstreamerDebugLevelDialog(bool) ) );

    // ***************** showClick *****************************
    vkShowClick = new QvkShowClick();
    vkShowClick->init( ui );
    set_CornerWidget( ui->tabWidgetShowClick );

    // ***************** Halo **********************************
    vkHalo = new QvkHalo();
    vkHalo->init( ui );

    // ***************** snapshot ******************************
    QvkSnapshot *vkSnapshot = new QvkSnapshot( this );
    vkSnapshot->init();
    set_CornerWidget( ui->tabWidgetSnapshot );

    // ***************** shortcut ******************************
    vkGlobalShortcut = new QvkGlobalShortcut( this, ui );
    set_CornerWidget( ui->tabWidgetShortcut );

    // *****************Begin Camera *********************************
    QvkCameraOneController *vkCameraOneController = new QvkCameraOneController(this, ui);
    set_CornerWidget(ui->tabWidgetCameraOne);
    // *****************End Camera ***********************************

    // *************** Systray **********************
    // Variable is_systemTrayAvailable ist im Header mit false vorbelegt
    // Zum testen braucht man folgende Zeile nur auskommentieren
    is_systemTrayAvailable = QSystemTrayIcon::isSystemTrayAvailable();
    vkSystray = new QvkSystray(ui);
    if (is_systemTrayAvailable == true){
        vkSystray->init();
        connect(vkSystray, &QSystemTrayIcon::activated, this, [=](){
            if(isHidden() == false){
                show(); hide();
            }else{
                show();
            }
        });
        connect(vkSystray,
                &QvkSystray::signal_SystemtrayIsClose,
                this, [=](){
            close();
        });
        connect(ui->checkBoxShowInSystray,
                &QCheckBox::clicked,
                vkSystray,
                [=](bool value){
            vkSystray->setVisible(value);
        });
        connect(vkGlobalShortcut,
                &QvkGlobalShortcut::signal_shortcutSystray,
                vkSystray,
                [=](QString device, QString shortcut){
            vkSystray->slot_shortcutSystray(device, shortcut);
        });
        // Camera added
        // OK Funktioniert
        connect(vkCameraOneController,
                &QvkCameraOneController::signal_forSystrayCameraAdded,
                vkSystray,
                [=](QCheckBox *checkBox){
            vkSystray->slot_cameraAdded(checkBox);
        });
        // Bereits eingelesene Cameras an Systray senden
        // OK Funktioniert
        QList<QCheckBox *> listCheckBox = ui->centralWidget->findChildren<QCheckBox *>();
        for (int i = 0; i < listCheckBox.count(); i++){
            QCheckBox *checkBox = listCheckBox.at(i);
            if (checkBox->objectName().contains("checkBoxCameraOneOnOff_")){
                vkSystray->slot_cameraAdded(checkBox);
            }
        }
        // Camera removed
        // OK Funktioniert
        connect(vkCameraOneController,
                &QvkCameraOneController::signal_forSystrayCameraRemoved,
                vkSystray,
                [=](QCheckBox *checkBox){
            vkSystray->slot_cameraRemoved(checkBox);
        });
    }

    // Tab 5 Available muxer, encoder etc.
    QIcon iconAvailable( QString::fromUtf8( ":/pictures/screencast/accept.png" ) );
    QSize size = iconAvailable.actualSize( QSize( 16, 16 ), QIcon::Normal, QIcon::On );
    ui->labelAvalible->setPixmap( iconAvailable.pixmap( size, QIcon::Normal, QIcon::On ));

    QIcon iconNotAvailable( QString::fromUtf8( ":/pictures/screencast/missing.png" ) );
    ui->labelNotAvailable->setPixmap( iconNotAvailable.pixmap( size, QIcon::Normal, QIcon::On ));
    // End Tabs

    // Close GUI
    connect( this,      SIGNAL( signal_close() ),       ui->pushButtonContinue, SLOT( click() ) );
    connect( this,      SIGNAL( signal_close() ),       ui->pushButtonStop,     SLOT( click() ) );
    connect( this,      SIGNAL( signal_close() ),       vkHelp,                 SLOT( slot_cleanUp() ) );
    connect( this,      SIGNAL( signal_close() ),       vkHelp->vkLocale,       SLOT( slot_cleanUp() ) );
    connect( this,      SIGNAL( signal_close() ),       vkHelp,                 SLOT( close() ) );
    connect( this,      SIGNAL( signal_close() ),       vkLicenses,             SLOT( close() ) );
    connect( this,      SIGNAL( signal_close() ),       vkPlayerController,     SLOT( close() ) );
    connect( this,      SIGNAL( signal_close() ),       vkRegionChoise,         SLOT( close() ) );
    connect( this,      SIGNAL( signal_close() ),       vkSystray,              SLOT( slot_closeSystray() ) );

    VK_gst_Elements_available();
    vkContainerController = new QvkContainerController( ui );
    vkContainerController->init(QSysInfo::prettyProductName().contains("Flatpak"));

#ifdef Q_OS_UNIX
    QvkScreenManager *screenManager = new QvkScreenManager( this );
    // Fullscreen
    connect( screenManager, SIGNAL( signal_clear_widget() ),                          ui->comboBoxScreencastScreen, SLOT( clear() ) );
    connect( screenManager, SIGNAL( signal_screen_count_changed(QString,QString) ), this, SLOT( slot_screenCountChanged(QString,QString) ) );
    // Area
    connect( screenManager, SIGNAL( signal_clear_widget() ),                          ui->comboBoxScreencastScreenArea, SLOT( clear() ) );
    connect( screenManager, SIGNAL( signal_screen_count_changed(QString,QString) ), this,                             SLOT( slot_screenCountChangedArea(QString,QString) ) );
    connect( ui->comboBoxScreencastScreenArea, SIGNAL( currentIndexChanged(int) ),   vkRegionChoise, SLOT( slot_init() ) );
    screenManager->init();
#endif

#ifdef Q_OS_WIN
    qDebug();
    QvkScreenManagerWindows *screenManagerWindows = new QvkScreenManagerWindows( this );
    for ( int i = 0; i < screenManagerWindows->get_screen_structure().count(); i++ ) {
        QStringList list = screenManagerWindows->get_screen_structure().at(i).split(",");
        for ( int i = 0; i < list.count(); i++ ) {
            if ( !list.at(i).isEmpty() ) {
                qDebug().noquote() << global::nameOutput << list.at(i);
            } else {
                qDebug();
            }
        }
    }

    connect( ui->comboBoxScreencastScreenArea, SIGNAL( currentIndexChanged(int) ), vkRegionChoise, SLOT( slot_init() ) );

    QStringList allScreenDevices = screenManagerWindows->get_all_screen_devices();
    for( int i = 0; i < allScreenDevices.count(); i++ ) {
        QString name = allScreenDevices.at(i).section( ":::", 0, 0 );
        QString handle = allScreenDevices.at(i).section( ":::", 1, 1 );
        QString width = allScreenDevices.at(i).section( ":::", 2, 2 );
        QString height = allScreenDevices.at(i).section( ":::", 3, 3 );
        ui->comboBoxScreencastScreen->addItem( name + " : " + width + " x " + height, handle );
        ui->comboBoxScreencastScreenArea->addItem( name + " : " + width + " x " + height, handle );
    }
#endif

    // *****************Begin Log *********************************
    set_CornerWidget( ui->tabWidgetLog );
    // *****************End Log ***********************************

    QDir dirLanguage( ":/language", "*.qm" );
    QStringList listLanguage;
    listLanguage.append( "en" );
    listLanguage.append( dirLanguage.entryList() );
    QStringList sortList;
    QString string_xy_XY;
    for ( int x=0; x < listLanguage.count(); x++ ) {
        // .qm remove
        if ( listLanguage.at(x).contains( "." ) == true ) {
            string_xy_XY = listLanguage.at(x).chopped(3);
        } else {
            string_xy_XY = listLanguage.at(x);
        }
        QLocale locale_xy_XY( string_xy_XY );
        QString language = QLocale::languageToString( locale_xy_XY.language() );
        QString country = QLocale::territoryToString( locale_xy_XY.territory() );
        QString string = language + "  " + "( " + country + " )" + "  " + "( " + string_xy_XY + " )";
        sortList << string;
    }
    sortList.sort();
    for ( int x=0; x < sortList.count(); x++ ) {
        QString language = sortList.at(x).section( "  ", 2, 2 );
        language = language.replace( "(", "" );
        language = language.replace( ")", "" );
        language = language.trimmed();
        ui->comboBoxLanguage->addItem( sortList.at(x), language );
    }
    connect( ui->comboBoxLanguage, SIGNAL( currentIndexChanged(int) ), this, SLOT( slot_languageChanged(int) ) );

#ifdef Q_OS_WIN
    vkCiscoOpenh264Controller = new QvkCiscoOpenh264Controller( vkSettings.getOpenh264ProfilePathWithFilename(), ui );
    vkCiscoOpenh264Controller->showWaitDialog();
    vkCiscoOpenh264Controller->init();
    connect(vkCiscoOpenh264Controller, &QvkCiscoOpenh264Controller::signal_cisco_on_off, this, [=](){
        vkContainerController->set_available_muxer_in_ComboBox();
    });
#endif

#ifdef Q_OS_UNIX
    ui->line_cisco->hide();
    ui->frame_cisco->hide();
#endif

    vkSettings.readAll( ui, this );
    vkSettings.readAreaScreencast( vkRegionChoise );
    vkSettings.readPlayerPathOpenFile( 0, vkPlayerController );

    vkSettings.readHaloColor( vkHalo );
    vkSettings.readShowclickColor( vkShowClick );

    vkGlobalShortcut->slot_checkbox_shortcut_start_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_pause_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_magnification_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_camera_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_showclick_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_halo_clicked( true );
    vkGlobalShortcut->slot_checkbox_shortcut_snapshot_clicked( true );

    new QvkImageFromTabs( this );

    is_videoFolderExists_and_haveWritePermission();

    openh264ProfileTest = false;
    if ( openh264ProfileTest == true ) {
        QvkPadsAndCaps *vkPadsAndCaps = new QvkPadsAndCaps;
        connect( vkPadsAndCaps, SIGNAL( signal_openh264encProfile(QStringList) ), this, SLOT( slot_comboBoxOpenh264Profile(QStringList) ) );
        vkPadsAndCaps->pad_profile();
    } else {
        ui->label_61->setVisible( false );
        ui->comboBox_openh264_profile->setVisible( false );
    }

    QString localeName = QLocale::system().name() + ".qm";
    QString localeCountry = QLocale::territoryToString( locale.territory() );
    QDir dir( ":/language", "*.qm" );
    QStringList list = dir.entryList();
    if ( list.contains( localeName ) == false ) {
        QPalette palette;
        palette.setColor( QPalette::Window, Qt::white );
        palette.setColor( QPalette::WindowText, Qt::red );
        ui->label_translate->setAutoFillBackground( true );
        ui->label_translate->setPalette( palette );

        QString transifex = "<a href='https://app.transifex.com/vkohaupt/vokoscreen/'>Transifex</a>";
        ui->label_translate->setText( "<p align=center>For<b> " + localeCountry + "</b> is the language <b> " + localeName.replace( ".qm", "" ) + " </b> not 100% translated.<br>" \
                                      "Please help to translate your language on <b>" + transifex + "</b></p>");
    } else {
        ui->label_translate->hide();
    }

    // Begin Profiles
    ui->comboBoxProfile->addItem( Profile_None );

    connect( ui->pushButtonProfileNew,    SIGNAL( clicked(bool) ),            this, SLOT( slot_profileNew(bool) ) );
    connect( ui->pushButtonProfileSave,   SIGNAL( clicked(bool) ),            this, SLOT( slot_profileSave(bool) ) );
    connect( ui->pushButtonProfileDelete, SIGNAL( clicked(bool) ),            this, SLOT( slot_profileDelete(bool) ) );
    connect( ui->comboBoxProfile,         SIGNAL( currentIndexChanged(int) ), this, SLOT( slot_profileLoad(int) ) );

    // Jede childGroup ist ein Profil und wird aus der profiles.ini ausgelesen und in der Combobox eingetragen
    QSettings profileSettings( QSettings::IniFormat, QSettings::UserScope, global::name, "profiles", nullptr );
    QStringList stringList = profileSettings.childGroups();
    ui->comboBoxProfile->addItems( stringList );

    // Nun wird aus der vokoscreenNG.ini der abgespeicherte Profilname ausgelesen und das Profil geladen.
    QSettings settings( QSettings::IniFormat, QSettings::UserScope, global::name, global::name, nullptr );
    QString profil = settings.value( "comboBoxProfile" ).toString();
    QList<QComboBox *> listComboBox = ui->centralWidget->findChildren<QComboBox *>( "comboBoxProfile" );
    QComboBox *comboBox = listComboBox.at(0);
    int index = comboBox->findText( profil );
    if ( index != -1 ) {
        comboBox->setCurrentIndex( index );
    }
    // End Profiles

    connect( ui->pushButton_log_refresh, SIGNAL( clicked(bool) ), this, SLOT( slot_log_refresh() ) );
}


QvkMainWindow::~QvkMainWindow()
{
    delete ui;
}

void QvkMainWindow::get_distributions_info()
{
    QStringList list;
    list.append("/run/host/os-release");
    list.append("/run/host/etc/os-release");
    list.append("/etc/os-release");

    for (int x = 0; x < list.count(); x++){
        QFile file(list.at(x));
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qDebug().noquote() << global::nameOutput << "Read:" << list.at(x);
            QTextStream in(&file);
            in.setEncoding(QStringConverter::Utf8);
            while (!in.atEnd()) {
                QString line = in.readLine();
                qDebug().noquote() << global::nameOutput << line;
            }
            file.close();
        }
    }
    qDebug();
}


void QvkMainWindow::slot_log_refresh()
{
    QFile file(vkLogController->get_log_filePath());
    bool bo = file.open(QIODevice::ReadOnly);
    if(bo == false){
        qDebug().noquote() << global::nameOutput << "Can not open" << file.fileName();
    }

    QTextStream in(&file);
    ui->textBrowser->clear();
    while(in.atEnd() == false){
        QString string = in.readLine();
        if(string.contains(" - ")){
            ui->textBrowser->setTextColor(Qt::red);
        }else{
            ui->textBrowser->setTextColor(Qt::black);
        }
        ui->textBrowser->append(string);
    }
    file.close();
}


void QvkMainWindow::slot_profileSave( bool bo )
{
    Q_UNUSED(bo)
    QString profileName = ui->comboBoxProfile->currentText();
    if ( profileName == Profile_None ) {
        return;
    }

    QSettings profileSettings( QSettings::IniFormat, QSettings::UserScope, global::name, "profiles", nullptr );
    profileSettings.beginGroup( profileName );

    QList<QToolButton *> listToolButton = ui->centralWidget->findChildren<QToolButton *>();
    for ( int i = 0; i < listToolButton.count(); i++ ) {
        QToolButton *toolButton = listToolButton.at(i);
        profileSettings.setValue( toolButton->objectName(), toolButton->isChecked() );
    }

    QList<QCheckBox *> listCheckBox = ui->centralWidget->findChildren<QCheckBox *>();
    for ( int i = 0; i < listCheckBox.count(); i++ ) {
        QCheckBox *checkBox = listCheckBox.at(i);
        profileSettings.setValue( checkBox->objectName(), checkBox->isChecked() );
    }

    QList<QvkSpezialCheckbox *> listSpezialCheckbox = ui->centralWidget->findChildren<QvkSpezialCheckbox *>();
    for ( int i = 0; i < listSpezialCheckbox.count(); i++ ) {
        QvkSpezialCheckbox *spezialCheckbox = listSpezialCheckbox.at(i);
        profileSettings.setValue( spezialCheckbox->objectName(), spezialCheckbox->isChecked() );
    }

    QList<QRadioButton *> listRadioButton = ui->centralWidget->findChildren<QRadioButton *>();
    for ( int i = 0; i < listRadioButton.count(); i++ ) {
        QRadioButton *radioButton = listRadioButton.at(i);
        profileSettings.setValue( radioButton->objectName(), radioButton->isChecked() );
    }

    QList<QvkSpezialSlider *> vkSpezialSlider = ui->centralWidget->findChildren<QvkSpezialSlider *>();
    for ( int i = 0; i < vkSpezialSlider.count(); i++ ) {
        QvkSpezialSlider *spezialSlider = vkSpezialSlider.at(i);
        profileSettings.setValue( spezialSlider->objectName(), spezialSlider->value() );
    }

    QList<QComboBox *> listComboBox = ui->centralWidget->findChildren<QComboBox *>();
    for ( int i = 0; i < listComboBox.count(); i++ ) {
        QComboBox *comboBox = listComboBox.at(i);
        if ( comboBox->objectName() != "comboBoxProfile" ) {
            profileSettings.setValue( comboBox->objectName(), comboBox->currentText() );
        }
    }

    profileSettings.endGroup();
}


void QvkMainWindow::slot_profileLoad( int index )
{
    Q_UNUSED(index)
    QString profileName = ui->comboBoxProfile->currentText();
    if ( profileName == Profile_None ) {
        set_ToolButtonEnableDisable();
        return;
    }

    QSettings profileSettings( QSettings::IniFormat, QSettings::UserScope, global::name, "profiles", nullptr );
    profileSettings.beginGroup( profileName );

    QList<QToolButton *> listToolButton = ui->centralWidget->findChildren<QToolButton *>();
    for ( int i = 0; i < listToolButton.count(); i++ ) {
        QToolButton *toolButton = listToolButton.at(i);
        QString value = profileSettings.value( toolButton->objectName() ).toString();
        if ( value == "true" ) {
            toolButton->click();
        }
    }

    QList<QCheckBox *> listCheckBox = ui->centralWidget->findChildren<QCheckBox *>();
    for ( int i = 0; i < listCheckBox.count(); i++ ) {
        QCheckBox *checkBox = listCheckBox.at(i);
        if ( checkBox->objectName() != "checkBoxGstreamerDebugLevel" ) {
            if ( checkBox->objectName() != "checkBoxStopRecordingAfter" ) {
                if ( checkBox->objectName() != "checkBoxStartTime" ) {
                    bool value = profileSettings.value( checkBox->objectName() ).toBool();
                    if ( checkBox->isChecked() == value ) {
                        // make nothing
                    } else {
                        checkBox->click();
                    }
                }
            }
        }
    }

    QList<QvkSpezialCheckbox *> listSpezialCheckbox = ui->centralWidget->findChildren<QvkSpezialCheckbox *>();
    for ( int i = 0; i < listSpezialCheckbox.count(); i++ ) {
        QvkSpezialCheckbox *spezialCheckbox = listSpezialCheckbox.at(i);
        bool value = profileSettings.value( spezialCheckbox->objectName() ).toBool();
        if ( spezialCheckbox->isChecked() == value ) {
            // make nothing
        } else {
            spezialCheckbox->slot_click();
        }
    }

    QList<QRadioButton *> listRadioButton = ui->centralWidget->findChildren<QRadioButton *>();
    for ( int i = 0; i < listRadioButton.count(); i++ ) {
        QRadioButton *radioButton = listRadioButton.at(i);
        bool value = profileSettings.value( radioButton->objectName() ).toBool();
        if ( radioButton->isChecked() == value ) {
            // make nothing
        } else {
            radioButton->click();
        }
    }

    QList<QvkSpezialSlider *> listSpezialSlider = ui->centralWidget->findChildren<QvkSpezialSlider *>();
    for ( int i = 0; i < listSpezialSlider.count(); i++ ) {
        QvkSpezialSlider *spezialSlider = listSpezialSlider.at(i);
        int value = profileSettings.value( spezialSlider->objectName() ).toInt();
        spezialSlider->setValue( value );
    }

    QList<QComboBox *> listComboBox = ui->centralWidget->findChildren<QComboBox *>();
    for ( int i = 0; i < listComboBox.count(); i++ ) {
        QComboBox *comboBox = listComboBox.at(i);
        if ( comboBox->objectName() != "comboBoxProfile" ) {
            QString value = profileSettings.value( comboBox->objectName() ).toString();
            int index = comboBox->findText( value );
            if ( index != -1 ) {
                comboBox->setCurrentIndex( index );
            }
        }
    }

    profileSettings.endGroup();

    set_ToolButtonEnableDisable();
}


void QvkMainWindow::slot_profileDelete( bool bo ) {
    Q_UNUSED(bo)
    QString profileName = ui->comboBoxProfile->currentText();
    if ( profileName == Profile_None ) {
        return;
    }

    QSettings profileSettings( QSettings::IniFormat, QSettings::UserScope, global::name, "profiles", nullptr );
    profileSettings.remove( profileName );

    int index = ui->comboBoxProfile->findText( profileName );
    ui->comboBoxProfile->removeItem( index );

    set_ToolButtonEnableDisable();
}


#include <QInputDialog>
void QvkMainWindow::slot_profileNew( bool bo )
{
    Q_UNUSED(bo)
    bool ok;
    QString profileName = QInputDialog::getText(this,
                                         "Input new profile name",
                                         "Profile name:",
                                         QLineEdit::Normal,
                                         "",
                                         &ok);
    if ( ok && !profileName.isEmpty() ) {
        ui->comboBoxProfile->blockSignals( true );
          ui->comboBoxProfile->addItem( profileName );
          int index = ui->comboBoxProfile->findText( profileName );
          ui->comboBoxProfile->setCurrentIndex( index );
          slot_profileSave( true );
        ui->comboBoxProfile->blockSignals( false );
        set_ToolButtonEnableDisable();
    }
}


void QvkMainWindow::set_ToolButtonEnableDisable() {
    if ( ui->comboBoxProfile->currentText() == Profile_None ) {
        ui->pushButtonProfileDelete->setEnabled( false );
        ui->pushButtonProfileSave->setEnabled( false );
    }

    if ( ui->comboBoxProfile->currentText() != Profile_None ) {
        ui->pushButtonProfileDelete->setEnabled( true );
        ui->pushButtonProfileSave->setEnabled( true );
    }
}


void QvkMainWindow::closeEvent( QCloseEvent *event )
{
    Q_UNUSED(event);

    qDebug();
    qDebug().noquote() << global::nameOutput << "QvkMainWindow::closeEvent Begin close";

#ifdef Q_OS_WIN
    if ( vkCiscoOpenh264Controller->isShowCiscoFinishDialog == false )
    {
#endif

        vkSettings.saveAll( ui, this, false );
        vkSettings.saveAreaScreencast( vkRegionChoise->getXRecordArea() / vkRegionChoise->screen->devicePixelRatio(),
                                       vkRegionChoise->getYRecordArea() / vkRegionChoise->screen->devicePixelRatio(),
                                       vkRegionChoise->getWidth() / vkRegionChoise->screen->devicePixelRatio(),
                                       vkRegionChoise->getHeight() / vkRegionChoise->screen->devicePixelRatio()
                                     );
        vkSettings.savePlayerPathOpenFile( vkPlayerController->pathOpenFile );
        vkSettings.saveHaloColor( vkHalo->vkHaloPreviewWidget->getColor() );
        vkSettings.saveShowclickColor( vkShowClick->vkPreviewWidget->getColor() );

#ifdef Q_OS_WIN
    }
#endif

    if ( vkShowClick->vkSpezialCheckbox->isChecked() == true ) {
        emit vkShowClick->vkSpezialCheckbox->signal_clicked( false );
    }

    emit signal_close();

#ifdef Q_OS_UNIX
    vkHalo->vkHaloWindow->close();
    vkMagnifierController->vkMagnifier->close();
#endif

    qDebug().noquote() << global::nameOutput << "QvkMainWindow::closeEvent End close";
}


void QvkMainWindow::slot_darkMode( bool bo )
{
    QWidgetList widgetList = QApplication::allWidgets();
    if ( bo == true ) {
        QPalette newPalette;
        newPalette.setColor(QPalette::Window,          QColor( 37,  37,  37));
        newPalette.setColor(QPalette::WindowText,      QColor(212, 212, 212));
        newPalette.setColor(QPalette::Base,            QColor( 60,  60,  60));
        newPalette.setColor(QPalette::AlternateBase,   QColor( 45,  45,  45));
        newPalette.setColor(QPalette::PlaceholderText, QColor(127, 127, 127));
        newPalette.setColor(QPalette::Text,            QColor(212, 212, 212));
        newPalette.setColor(QPalette::Button,          QColor( 45,  45,  45));
        newPalette.setColor(QPalette::ButtonText,      QColor(212, 212, 212));
        newPalette.setColor(QPalette::BrightText,      QColor(240, 240, 240));
        newPalette.setColor(QPalette::Highlight,       QColor( 38,  79, 120));
        newPalette.setColor(QPalette::HighlightedText, QColor(240, 240, 240));

        newPalette.setColor(QPalette::Light,           QColor( 60,  60,  60));
        newPalette.setColor(QPalette::Midlight,        QColor( 52,  52,  52));
        newPalette.setColor(QPalette::Dark,            QColor( 30,  30,  30));
        newPalette.setColor(QPalette::Mid,             QColor( 37,  37,  37));
        newPalette.setColor(QPalette::Shadow,          QColor( 0,    0,   0));

        newPalette.setColor(QPalette::Disabled, QPalette::Text,       QColor(127, 127, 127));
        newPalette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(127, 127, 127));

        for ( int i=0; i < widgetList.count(); i++ ) {
            widgetList.at(i)->setPalette( newPalette );
        }
    } else {
        for ( int i=0; i < widgetList.count(); i++ ) {
            widgetList.at(i)->setPalette( oldPaletteDarkMode );
        }
    }
}


// Language is changed from combobox
void QvkMainWindow::slot_languageChanged( int )
{
    QCoreApplication::removeTranslator( &translator );
    QCoreApplication::removeTranslator( &qtTranslator );

    QString language = ui->comboBoxLanguage->currentData().toString();
    QString path( ":/language/" );
    if ( translator.load( path + language + ".qm" ) ) {
        // GUI
        QCoreApplication::installTranslator( &translator );
        qDebug().noquote() << global::nameOutput << "Language changed to:" << ui->comboBoxLanguage->currentText() << path + language + ".qm";
    } else {
        QCoreApplication::installTranslator( &translator );
        qDebug().noquote() << global::nameOutput << "Faild to load language:" << ui->comboBoxLanguage->currentText() << path + language + ".qm" << "Set default language";
    }

    // Dialog
    bool bo = qtTranslator.load( "qt_" + language, QLibraryInfo::path( QLibraryInfo::TranslationsPath ) );
    if ( bo == true ) {
        QCoreApplication::installTranslator( &qtTranslator );
    }
}


void QvkMainWindow::changeEvent( QEvent *event )
{
    if ( event->type() == QEvent::LanguageChange ) {
        ui->retranslateUi(this);

        ui->labelSourcecodeUrl->setText( "<a style=color:#3daee9 href='https://github.com/vkohaupt/vokoscreenNG'>" + tr( "Sourcecode" ) + "</a>" );
        ui->labelWebSiteUrl->setText( "<a style=color:#3daee9; href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen.html'>" + tr( "Homepage" ) + "</a>" );
        ui->labelLanguageUrl->setText( "<a style=color:#3daee9; href='https://app.transifex.com/vkohaupt/vokoscreen/'>" + tr( "Translations" ) + "</a>" );
        ui->labelDonateUrl->setText( "<a style=color:#3daee9; href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen-donate.html'>" + tr( "Donate" ) + "</a>" );

        vkPlayerController->ui->retranslateUi( vkPlayerController );
        vkLicenses->ui->retranslateUi( vkLicenses );
        vkHelp->uiHelp->retranslateUi( vkHelp );
        if (is_systemTrayAvailable == true){
            vkSystray->setMenuText();
        }
    } else {
        QWidget::changeEvent(event);
    }
}


void QvkMainWindow::slot_currentTextChangedToGIF( QString value )
{
    if ( value == "gif" ) {
        if (  VK_getSelectedAudioDevice().count() >= 1 ) {
            QList<QCheckBox *> listQCheckBox = ui->scrollAreaWidgetContentsAudioDevices->findChildren<QCheckBox *>();
            for ( int i = 0; i < listQCheckBox.count(); i++ ) {
                if ( listQCheckBox.at(i)->checkState() == Qt::Checked ) {
                    listQCheckBox.at(i)->click();
                }
            }
        }
        ui->scrollAreaWidgetContentsAudioDevices->setEnabled( false );
    } else {
        ui->scrollAreaWidgetContentsAudioDevices->setEnabled( true );
    }
}


void QvkMainWindow::slot_disableShowclickHalo( bool bo )
{
    QIcon myIcon( ":/pictures/showClick/vokoShowClick.png" );

    if ( vkShowClick->vkSpezialCheckbox->isChecked() == true ) {
        vkShowClick->vkSpezialCheckbox->slot_click();
    }

    if ( vkHalo->vkSpezialCheckbox->isChecked() == true ) {
        vkHalo->vkSpezialCheckbox->slot_click();
    }

    if ( bo == true  ) {
        ui->toolButtonShowclick->setEnabled( false );
        QSize size = ui->tabWidgetShowClick->iconSize();
        QPixmap workPixmap( myIcon.pixmap( size ) );
        QPainter painter;
        QPen pen;
        painter.begin( &workPixmap );
        pen.setColor( QString( "#3daee9" ) );
        pen.setWidth( 2 );
        painter.setPen( pen );
        painter.drawLine ( 5, 5, size.width()-5, size.height()-5 );
        painter.drawLine ( 5, size.height()-5, size.width()-5, 5 );
        painter.end();
        ui->toolButtonShowclick->setIcon( workPixmap );
    } else {
        ui->toolButtonShowclick->setEnabled( true );
        ui->toolButtonShowclick->setIcon( myIcon );
    }
}


void QvkMainWindow::slot_comboBoxOpenh264Profile( QStringList list )
{
    ui->comboBox_openh264_profile->clear();
    ui->comboBox_openh264_profile->addItems( list );
    ui->comboBox_openh264_profile->setCurrentText( "baseline" );
}


void QvkMainWindow::slot_GstreamerDebugLevelDialog( bool value )
{
    if ( value == true ) {
        QString string;
        string += "1. Warning, please only activate if requested by the developer!<br>";
        string += "2. Warning, the storage device can fill up to 2GB/min.!<br>";
        string += "3. Warning, your machine can slow down extremely!";

        QPixmap pixmap( ":/pictures/status/warning.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( "<center><b>Warning</b></center><br>"  + string );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.setStandardButtons( QMessageBox::Ok | QMessageBox::Cancel );
        msgBox.setDefaultButton( QMessageBox::Cancel );
        int ret = msgBox.exec();

        if( ret == QMessageBox::Cancel ) {
            ui->checkBoxGstreamerDebugLevel->click();
        }
    }
}


void QvkMainWindow::slot_GstreamerOpenFolder( bool value )
{
    Q_UNUSED(value);
    QvkSettings vkSettingsGstDebug;
    QFileInfo fileInfo( vkSettingsGstDebug.getFileName() );
    QString path = fileInfo.absolutePath();
    if ( QDesktopServices::openUrl( QUrl( "file:///" + path, QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        //: Display a MessageBox, if not found a filemanager.
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


void QvkMainWindow::slot_GstreamerDebugLevel( bool value )
{
   if ( value == true ) {
       sliderGstDebugLevel->setEnabled( true );
   } else {
       sliderGstDebugLevel->setValue( 0 );
       sliderGstDebugLevel->setEnabled( false );
   }
}


bool QvkMainWindow::is_videoFolderExists_and_haveWritePermission()
{
    // Create Folder if not exists
    QDir dir( ui->lineEditVideoPath->text() );
    if ( !dir.exists() ) {
        // check of QStandardPaths::MoviesLocation
        QDir dir( QStandardPaths::writableLocation( QStandardPaths::MoviesLocation ) );
        if ( !dir.exists() ) {
            bool myBool = dir.mkpath( QStandardPaths::writableLocation( QStandardPaths::MoviesLocation ) );
            Q_UNUSED(myBool);
        }
        ui->lineEditVideoPath->setText( QStandardPaths::writableLocation( QStandardPaths::MoviesLocation ) );
    }

    // Check write permission
    QString filename;
    filename = ui->lineEditVideoPath->text() + + "/vokoscreenNG-test-write.txt";
    bool value;
    QFileInfo fileInfo( filename );
    QFile file( filename );
    if ( file.open( QIODevice::ReadWrite ) ) {
        QTextStream stream( &file );
        stream << "Test Test Test Test Test Test" << Qt::endl;
        file.close();
        qDebug();
        qDebug().noquote() << global::nameOutput << "Video permission: Can write in" << fileInfo.absolutePath();
        file.remove();
        value = true;
    } else {
        qDebug().noquote() << "Video permission: ERROR can not write in" << fileInfo.absolutePath();
        qDebug().noquote();
        QPixmap pixmap( ":/pictures/status/warning.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
        QMessageBox *messageBox = new QMessageBox();
        QIcon icon( QString::fromUtf8( ":/pictures/logo/logo.png" ) );
        messageBox->setWindowIcon( icon );
        messageBox->setWindowTitle( global::name + " " + global::version );
        messageBox->setIconPixmap( pixmap );
        messageBox->setTextFormat( Qt::RichText );
        messageBox->setText( ( "<b>No write access on video folder</b>" ) );
        messageBox->setInformativeText( "vokoscreenNG can not create a video on<br>" + \
                                        fileInfo.absolutePath() + "<br><br>" + \
                                        "<b>Possible Cause:</b><br>" +
                                        "1. The folder is read-only<br>" +
                                        "2. Operating system security settings<br>" +
                                        "3. The folder does not exist<br>" +
                                        "4. Antivirus program prevents writing<br><br>" +
                                        "<b>Please fix the problem and restart vokoscreenNG<b>"
                                       );
        messageBox->exec();
        value = false;
    }
    return value;
}


void QvkMainWindow::slot_haveAudioDeviceSelected( bool bo )
{
    if ( bo == false ) {
        ui->labelInfoAudiocodec->setText( "------" );
    } else {
        ui->labelInfoAudiocodec->setText( ui->comboBoxAudioCodec->currentText() );
    }
}


void QvkMainWindow::slot_setMaxFPS( int index )
{
    if ( index > -1 ) {
        QList<QScreen *> screen = QGuiApplication::screens();
        sliderFrames->setMaximum( screen.at( index )->refreshRate() );
    }
}


/*
 * CountDown
 */
void QvkMainWindow::slot_comboBoxScreencastScreenCountdown( bool )
{
#ifdef Q_OS_UNIX
    if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
        int index = ui->comboBoxScreencastScreen->currentIndex();
        QList<QScreen *> screenList = QGuiApplication::screens();
        QScreen *selectedScreen = screenList.at( index );
        int left = selectedScreen->geometry().left();
        int top = selectedScreen->geometry().top();
        vkCountdown->x = left + selectedScreen->geometry().width() / 2 - ( vkCountdown->Width / 2 );
        vkCountdown->y = top + selectedScreen->geometry().height() / 2 - ( vkCountdown->Height / 2 );
    }

    if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
        QScreen *screen = QGuiApplication::primaryScreen();
        vkCountdown->x = ( screen->geometry().width() / 2 ) - ( vkCountdown->Width / 2 );
        vkCountdown->y = ( screen->geometry().height() / 2 ) - ( vkCountdown->Height / 2 );
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        int index = ui->comboBoxScreencastScreenArea->currentIndex();
        QList<QScreen *> screenList = QGuiApplication::screens();
        QScreen *selectedScreen = screenList.at( index );
        int left = selectedScreen->geometry().left();
        int top = selectedScreen->geometry().top();
        vkCountdown->x = left + selectedScreen->geometry().width() / 2 - ( vkCountdown->Width / 2 );
        vkCountdown->y = top + selectedScreen->geometry().height() / 2 - ( vkCountdown->Height / 2 );
    }
#endif

#ifdef Q_OS_WIN
    if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
        int index = 0;
        QString nameDisplay = ui->comboBoxScreencastScreen->currentText().section( ":", 0, 0 ).trimmed();
        QList<QScreen *> screenList = QGuiApplication::screens();
        for ( int i = 0; i < screenList.count(); i++ ) {
            QScreen *selectedScreen = screenList.at(i);
            QString nameScreen = selectedScreen->name().remove( "." ).remove( "\\" ) ;
            if ( nameDisplay == nameScreen ) {
                index = i;
            }
        }
        
        QScreen *selectedScreen = screenList.at(index);
        int left = static_cast<int>( selectedScreen->geometry().left() );
        int top = static_cast<int>( selectedScreen->geometry().top() );
        vkCountdown->x = left + selectedScreen->geometry().width() / 2 - ( vkCountdown->Width / 2 );
        vkCountdown->y = top + selectedScreen->geometry().height() / 2 - ( vkCountdown->Height / 2 );
    }

    if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
        QScreen *screen = QGuiApplication::primaryScreen();
        vkCountdown->x = ( screen->geometry().width() / 2 ) - ( vkCountdown->Width / 2 );
        vkCountdown->y = ( screen->geometry().height() / 2 ) - ( vkCountdown->Height / 2 );
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        int index = 0;
        QString nameDisplay = ui->comboBoxScreencastScreenArea->currentText().section( ":", 0, 0 ).trimmed();
        QList<QScreen *> screenList = QGuiApplication::screens();
        for ( int i = 0; i < screenList.count(); i++ ) {
            QScreen *selectedScreen = screenList.at(i);
            QString nameScreen = selectedScreen->name().remove( "." ).remove( "\\" ) ;
            if ( nameDisplay == nameScreen ) {
                index = i;
            }
        }

        QScreen *selectedScreen = screenList.at(index);
        int left = static_cast<int>( selectedScreen->geometry().left() );
        int top = static_cast<int>( selectedScreen->geometry().top() );
        vkCountdown->x = left + selectedScreen->geometry().width() / 2 - ( vkCountdown->Width / 2 );
        vkCountdown->y = top + selectedScreen->geometry().height() / 2 - ( vkCountdown->Height / 2 );
    }
#endif
}


void QvkMainWindow::slot_framesReset()
{
    sliderFrames->setValue( 25 );
}


void QvkMainWindow::slot_x264Reset()
{
    ui->comboBoxx264Preset->setCurrentIndex( 1 );
    sliderX264->setValue( 17 );
    ui->comboBoxx264Profile->setCurrentIndex( 0 );
}


void QvkMainWindow::slot_openh264Reset()
{
    sliderOpenh264->setValue( 23 );
}


void QvkMainWindow::slot_videoCodecChanged( QString codec )
{
    ui->frameVideoCodecx264->setVisible( false );
    ui->frameVideoCodecOpenh264->setVisible( false );
    ui->frameVideoCodecGIF->setVisible( false );

    if ( codec == "x264" ) {
        ui->frameVideoCodecx264->setVisible( true );
    }

    if ( codec == "H.264" ) {
        ui->frameVideoCodecOpenh264->setVisible( true );
    }

    if ( codec == "gif" ) {
        ui->frameVideoCodecGIF->setVisible( true );
    }
}


void QvkMainWindow::slot_IfStartAudioCodecWidgetsSetEnabled()
{
    if ( isAudioDeviceSelected() == true ) {
        ui->labelAudioCodec->setEnabled( false );
        ui->comboBoxAudioCodec->setEnabled( false );
    }
}


void QvkMainWindow::slot_IfStopAudioCodecWidgetsSetDisabled()
{
    if ( isAudioDeviceSelected() == true ) {
        ui->labelAudioCodec->setEnabled( true );
        ui->comboBoxAudioCodec->setEnabled( true );
    }
}


void QvkMainWindow::slot_areaSetResolution( QString value )
{
    vkRegionChoise->setWidth( value.section( " ", 0, 0 ).toInt() );
    vkRegionChoise->setHeight( value.section( " ", 2, 2 ).toInt() );
}


void QvkMainWindow::slot_StartTimer( bool value )
{
    if ( value == true ) {
        timerStartTimer->start( 1000 );
    } else {
        timerStartTimer->stop();
    }
}


void QvkMainWindow::slot_startTime()
{
    QTime time;
    if ( ( time.currentTime().hour() == sliderHour->value() ) and
         ( time.currentTime().minute() == sliderMinute->value() ) and
         ( time.currentTime().second() == 0 ) )
    {
        ui->pushButtonStart->setVisible( true );
        ui->pushButtonStart->click();
    }
}


void QvkMainWindow::slot_newVideoPath()
{
    QvkDirDialog *vkDirDialog = new QvkDirDialog;
    if ( vkDirDialog->exec() == QDialog::Accepted ) {
        if ( !vkDirDialog->selectedFiles().empty() ) {
            ui->lineEditVideoPath->setText( vkDirDialog->selectedFiles().at(0) );
        }
    }
}


void QvkMainWindow::slot_videoFileSystemWatcherSetNewPath()
{
    if ( !videoFileSystemWatcher->directories().isEmpty() ) {
       videoFileSystemWatcher->removePaths( videoFileSystemWatcher->directories() );
    }
    videoFileSystemWatcher->addPath( ui->lineEditVideoPath->text() );
}


void QvkMainWindow::slot_videoFileSystemWatcherSetButtons()
{
  QDir dir( ui->lineEditVideoPath->text() );
  QStringList filters;
  filters << global::name +"*";
  QStringList List = dir.entryList( filters, QDir::Files, QDir::Time );

  if ( List.isEmpty() || ( ui->pushButtonStart->isEnabled() == false ) ) {
    ui->pushButtonPlay->setEnabled( false );
  } else {
    ui->pushButtonPlay->setEnabled( true );
  }
}


void QvkMainWindow::resizeEvent( QResizeEvent *event )
{
    emit signal_resizeEvent( event );
}


QString QvkMainWindow::get_stringPackageFormat()
{
    if (get_currentPackageFormat() == PackageFormat::AppImage){
        return "AppImage";
    }
    if (get_currentPackageFormat() == PackageFormat::Flatpak){
        return "Flatpak";
    }
    return "Nativ";
}


QvkMainWindow::PackageFormat QvkMainWindow::get_currentPackageFormat()
{
        // 1. Prüfung auf AppImage
        // AppImage setzt immer die Umgebungsvariable APPIMAGE (Pfad zur .AppImage-Datei)
        if (qEnvironmentVariableIsSet("APPIMAGE")) {
            return PackageFormat::AppImage;
        }

        // 2. Prüfung auf Flatpak
        // Flatpak erstellt die Datei /.flatpak-info im Root-Verzeichnis der Sandbox
        // und setzt oft FLATPAK_ID
        if (QFile::exists("/.flatpak-info") || qEnvironmentVariableIsSet("FLATPAK_ID")) {
            return PackageFormat::Flatpak;
        }

        // Standardmäßige / native Installation
        return PackageFormat::Native;
}


void QvkMainWindow::set_CornerWidget( QTabWidget *tabWidget )
{
    QString cornerPicture;

#ifdef Q_OS_UNIX
    PackageFormat currentFormat = get_currentPackageFormat();
    switch (currentFormat) {
        case PackageFormat::Flatpak:{
                cornerPicture = ":/pictures/cornerWidget/wayland-flatpak.png";
                break;
            }
        case PackageFormat::AppImage:{
                cornerPicture = ":/pictures/cornerWidget/wayland-appimage.png";
                break;
            }
        case PackageFormat::Native: {
                cornerPicture = ":/pictures/cornerWidget/wayland.png";
                break;
            }
        default:
            break;
    }
#endif

#ifdef Q_OS_WIN
    cornerPicture = ":/pictures/cornerWidget/windows.png";
#endif

    QPixmap pixmap( cornerPicture );
    pixmap = pixmap.scaled( QSize( 48, 48 ), Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
    QLabel *label = new QLabel();
    label->setPixmap( pixmap );
    label->setEnabled( false );
    tabWidget->setCornerWidget( label, Qt::TopRightCorner);
}


bool QvkMainWindow::isAudioDeviceSelected()
{
    bool value = false;
    QList<QCheckBox *> listCheckBox = ui->scrollAreaAudioDevice->findChildren<QCheckBox *>();
    for ( int i = 0; i < listCheckBox.count(); i++ ) {
        QCheckBox *checkBox = listCheckBox.at(i);
        if ( checkBox->checkState() == Qt::Checked ) {
            value = true;
            break;
        }
    }
    return value;
}


#ifdef Q_OS_UNIX
QString QvkMainWindow::VK_getXimagesrc()
{
    QString value = "";

    QString showPointer = "true";
    if( ui->checkBoxMouseCursorOnOff->checkState() == Qt::Checked ) {
        showPointer = "false";
    }

    if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
          QStringList stringList;
          stringList << "ximagesrc"
                     << "display-name=" + qgetenv( "DISPLAY" )
                     << "do-timestamp=true"
                     << "use-damage=false"
                     << "show-pointer=" + showPointer
                     << "startx=" + get_x_From_Screen()
                     << "starty=" + get_y_From_Screen()
                     << "endx="   + QString::number( get_x_From_Screen().toInt() + get_width_From_Screen().toInt()-1 )
                     << "endy="   + QString::number( get_y_From_Screen().toInt() + get_height_From_Screen().toInt()-1 );
          value = stringList.join( " " );
    }

    if( ui->radioButtonScreencastWindow->isChecked() == true ) {
        QString xid;
        if ( ui->checkBoxStartTime->isChecked() == true ) {
            xid = QString::number( QvkWinInfo::activeWindow() );
        } else {
            xid = QString::number( vkWinInfo->getWinID() );
        }

        QStringList stringList;
        stringList << "ximagesrc"
                   << "display-name=" + qgetenv( "DISPLAY" )
                   << "do-timestamp=true"
                   << "use-damage=false"
                   << "show-pointer=" + showPointer
                   << "xid=" + xid;
        value = stringList.join( " " );
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        QStringList stringList;
        stringList << "ximagesrc"
                   << "display-name=" + qgetenv( "DISPLAY" )
                   << "use-damage=false"
                   << "do-timestamp=true"
                   << "show-pointer=" + showPointer
                   << "startx=" + QString::number( vkRegionChoise->x() + vkRegionChoise->getXRecordArea() )
                   << "starty=" + QString::number( vkRegionChoise->y() + vkRegionChoise->getYRecordArea() )
                   << "endx="   + QString::number( vkRegionChoise->x() + vkRegionChoise->getXRecordArea() + vkRegionChoise->getWidth() - 1 )
                   << "endy="   + QString::number( vkRegionChoise->y() + vkRegionChoise->getYRecordArea() + vkRegionChoise->getHeight() - 1 );
        value = stringList.join( " " );
    }

    return value;
}
#endif


#ifdef Q_OS_WIN
QString QvkMainWindow::VK_getXimagesrc()
{
    QString value;
    QString showPointer = "true";

    if( ui->checkBoxMouseCursorOnOff->checkState() == Qt::Checked ) {
        showPointer = "false";
    }

    if( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
        QStringList stringList;
        stringList << "d3d11screencapturesrc"
                   << "monitor-handle=" + ui->comboBoxScreencastScreen->currentData().toString()
                   << "show-cursor=" + showPointer;
        value = stringList.join( " " );
    }

    if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
        QStringList stringList;
        stringList << "d3d11screencapturesrc"
                   << "window-handle=" + QString::number( vkWinInfo->getWinID() )
                   << "show-cursor=" + showPointer;
        value = stringList.join( " " );
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        QStringList stringList;
        stringList << "d3d11screencapturesrc"
                   << "monitor-handle=" + ui->comboBoxScreencastScreenArea->currentData().toString()
                   << "show-cursor=" + showPointer
                   << "crop-x=" +  QString::number( vkRegionChoise->getXRecordArea() )
                   << "crop-y=" + QString::number( vkRegionChoise->getYRecordArea() )
                   << "crop-width=" + QString::number( vkRegionChoise->getWidth() )
                   << "crop-height=" + QString::number( vkRegionChoise->getHeight() );
        value = stringList.join( " " );
    }

    return value;
}
#endif



QString QvkMainWindow::VK_getCapsFilter()
{
   QStringList stringList;
   stringList << "video/x-raw, framerate="
              << QString::number( sliderFrames->value() )
              << "/1";
   return QString( stringList.join( "" ) );
}

/*
 * For my better understanding is this comment in german.
 *
 * Einige encoder, wie z.b x264, benötigen zum encodieren gerade Werte.
 * Laut Dokumentation wird videoscale nur angewandt wenn sich die Quellauflösung zur Zielauflösung unterscheidet.
 * Wird ein Bereich oder ein Fenster aufgenommen das ungerade Werte enthält wird diese mittels videoscale korrigiert.
 * Für das Aufnehmen in einer Virtuellen Maschine die in einem Fenster läuft, wird die Vollbildaufnahme ebenfalls korrigiert.
 */
QString QvkMainWindow::VK_scale()
{
    QString value = "";
    int modulo = 2;

    if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
        int width = get_width_From_Screen().toInt();
        int height = get_height_From_Screen().toInt();

        if ( ( get_width_From_Screen().toInt() % modulo ) > 0 ) {
            width = get_width_From_Screen().toInt() - ( get_width_From_Screen().toInt() % modulo ) + modulo;
        }

        if ( ( get_height_From_Screen().toInt() % modulo ) > 0 ) {
            height = get_height_From_Screen().toInt() - ( get_height_From_Screen().toInt() % modulo ) + modulo;
        }

        value = "videoscale ! video/x-raw, width=" + QString::number( width ) + ", height=" + QString::number( height ) + " !";
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        int width = (int)vkRegionChoise->getWidth();
        int height = (int)vkRegionChoise->getHeight();

        if ( ( (int)vkRegionChoise->getWidth() % modulo ) > 0 ) {
            width = (int)vkRegionChoise->getWidth() - ( (int)vkRegionChoise->getWidth() % modulo ) + modulo;
        }

        if ( ( (int)vkRegionChoise->getHeight() % modulo ) > 0 ) {
            height = (int)vkRegionChoise->getHeight() - ( (int)vkRegionChoise->getHeight() % modulo ) + modulo;
        }

        value = "videoscale ! video/x-raw, width=" + QString::number( width ) + ", height=" + QString::number( height )  + " !";
    }

#ifdef Q_OS_UNIX
    if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
        int modulo = 2;
        QRectF rect = vkWinInfo->windowGeometryWithoutFrame( vkWinInfo->getWinID() );

        int width = (int)rect.width();
        int height = (int)rect.height();

        if ( ( width % modulo ) > 0 ) {
            width = width - ( width % modulo );
        }

        if ( ( height % modulo ) > 0 ) {
            height = height - ( height % modulo );
        }

        value = "videoscale ! video/x-raw, width=" + QString::number( width ) + ", height=" + QString::number( height )  + " !";
    }
#endif

    return value;
}


void QvkMainWindow::VK_gst_Elements_available()
{
    qDebug().noquote() << global::nameOutput << "--- Screencast: GStreamer elements ---";
    qDebug().noquote() << global::nameOutput << "Symbols: (+) available, (-) not available";
    QStringList list;
#ifdef Q_OS_WIN
    list << "d3d11screencapturesrc";
    list << "wasapi2src";
    list << "bz2dec";
#endif
#ifdef Q_OS_UNIX
    list << "ximagesrc";
    list << "pipewiresrc";
#endif
    list << "queue";
    list << "capsfilter";
    list << "videoconvert";
    list << "videorate";
    list << "videoscale";
    list << "h264parse";
    list << "audioconvert";
    list << "audiorate";
    list << "audiomixer";
    list << "audioresample";
    list << "filesink";

    for ( int i = 0; i < list.count(); i++ ) {
        GstElementFactory *factory = gst_element_factory_find( QString( list.at(i) ).toLatin1() );
        if ( !factory ) {
            qDebug().noquote() << global::nameOutput << "-" << list.at(i);
        } else {
            qDebug().noquote() << global::nameOutput << "+" << list.at(i);
            gst_object_unref( factory );
        }
    }
    qDebug();
}


QString QvkMainWindow::Vk_get_Videocodec_Encoder()
{
    QString value;
    QString encoder = ui->comboBoxVideoCodec->currentData().toString();
    if ( encoder == "x264enc" ) {
        QStringList list;
        list << VK_scale();
        list << ui->comboBoxVideoCodec->currentData().toString();
        list << "qp-min=" + QString::number( sliderX264->value() );
        list << "qp-max=" + QString::number( sliderX264->value() );
        list << "speed-preset=" + ui->comboBoxx264Preset->currentText();
        list << "threads=" + QString::number( QThread::idealThreadCount() );
        list.removeAll( "" );
        value = list.join( " " );
        value.append( " ! video/x-h264, profile=" + ui->comboBoxx264Profile->currentText() );
    }

    if ( encoder == "openh264enc" ) {
        QStringList list;
#ifdef Q_OS_UNIX
        list << VK_scale();
#endif
        list << ui->comboBoxVideoCodec->currentData().toString();
        list << "qp-min=" + QString::number( sliderOpenh264->value() );
        list << "qp-max=" + QString::number( sliderOpenh264->value() );
        list << "usage-type=camera"; // We need camera not screen. With screen and a fast sequence of images the video jerks.
        list << "complexity=low";
        list << "multi-thread=" + QString::number( 0 );
        list << "slice-mode=auto"; // Number of slices equal to number of threads
        value = list.join( " " );
        if ( openh264ProfileTest == true ) {
            value.append( " ! video/x-h264, profile=" ).append( "\"" ).append( ui->comboBox_openh264_profile->currentText().append( "\"" ) );
        }
        value.append( " ! h264parse" );
    }

    if ( encoder == "gifenc" ) {
        QStringList list;
        list << "gifenc";
        list << "speed=30";
        if ( ui->checkBoxGifLoop->isChecked() ) {
            list << "repeat=-1";
        } else {
            list << "repeat=0";
        }
        value = list.join( " " );
    }

    return value;
}


void QvkMainWindow::slot_preStart()
{
    if ( is_videoFolderExists_and_haveWritePermission() == false ) {
        ui->pushButtonStop->setEnabled( false );
        ui->pushButtonStart->setEnabled( true );
        ui->pushButtonPause->setEnabled( false );
        ui->pushButtonPlay->setEnabled( false );
        ui->checkBoxResetAtNextStart->setChecked( true );
        ui->checkBoxResetAtNextStart->setEnabled( false );
        return;
    }

    if ( vkLimitDiskFreeSpace->isStorageOKMessagBoxByStart() == false ) {
        wantRecording = false;
        ui->pushButtonStop->click();
        return;
    }

    if ( ui->checkBoxStopRecordingAfter->isChecked() == true ) {
        int value = sliderStopRecordingAfterHouers->value()*60*60*1000;
        value += sliderStopRecordingAfterMinutes->value()*60*1000;
        value += sliderStopRecordingAfterSeconds->value()*1000;
        value += sliderSecondWaitBeforeRecording->value()*1000;
        value += sliderScreencastCountDown->value()*1000;
        timerStopRecordingAfter->setTimerType( Qt::PreciseTimer );
        timerStopRecordingAfter->start( value );
    }

    if ( ( ui->radioButtonScreencastFullscreen->isChecked() == true ) and ( ui->checkBoxStartTime->isChecked() == true ) ) {
        slot_Start();
        return;
    }

#ifdef Q_OS_WIN
    if ( ( ui->radioButtonScreencastFullscreen->isChecked() == true ) and
         ( sliderScreencastCountDown->value() > 0 ) and
         ( vkAudioWindowsController->wantCountdown == true ) )
#endif
#ifdef Q_OS_UNIX
    if ( ( ui->radioButtonScreencastFullscreen->isChecked() == true ) and ( sliderScreencastCountDown->value() > 0 ) )
#endif
    {
        disconnect( vkCountdown, nullptr, nullptr, nullptr );
        connect( vkCountdown, SIGNAL( signal_countdownBegin(bool) ),  ui->pushButtonStop,  SLOT( setDisabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countdownBegin(bool) ),  ui->pushButtonPause, SLOT( setDisabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonStop,  SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonPause, SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), this,                SLOT( slot_Start() ) );
        vkCountdown->startCountdown( sliderScreencastCountDown->value() );
        connect( vkCountdown, SIGNAL( signal_countDownCancel(bool) ), this, SLOT( slot_cancel(bool) ) );
        return;
    }

    if ( ui->radioButtonScreencastFullscreen->isChecked() == true ) {
        slot_Start();
        return;
    }

    if ( ( ui->radioButtonScreencastWindow->isChecked() == true ) and ( ui->checkBoxStartTime->isChecked() == true ) ) {
        slot_Start();
        return;
    }

    if ( ( ui->radioButtonScreencastWindow->isChecked() == true ) and ( sliderScreencastCountDown->value() > 0 ) ) {
        disconnect( vkWinInfo, nullptr, nullptr, nullptr );
        disconnect( vkCountdown, nullptr, nullptr, nullptr );
        connect( vkWinInfo,   SIGNAL( signal_windowChanged(bool) ),   this,                SLOT( slot_startCounter(bool) ) );
        connect( vkWinInfo,   SIGNAL( signal_showCursor(bool) ),      ui->pushButtonStop,  SLOT( setDisabled(bool) ) );
        connect( vkWinInfo,   SIGNAL( signal_showCursor(bool) ),      ui->pushButtonPause, SLOT( setDisabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonStop,  SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonPause, SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), this,                SLOT( slot_Start() ) );
        vkWinInfo->slot_start();
        connect( vkCountdown, SIGNAL( signal_countDownCancel(bool) ), this, SLOT( slot_cancel(bool) ) );
        return;
    }

    if ( ui->radioButtonScreencastWindow->isChecked() == true ) {
        disconnect( vkWinInfo, nullptr, nullptr, nullptr );
        connect( vkWinInfo, SIGNAL( signal_showCursor(bool) ),    ui->pushButtonStop,  SLOT( setDisabled(bool) ) );
        connect( vkWinInfo, SIGNAL( signal_showCursor(bool) ),    ui->pushButtonPause, SLOT( setDisabled(bool) ) );
        connect( vkWinInfo, SIGNAL( signal_windowChanged(bool) ), ui->pushButtonStop,  SLOT( setEnabled(bool) ) );
        connect( vkWinInfo, SIGNAL( signal_windowChanged(bool) ), ui->pushButtonPause, SLOT( setEnabled(bool) ) );
        connect( vkWinInfo, SIGNAL( signal_windowChanged(bool) ), this,                SLOT( slot_Start() ) );
        vkWinInfo->slot_start();
        return;
    }

    if ( ( ui->radioButtonScreencastArea->isChecked() == true ) and ( ui->checkBoxStartTime->isChecked() == true ) ) {
        vkRegionChoise->recordMode( true );
        vkRegionChoise->repaint();
        slot_Start();
        return;
    }

#ifdef Q_OS_WIN
    if ( ( ui->radioButtonScreencastArea->isChecked() == true ) and
         ( sliderScreencastCountDown->value() > 0 ) and
         ( vkAudioWindowsController->wantCountdown == true ) )
#endif
#ifdef Q_OS_UNIX
    if ( ( ui->radioButtonScreencastArea->isChecked() == true ) and ( sliderScreencastCountDown->value() > 0 ) )
#endif
    {
        disconnect( vkCountdown, nullptr, nullptr, nullptr );
        connect( vkCountdown, SIGNAL( signal_countdownBegin(bool) ),  ui->pushButtonStop,  SLOT( setDisabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countdownBegin(bool) ),  ui->pushButtonPause, SLOT( setDisabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonStop,  SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), ui->pushButtonPause, SLOT( setEnabled(bool) ) );
        connect( vkCountdown, SIGNAL( signal_countDownfinish(bool) ), this,                SLOT( slot_Start() ) );
        vkRegionChoise->recordMode( true );
        vkCountdown->startCountdown( sliderScreencastCountDown->value() );
        connect( vkCountdown, SIGNAL( signal_countDownCancel(bool) ), this, SLOT( slot_cancel(bool) ) );
        return;
    }

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
       vkRegionChoise->recordMode( true );
       vkRegionChoise->repaint();
       vkRegionChoise->update();
       slot_Start();
       return;
    }
}


void QvkMainWindow::slot_cancel( bool value )
{
    Q_UNUSED(value)
    cancel = true;
    disconnect( vkCountdown, nullptr, nullptr, nullptr );
    ui->pushButtonStop->setEnabled( true );
    ui->pushButtonStop->click();
}


void QvkMainWindow::slot_startCounter( bool value )
{
    Q_UNUSED(value);
    if ( sliderScreencastCountDown->value() > 0 ) {
        vkCountdown->startCountdown( sliderScreencastCountDown->value() );
    }
}


QString QvkMainWindow::VK_getMuxerOptions()
{
    QString value = ui->comboBoxFormat->currentData().toString();
    if (value == "matroskamux"){
        value = ui->comboBoxFormat->currentData().toString() + " name=mux writing-app=" + global::name + "_" + QString( global::version ).replace( " ", "_" );
    }

    if (value == "mp4mux"){
        value = ui->comboBoxFormat->currentData().toString() + " name=mux fragment-duration=2000";
    }

    if (value == "gifenc" ){
        value = "";
    }

    return value;
}


QStringList QvkMainWindow::VK_getSelectedAudioDeviceName()
{
    QStringList list;
    QList<QCheckBox *> listQCheckBox = ui->scrollAreaWidgetContentsAudioDevices->findChildren<QCheckBox *>();
    for ( int i = 0; i < listQCheckBox.count(); i++ ) {
        QCheckBox *checkBox = listQCheckBox.at(i);
        if ( checkBox->checkState() == Qt::Checked ) {
            list << checkBox->text();
        }
    }
    return list;
}


QStringList QvkMainWindow::VK_getSelectedAudioDevice()
{
    QStringList list;
    QList<QCheckBox *> listQCheckBox = ui->scrollAreaWidgetContentsAudioDevices->findChildren<QCheckBox *>();
    for ( int i = 0; i < listQCheckBox.count(); i++ ) {
        QCheckBox *checkBox = listQCheckBox.at(i);
        if ( checkBox->checkState() == Qt::Checked ) {
            list << checkBox->accessibleName();
        }
    }
    return list;
}


QString QvkMainWindow::Pipeline_structured_output( QString pipeline )
{
    QString string;
    QString nl;
#ifdef Q_OS_UNIX
    nl = "\\";
    string = pipeline.prepend( "gst-launch-1.0 -e " + nl + "\n    " );
#endif
#ifdef Q_OS_WIN
    nl = "^";
    string = pipeline.prepend( "gst-launch-1.0.exe -e " + nl + "\n    " );
#endif
    string = pipeline.replace( "mux.", "mux. " + nl + "\n   " );
    string = pipeline.replace( "mix.", "mix. " + nl + "\n   " );
    string = pipeline.replace( "!", nl + "\n        !" );
    string.append( "\n" );
    return string;
}


void QvkMainWindow::slot_Start()
{
    totalPausedNs = 0;

    if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true  ) {
        setWindowState( Qt::WindowMinimized );
    }

    // Wartet hier die Anzahl der Sekunden die in sliderSecondWaitBeforeRecording eingestellt sind
    QEventLoop loop;
    QTimer::singleShot(sliderSecondWaitBeforeRecording->value() * 1000, &loop, &QEventLoop::quit);
    loop.exec(); // Wartet hier, verarbeitet aber weiterhin GUI-Events (Klicks, Zeichnen)

    qDebug().noquote() << global::nameOutput << "SecondWaitBeforeRecording:" << sliderSecondWaitBeforeRecording->value();
    qDebug().noquote();

    QStringList VK_PipelineList;
    VK_PipelineList << VK_getXimagesrc();
    VK_PipelineList << VK_getCapsFilter();
    VK_PipelineList << "videoconvert";
    VK_PipelineList << "videorate";
    VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
    VK_PipelineList << "valve name=video_valve drop=false";
    VK_PipelineList << Vk_get_Videocodec_Encoder();

    // Only if one or more audiodevice is selected
    if ( ( VK_getSelectedAudioDevice().count() > 0 ) and ( ui->comboBoxAudioCodec->count() > 0 ) ) {
        VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
        VK_PipelineList << "mux.";
    }

    // Pipeline for one selected audiodevice
    if ( ( VK_getSelectedAudioDevice().count() == 1 ) and ( ui->comboBoxAudioCodec->count() > 0 ) )
    {
        #ifdef Q_OS_UNIX
            VK_PipelineList << "pipewiresrc do-timestamp=true provide-clock=false target-object=" + VK_getSelectedAudioDevice().at(0).section(":::", 0, 0);
            VK_PipelineList << "audioconvert";
            VK_PipelineList << "audiorate skip-to-first=true";
            VK_PipelineList << "audio/x-raw, channels=2";
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "valve name=audio_valve drop=false";
            VK_PipelineList << ui->comboBoxAudioCodec->currentData().toString();
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "mux.";
        #endif

        #ifdef Q_OS_WIN
            // Die folgende replace Zeile funktioniert bei den Kameras und Playback Geräte, bitte nicht löschen dies dient als Referenz
            // asd.replace( "\\", "\\\\" ).replace( "?", "\\?" ).replace( "#", "\\#" ).replace( "{", "\\{" ).replace( "}", "\\}" );
            // Laut Dokumentation wird das was ersetzt wurde nicht nochmal ersetzt
            QString strReplace = VK_getSelectedAudioDevice().at(0).section( ":::", 0, 0 );
            strReplace.replace( "\\", "\\\\" ).replace( "?", "\\?" ).replace( "#", "\\#" ).replace( "{", "\\{" ).replace( "}", "\\}" );
            if ( VK_getSelectedAudioDevice().at(0).section( ":::", 2, 2 ) == "Playback" ) {
                VK_PipelineList << QString( "wasapi2src low-latency=true loopback=true device=" + strReplace );
            } else {
                VK_PipelineList << QString( "wasapi2src low-latency=true device=" + strReplace );
            }
            VK_PipelineList << "audioconvert";
            VK_PipelineList << "audiorate";
            VK_PipelineList << "queue max-size-bytes=1000000 max-size-time=10000000000 max-size-buffers=1000";
            VK_PipelineList << "valve name=audio_valve drop=false";
            VK_PipelineList << ui->comboBoxAudioCodec->currentData().toString();
            VK_PipelineList << "queue max-size-bytes=1000000 max-size-time=10000000000 max-size-buffers=1000";
            VK_PipelineList << "mux.";
        #endif
    }

    // Pipeline for more as one audiodevice
    if ( ( VK_getSelectedAudioDevice().count() > 1 ) and ( ui->comboBoxAudioCodec->count() > 0 ) )
    {
        for ( int x = 0; x < VK_getSelectedAudioDevice().count(); x++ )
        {
            #ifdef Q_OS_UNIX
                VK_PipelineList << "pipewiresrc do-timestamp=true provide-clock=false target-object=" + VK_getSelectedAudioDevice().at(x).section(":::", 0, 0);
                VK_PipelineList << "audioconvert";
                VK_PipelineList << "audioresample";
                VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
                VK_PipelineList << "mix.";
            #endif

            #ifdef Q_OS_WIN
                // Die folgende replace Zeile funktioniert bei den Kameras und Playback Geräte, bitte nicht löschen, dies dient als Referenz.
                // asd.replace( "\\", "\\\\" ).replace( "?", "\\?" ).replace( "#", "\\#" ).replace( "{", "\\{" ).replace( "}", "\\}" );
                // Laut Dokumentation wird das was ersetzt wurde nicht nochmal ersetzt
                QString strReplace = VK_getSelectedAudioDevice().at(x).section( ":::", 0, 0 );
                strReplace.replace( "\\", "\\\\" ).replace( "?", "\\?" ).replace( "#", "\\#" ).replace( "{", "\\{" ).replace( "}", "\\}" );

                if ( VK_getSelectedAudioDevice().at(x).section( ":::", 2, 2 ) == "Playback" ) {
                    VK_PipelineList << QString( "wasapi2src low-latency=true loopback=true device=" ).append( strReplace );
                    VK_PipelineList << "audioconvert";
                    VK_PipelineList << "audioresample";
                    VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
                    VK_PipelineList << "mix.";
                } else {
                    VK_PipelineList << QString( "wasapi2src low-latency=true device=" ).append( strReplace );
                    VK_PipelineList << "audioconvert";
                    VK_PipelineList << "audioresample";
                    VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
                    VK_PipelineList << "mix.";
                }
            #endif
        }

        #ifdef Q_OS_UNIX
            VK_PipelineList << "audiomixer name=mix";
            VK_PipelineList << "audioconvert";
            VK_PipelineList << "audiorate skip-to-first=true";
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "valve name=audio_valve drop=false";
            VK_PipelineList << ui->comboBoxAudioCodec->currentData().toString();
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "mux.";
        #endif
        #ifdef Q_OS_WIN
            VK_PipelineList << "audiomixer name=mix";
            VK_PipelineList << "audioconvert";
            VK_PipelineList << "audiorate";
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "valve name=audio_valve drop=false";
            VK_PipelineList << ui->comboBoxAudioCodec->currentData().toString();
            VK_PipelineList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            VK_PipelineList << "mux.";
        #endif
    }

    VK_PipelineList << VK_getMuxerOptions();
    VK_PipelineList.removeAll( "" );

    QString newVideoFilename;
    newVideoFilename = global::name + "-" + QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss" ) + "." + ui->comboBoxFormat->currentText();
    VK_PipelineList << "filesink location=\"" + ui->lineEditVideoPath->text() + "/" + newVideoFilename + "\"";

    // Write settings to log
    vkSettings.saveAll( ui, this, true );

    QString VK_Pipeline = VK_PipelineList.join( VK_Gstr_Pipe );
    VK_Pipeline = VK_Pipeline.replace( "mix. !", "mix." );
    VK_Pipeline = VK_Pipeline.replace( "mux. !", "mux." );

    qDebug();
    qDebug().noquote() << global::nameOutput << "Free disk space at the beginning of the recording:" << ui->labelFreeSize->text() << "MB";
    qDebug();
    qDebug().noquote() << global::nameOutput << "Start record with:" << VK_Pipeline;
    qDebug();
    qDebug().noquote() << Pipeline_structured_output( VK_Pipeline );

    QByteArray byteArray = VK_Pipeline.toUtf8();
    const gchar *line = byteArray.constData();
    GError *error = nullptr;
    pipeline = gst_parse_launch( line, &error );
    if ( error != nullptr ) {
        qDebug().noquote() << global::nameOutput << "GStreamer parse error:" << error->message;
        g_error_free( error );
        if ( pipeline != nullptr ) {
            gst_object_unref( pipeline );
            pipeline = nullptr;
        }
        return;
    }

    // Start playing
    GstStateChangeReturn ret = gst_element_set_state( pipeline, GST_STATE_PLAYING );
    if ( ret == GST_STATE_CHANGE_FAILURE )   { qDebug().noquote() << global::nameOutput << "Start was clicked" << "GST_STATE_CHANGE_FAILURE" << "Returncode =" << ret;   } // 0
    if ( ret == GST_STATE_CHANGE_SUCCESS )   { qDebug().noquote() << global::nameOutput << "Start was clicked" << "GST_STATE_CHANGE_SUCCESS" << "Returncode =" << ret;   } // 1
    if ( ret == GST_STATE_CHANGE_ASYNC )     { qDebug().noquote() << global::nameOutput << "Start was clicked" << "GST_STATE_CHANGE_ASYNC"   << "Returncode =" << ret;   } // 2
    if ( ret == GST_STATE_CHANGE_NO_PREROLL ){ qDebug().noquote() << global::nameOutput << "Start was clicked" << "GST_STATE_CHANGE_NO_PREROLL" << "Returncode =" << ret; }// 3
    if ( ret == GST_STATE_CHANGE_FAILURE )
    {
        qDebug().noquote() << global::name << "Unable to set the pipeline to the playing state.";
        gst_element_set_state( pipeline, GST_STATE_NULL ); // Gibt bereits geöffnete Geräte/Dateien sauber frei
        gst_object_unref( pipeline );
        pipeline = nullptr;
        return;
    }

    emit signal_newVideoFilename( newVideoFilename );
}


void QvkMainWindow::slot_preStop()
{
    if ( ui->checkBoxStartTime->isChecked() == true ) {
         ui->checkBoxStartTime->click();
    }

    if ( timerStopRecordingAfter->isActive() ) {
        timerStopRecordingAfter->stop();
        ui->frameStopRecordingAfter->setEnabled( true );
    }
}


void QvkMainWindow::finishStopUI()
{
    wantRecording = true;

    qDebug().noquote() << global::nameOutput << "Free disk space at the end of the recording:" << ui->labelFreeSize->text() << "MB";

    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        // We wait one second and then show the button inside the frame.
        QEventLoop loop;
        QTimer::singleShot(1000, &loop, &QEventLoop::quit);
        loop.exec(); // Wartet hier, verarbeitet aber weiterhin GUI-Events (Klicks, Zeichnen)

        vkRegionChoise->recordMode( false );
        vkRegionChoise->repaint();
        vkRegionChoise->update();
    }

    if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true  ) {
        showNormal();
    }
}


void QvkMainWindow::slot_Stop()
{
    if ( vkLimitDiskFreeSpace->isStorageOK() == false ) {
        ui->checkBoxShowInSystray->click();
        ui->checkBoxShowInSystray->click();
    }

    if ( cancel == true ) {
        cancel = false;
        goto Cancel;
    }

    if ( wantRecording == true && pipeline != nullptr ) {
        // UI während des Stoppens sperren, damit nicht doppelt geklickt wird
        ui->pushButtonStop->setEnabled( false );

        GstElement *currentPipeline = pipeline;
        pipeline = nullptr;

        QFuture<void> future = QtConcurrent::run([this, currentPipeline]() {
            // 1. EOS senden
            gst_element_send_event( currentPipeline, gst_event_new_eos() );

            // 2. Auf EOS oder ERROR warten (maximal 3 Sekunden)
            GstBus *bus = gst_element_get_bus( currentPipeline );
            GstMessage *msg = gst_bus_timed_pop_filtered(
                bus,
                3 * GST_SECOND,
                static_cast<GstMessageType>( GST_MESSAGE_EOS | GST_MESSAGE_ERROR )
            );
            if ( msg != nullptr ) {
                gst_message_unref( msg );
            }
            gst_object_unref( bus );

            // 3. Pipeline direkt auf NULL setzen (überspringt unnötige Zwischenzustände)
            gst_element_set_state( currentPipeline, GST_STATE_NULL );
            gst_object_unref( currentPipeline );

            // 4. UI-Abschlussarbeiten wieder im Main-Thread ausführen
            QMetaObject::invokeMethod( this, [this]() {
                qDebug().noquote() << global::nameOutput << "Stop record";
                finishStopUI();
            }, Qt::QueuedConnection );
        });
        return; // Rest übernimmt finishStopUI()
    }

Cancel:
    finishStopUI();
}


void QvkMainWindow::slot_Pause()
{
    if ( pipeline == nullptr ) return;

    if ( ui->pushButtonStart->isEnabled() == false ) {
        qDebug().noquote() << global::nameOutput << "Pause was clicked";

        GstClock *clock = gst_element_get_clock( pipeline );
        if ( clock != nullptr ) {
            pauseStartTime = gst_clock_get_time( clock );
            gst_object_unref( clock );
        }

        const char *valves[] = { "video_valve", "audio_valve" };
        for ( const char *name : valves ) {
            GstElement *valve = gst_bin_get_by_name( GST_BIN( pipeline ), name );
            if ( valve != nullptr ) {
                g_object_set( G_OBJECT( valve ), "drop", TRUE, nullptr );
                gst_object_unref( valve );
            }
        }
    }
}


void QvkMainWindow::slot_Continue()
{
    if ( pipeline == nullptr ) return;

    if ( ( ui->pushButtonStart->isEnabled() == false ) and ( ui->pushButtonContinue->isEnabled() == true ) ) {
        qDebug().noquote() << global::nameOutput << "Continue was clicked";

        if ( GST_CLOCK_TIME_IS_VALID( pauseStartTime ) ) {
            GstClock *clock = gst_element_get_clock( pipeline );
            if ( clock != nullptr ) {
                GstClockTime now = gst_clock_get_time( clock );
                if ( now > pauseStartTime ) {
                    totalPausedNs += ( now - pauseStartTime );
                }
                gst_object_unref( clock );
            }
            pauseStartTime = GST_CLOCK_TIME_NONE;
        }

        const gint64 offset = -static_cast<gint64>( totalPausedNs );

        const char *valves[] = { "video_valve", "audio_valve" };
        for ( const char *name : valves ) {
            GstElement *valve = gst_bin_get_by_name( GST_BIN( pipeline ), name );
            if ( valve != nullptr ) {
                GstPad *srcPad = gst_element_get_static_pad( valve, "src" );
                if ( srcPad != nullptr ) {
                    gst_pad_set_offset( srcPad, offset );
                    gst_object_unref( srcPad );
                }
                g_object_set( G_OBJECT( valve ), "drop", FALSE, nullptr );
                gst_object_unref( valve );
            }
        }
    }
}


void QvkMainWindow::slot_Play()
{
    QDir dir( ui->lineEditVideoPath->text() );
    QStringList filters;
    filters << global::name + "*";
    QStringList videoFileList = dir.entryList( filters, QDir::Files, QDir::Time );

    QString string;
    string.append( ui->lineEditVideoPath->text() );
    string.append( "/" );
    string.append( videoFileList.at( 0 ) );
    vkPlayerController->setMediaFile( string );

    // Neu
    vkPlayerController->show();
    vkPlayerController->ui->pushButtonStop->click();
    vkPlayerController->ui->pushButtonPlay->click();
}


void QvkMainWindow::slot_FolderScreencast()
{
    QString path = ui->lineEditVideoPath->text();

    if ( QDesktopServices::openUrl( QUrl( "file:///" + path, QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


void QvkMainWindow::slot_FolderSnapshot()
{
    QString path = ui->lineEditSnapshotImagePath->text();

    if ( QDesktopServices::openUrl( QUrl( "file:///" + path, QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


void QvkMainWindow::slot_logFolder()
{
    QUrl url( vkLogController->get_log_filePath() );
    QString path = url.adjusted( QUrl::RemoveFilename ).toString();

    if ( QDesktopServices::openUrl( QUrl( "file:///" + path, QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


QString QvkMainWindow::get_x_From_Screen()
{
    QString value = ui->comboBoxScreencastScreen->currentData().toString().section( " ", 0, 0 ).split( "=" ).at( 1 );
    return value;
}

QString QvkMainWindow::get_y_From_Screen()
{
    QString value = ui->comboBoxScreencastScreen->currentData().toString().section( " ", 1, 1 ).split( "=" ).at( 1 );
    return value;
}

QString QvkMainWindow::get_width_From_Screen()
{
    QString value = ui->comboBoxScreencastScreen->currentData().toString().section( " ", 2, 2 ).split( "=" ).at( 1 );
    return value;
}

QString QvkMainWindow::get_height_From_Screen()
{
    QString value = ui->comboBoxScreencastScreen->currentData().toString().section( " ", 3, 3 ).split( "=" ).at( 1 );
    return value;
}

// Only for X11
void QvkMainWindow::slot_screenCountChanged( QString stringText, QString stringData )
{
    ui->comboBoxScreencastScreen->addItem( stringText, stringData );
    qDebug().noquote() << global::nameOutput << "ItemText in Combobox:" << stringText;
    qDebug().noquote() << global::nameOutput << "ItemData in Combobox:" << stringData;
    qDebug();
}

// Only for X11
void QvkMainWindow::slot_screenCountChangedArea( QString stringText, QString stringData )
{
    ui->comboBoxScreencastScreenArea->addItem( stringText, stringData );
}
