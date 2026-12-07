#include "mainWindow_wl.h"
#include "pipeWire_wl.h"
#include "QvkShowMessage_wl.h"
#include "QvkConvert_mkv_gif_wl.h"
#include "QvkAudioPipewireController_wl.h"
#include "QvkPlayerController_wl.h"
#include "QvkMagnifier_wl.h"

#include "global.h"
#include "QvkDirDialog.h"
#include "QvkFileDialog.h"

#include <QStringList>
#include <QStandardPaths>
#include <QDateTime>
#include <QThread>
#include <QMessageBox>
#include <QDebug>
#include <QStyleFactory>
#include <QLibraryInfo>
#include <QTimer>
#include <QFile>
#include <QToolButton>
#include <QScreen>
#include <QList>
#include <QGuiApplication>
#include <QDesktopServices>
#include <QProcess>
#include <QTime>
#include <QImageWriter>
#include <QCheckBox>
#include <QByteArray>

#include <QtConcurrent> // Wichtig!

// Snapshot
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QVariantMap>
#include <QDesktopServices>
#include <QMessageBox>
#include <QPixmap>
#include <QUrl>
#include <QFileInfo>
// Snapshot

#include "QvkMagnifierPipeWire_wl.h"
#include "QvkMagnifierPortal_wl.h"

QvkMainWindow_wl::QvkMainWindow_wl( QWidget *parent, Qt::WindowFlags f )
    : QMainWindow(parent, f)
    , ui(new Ui::formMainWindow_wl)
{
    bool bo = translator.load( QLocale::system().name(), ":/language" );
    if ( bo == true ) {
        qApp->installTranslator( &translator );
    }

    bo = qtTranslator.load( "qt_" + QLocale::system().name(), QLibraryInfo::path( QLibraryInfo::TranslationsPath ) );
    if ( bo == true ) {
        qApp->installTranslator( &qtTranslator );
    }

    ui->setupUi( this );

    supportedImageFormats();

    QFile fileCSS( ":/pictures/css/css.qss" );
    bool boCSS = fileCSS.open( QFile::ReadOnly | QFile::Text );
    if ( boCSS == false ) {
        qDebug().noquote() << global::nameOutput << "Can not open" << fileCSS.fileName();
    }
    QTextStream streamCSS( &fileCSS );
    qApp->setStyleSheet( streamCSS.readAll() );
    fileCSS.close();

    // Sidebar
    connect( ui->toolButtonScreencast, &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(0); } );
    connect( ui->toolButtonCamera,     &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(1); } );
    connect( ui->toolButtonSnapshot,   &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(2); } );
    connect( ui->toolButtonLog,        &QToolButton::clicked, this, [=]() { ui->tabWidgetSideBar->setCurrentIndex(3);
        slot_log_refresh();
    } );
    ui->tabWidgetSideBar->tabBar()->hide();

    set_WindowTitle();
    ui->tabWidgetScreencast->setCurrentIndex( 0 );
    ui->tabWidgetSideBar->setCurrentIndex( 0 );
    get_system_info();
    get_distributions_info();
    set_CornerWidget();
    set_SpezialSliders();
    vkInformation = new QvkInformation_wl( ui );
    connect(this, &QvkMainWindow_wl::signal_newVideoFilename, vkInformation, [=](QString filename){vkInformation->slot_newVideoFilename(filename);});
    connect(this, &QvkMainWindow_wl::signal_beginRecordTime,  vkInformation, [=](QString beginTime){vkInformation->slot_beginRecordTime(beginTime);});

    vkRegionMargins_wl = new QvkRegionMargins_wl( ui );

    set_RegionChoice();
    set_Connects();
//    set_check_screencast_elements_available();
    vkContainerController_wl = new QvkContainerController_wl( ui );
//    set_check_GIF_convert_elements_available();
    set_check_WEBM_convert_elements_available();

    QvkAudioPipewireController_wl *vkAudioPipewireController_wl = new QvkAudioPipewireController_wl(ui);
    Q_UNUSED(vkAudioPipewireController_wl)

    connect(ui->toolButtonSeparatedAudioTracksReset, &QToolButton::clicked, this, [=](){
        ui->checkBoxSeparatedAudioTracks->setCheckState( Qt::Unchecked);
    });




    ui->pushButtonContinue_wl->setHidden(true);
    // ---------------------- Beginn GStreamer --------------------------
      PipeWire_wl *pipeWire_wl = new PipeWire_wl(this);
      connect(ui->pushButtonStart_wl,
              &QPushButton::clicked,
              portal_wl,
              [this](){
          // Value 1 = MONITOR
          // Value 2 = WINDOW
          uint sourceType = 1;
          if (ui->radioButtonScreencastFullscreen->isChecked()){
              qDebug();
              qDebug().noquote() << global::nameOutput << "Start portal fullscreen";
              sourceType = 1;
          }

          if (ui->radioButtonScreencastWindow->isChecked()){
              qDebug();
              qDebug().noquote() << global::nameOutput << "Start portal window";
              sourceType = 2;
          }

          // Value 1 = HIDDEN;
          // Value 2 = EMBEDDED;
          uint mousecursorONOff = 2;
          if ( ui->checkBoxMouseCursorOnOff->isChecked() == true ) {
              qDebug().noquote() << global::nameOutput << "Mouse cursor is not recording";
              mousecursorONOff = 1;
          }
          portal_wl->slot_startScreenCast(sourceType, mousecursorONOff);
      });

      // Auswahl im Portaldialog wurde getätigt, FD und PATH werden übermittelt
      connect(portal_wl,
              &Portal_wl::signal_portal_fd_path,
              pipeWire_wl,
              [this,
              pipeWire_wl](QString vk_fd, QString vk_path){

          if (sliderScreencastCountDown->value() > 0){
              QvkCountdown_wl vkCountdown_wl;
              vkCountdown_wl.timer->start();
              vkCountdown_wl.animationTimer->start();
              vkCountdown_wl.countValue = sliderScreencastCountDown->value();
              int ret = vkCountdown_wl.exec();
              if (ret == QDialog::Rejected){
                  portal_wl->slot_stopScreenCast();
                  return;
              }
          };

          QString framerate = QString::number(this->sliderFrames->value());
          QString qpMinMax = QString::number(this->sliderOpenh264->value());
          QString keepaliveTime = QString::number(1000/this->sliderFrames->value());
          QString audioEncoder = ui->comboBoxAudioCodec->currentData().toString();
          QString filePath;
          if ((ui->comboBoxFormat->currentText() == "mkv") or (ui->comboBoxFormat->currentText() == "mp4")){
              filePath = global::name +
                      "-" +
                      QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss" ) +
                      "." +
                      ui->comboBoxFormat->currentText();
              filePath = "\"" + ui->lineEditVideoPath->text() + "/" + filePath + "\"";
          }

          // Gif wird im Format mkv aufgenommen und später in gif gewandelt
          if (ui->comboBoxFormat->currentText() == "gif"){
              filePath = global::name +
                      "-" +
                      QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss" ) +
                      ".mkv";
              filePath = "\"" + ui->lineEditVideoPath->text() + "/" + filePath + "\"";
          }

          // Audiogeräteliste
          QStringList audioDeviceslist;
          QList<QCheckBox *> listQCheckBox = ui->scrollAreaWidgetContentsAudioDevices->findChildren<QCheckBox *>();
          for ( int i = 0; i < listQCheckBox.count(); i++ ) {
              QCheckBox *checkBox = listQCheckBox.at(i);
              if ( checkBox->checkState() == Qt::Checked ) {
                  audioDeviceslist << checkBox->accessibleName();
              }
          };

          pipeWire_wl->m_data.vk_fd = vk_fd;
          pipeWire_wl->m_data.vk_path = vk_path;
          pipeWire_wl->m_data.framerate = framerate;
          pipeWire_wl->m_data.keepaliveTime = keepaliveTime;
          pipeWire_wl->m_data.filename = filePath;
          pipeWire_wl->m_data.qpMinMax = qpMinMax;
          pipeWire_wl->m_data.audioEncoder = audioEncoder;
          pipeWire_wl->m_data.audioDevices = audioDeviceslist;

        if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true ) {
            qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized window is checked";
            showMinimized();
        } else {
            qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized window is not checked";
        }

        const int waitSeconds = sliderSecondWaitBeforeRecording->value();
        qDebug().noquote() << global::nameOutput << "SecondWaitBeforeRecording:" << waitSeconds;

        QEventLoop loop;
        QTimer::singleShot(waitSeconds * 1000, &loop, &QEventLoop::quit);
        loop.exec(); // Wartet hier, verarbeitet aber weiterhin GUI-Events (Klicks, Zeichnen)

        // Wird erst nach Ablauf des EventLoop ausgeführt:
        pipeWire_wl->startStream(pipeWire_wl->m_data);
      });

      // StopButton wurde geklickt und der GStreamer stream wird gestoppt
      connect(ui->pushButtonStop_wl,
              &QPushButton::clicked,
              this,
              [this, pipeWire_wl](){
          pipeWire_wl->stopStream();

          // Gui wurde minimiert mit ein showMinimized und wird im folgendem wieder auf dem Bildschirm dargestellt.
          if(ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true){
              // Zerstört das native Wayland-Surface komplett
              destroy();
              // Status bereinigen
              setWindowState(Qt::WindowNoState);
              // Erzeugt ein brandneues Wayland-Surface (Compositor behandelt es wie ein neu geöffnetes Fenster)
              show();
          }
      });

      // Desktop systray KDE roter Punkt entfernen
      connect(ui->pushButtonStop_wl,
              &QPushButton::clicked,
              portal_wl,
              [this](){
          portal_wl->slot_stopScreenCast();
      });

      // Screencast wurde über den Desktop z.b KDE roter Punkt beendet
      connect(portal_wl,
              &Portal_wl::signal_portal_stopped,
              this,
              [this](){
          ui->pushButtonStop_wl->click();
      });

      connect(pipeWire_wl,
              &PipeWire_wl::signal_gst_start,
              this,
              [this](){
          ui->pushButtonStart_wl->setEnabled(false);
          ui->pushButtonStop_wl->setEnabled(true);
          ui->pushButtonPause_wl->setEnabled(true);
      });

      connect(pipeWire_wl,
              &PipeWire_wl::signal_gst_eos,
              this,
              [this](){
          ui->pushButtonStart_wl->setEnabled(true);
          ui->pushButtonStop_wl->setEnabled(false);
          ui->pushButtonPause_wl->setEnabled(false);

          ui->pushButtonPause_wl->setVisible(true);
          ui->pushButtonContinue_wl->setHidden(true);
      });

      connect(ui->pushButtonPause_wl,
              &QPushButton::clicked,
              pipeWire_wl,
              [=](){
          pipeWire_wl->pauseStream();
          ui->pushButtonStop_wl->setEnabled(true);

          ui->pushButtonPause_wl->setHidden(true);
          ui->pushButtonContinue_wl->setVisible(true);
      });

      connect(ui->pushButtonContinue_wl,
              &QPushButton::clicked,
              pipeWire_wl,
              [=](){
          pipeWire_wl->continueStream();
          ui->pushButtonStop_wl->setEnabled(true);

          ui->pushButtonPause_wl->setVisible(true);
          ui->pushButtonContinue_wl->setHidden(true);
      });
      // ---------------------- Ende GStreamer --------------------------


      vkLicenses = new QvkLicenses( ui->pushButtonLicense );
      vkImageFromTabs_wl = new QvkImageFromTabs_wl(ui);
      vkHelpBrowser_wl = new QvkHelpBrowser_wl();
      vkHelpBrowser_wl->set_GuiUi(ui);
      vkHelpBrowser_wl->set_init();

    // Misc
    videoFileSystemWatcher = new QFileSystemWatcher();
    connect(ui->toolButtonVideoPath, &QToolButton::clicked, this, [this](){slot_newVideoPath();});
    connect(ui->lineEditVideoPath, &QLineEdit::textChanged, this, [this](){slot_videoFileSystemWatcherSetNewPath();});
    connect(ui->toolButtonVideoPathReset, &QToolButton::clicked, this, [this](){
        ui->lineEditVideoPath->setText( QStandardPaths::writableLocation( QStandardPaths::MoviesLocation ) );
    });
    connect(videoFileSystemWatcher, &QFileSystemWatcher::directoryChanged, this, [this](QString path){
        checkVideoDirectory(path);
    });

    // About
    ui->labelSourcecodeUrl->setText( "<a href='https://github.com/vkohaupt/vokoscreenNG'>" + tr( "Sourcecode" ) + "</a>" );
    ui->labelWebSiteUrl->setText( "<a href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen.html'>" + tr( "Homepage" ) + "</a>" );
    ui->labelLanguageUrl->setText( "<a href='https://app.transifex.com/vkohaupt/vokoscreen/'>" + tr( "Translations" ) + "</a>" );
    ui->labelDonateUrl->setText( "<a href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen-donate.html'>" + tr( "Donate" ) + "</a>" );

    ui->help_screencast_audiocodec->hide();
    ui->help_screencast_audio->hide();
    ui->help_screencast_frames->hide();
    ui->help_screencast_nomousecursor->hide();
    ui->help_screencast_format->hide();
    ui->help_screencast_videocodec->hide();
    ui->frame_cisco->hide();
    ui->line_cisco->hide();
    ui->label_Upate_tab_2->hide();
    //    ui->widgetLanguageAndHelp->setVisible( false );

    vkConvert_mkv_gif_wl = new QvkConvert_mkv_gif_wl(ui);
    connect(vkConvert_mkv_gif_wl,
            &QvkConvert_mkv_gif_wl::signal_gst_pipeline_finished,
            this,
            [=](){
        this->signal_gst_pipeline_finished();
    });

    connect(vkConvert_mkv_gif_wl,
            &QvkConvert_mkv_gif_wl::signal_gst_stream_start,
            this, [=](){
        ui->pushButtonStop->setDisabled(true);
        ui->pushButtonPause->setDisabled(true);
    });

    QList<QScreen *> screen = QGuiApplication::screens();
    if ( !screen.empty() ) {
        for ( int i = 0; i < screen.size(); i++ ) {
            if ( screen.at(i)->name() == QGuiApplication::primaryScreen()->name() ) {
                qDebug().noquote() << global::nameOutput << "This screen is the primary screen: " << QGuiApplication::primaryScreen()->name();
            } else {
                qDebug().noquote() << global::nameOutput << "Name from screen: " << screen.at(i)->name();
            }
            qDebug().noquote() << global::nameOutput << "DevicePixelRatio:" << screen.at(i)->devicePixelRatio() << " (Normal displays is 1, Retina display is 2)";
            qDebug().noquote() << global::nameOutput << "myDevicePixelRatio:" << vkRegionChoise_wl->myDevicePixelRatio();
            qDebug().noquote() << global::nameOutput << "Screen Resolution width :" << screen.at(i)->geometry().width();
            qDebug().noquote() << global::nameOutput << "Screen Resolution height :" << screen.at(i)->geometry().height();
            qDebug().noquote() << global::nameOutput << "Vertical refresh rate of the screen in Hz:" << screen.at(i)->refreshRate();
            qDebug().noquote() << global::nameOutput << "Screen orientation" << screen.at(i)->orientation();
            qDebug().noquote() << global::nameOutput << "Color depth of the screen: " << screen.at(i)->depth();
            qDebug().noquote() << global::nameOutput << "Model from screen: " << screen.at(i)->model();
            qDebug().noquote() << global::nameOutput << "Manufactur from screen: " << screen.at(i)->manufacturer();
            qDebug().noquote() << global::nameOutput << "SerialNumber from screen: " << screen.at(i)->serialNumber();
        }
    }
    qDebug().noquote();

    vkCameraController_wl = new QvkCameraController_wl(ui);

    vkSystray = new QvkSystray_wl(ui);
    if (QSystemTrayIcon::isSystemTrayAvailable() == true){
        vkSystray->init();
        connect(ui->checkBoxShowInSystray, &QCheckBox::clicked, vkSystray, [this](bool value){vkSystray->setVisible(value);});
        connect(vkSystray, &QvkSystray_wl::signal_SystemtrayIsClose, vkSystray, [this](){show(); close();});
        connect(vkSystray, &QSystemTrayIcon::activated, this, [=](){
            if(isHidden() == false){
                show(); hide();
            }else{
                show();
            }
        });

        // Camera checked oder unchecked muß nun an das richtige Menü im Systray gesendet werden
        // Ok funktioniert
        connect(vkCameraController_wl,
                &QvkCameraController_wl::signal_forSystrayCameraOnOff,
                vkSystray,
                [this](QCheckBox *checkBox){
            QList<QAction *> listAction = vkSystray->findChildren<QAction *>();
            for(int i = 0; i < listAction.count(); i++ ){
                QAction *action = listAction.at(i);
                if(checkBox->objectName() == action->data()){
                    action->setChecked(checkBox->isChecked());
                    break;
                }
            }
        });

        // Disable all other cameras wenn camera is checked
        // Ok funktioniert
        connect(vkCameraController_wl,
                &QvkCameraController_wl::signal_forSystrayCameraOnOff,
                vkSystray,
                [this](QCheckBox *checkBox){
            QList<QAction *> listAction = vkSystray->findChildren<QAction *>();
            for(int i = 0; i < listAction.count(); i++ ){
                QAction *action = listAction.at(i);
                if(checkBox->objectName() != action->data()){
                    if(action->data().toString().contains("checkBoxCameraVideoID_") == true){
                        action->setDisabled(true);
                    }
                }
            }
        });

        // Enable all cameras wenn camera is unchecked -
        // OK funktioniert
        connect(vkCameraController_wl,
                &QvkCameraController_wl::signal_forSystrayCameraOnOff,
                vkSystray,
                [this](QCheckBox *checkBox){
            QList<QAction *> listAction = vkSystray->findChildren<QAction *>();
            for(int i = 0; i < listAction.count(); i++ ){
                QAction *action = listAction.at(i);
                if(checkBox->isChecked() == false){
                    if(action->data().toString().contains("checkBoxCameraVideoID_") == true){
                        action->setEnabled(true);
                    }
                }
            }
        });

        // Signal wird an Systray geschickt wenn eine Camera hinzugefügt wurde
        // OK funktioniert
        connect(vkCameraController_wl,
                &QvkCameraController_wl::signal_forSystrayCameraAdded,
                vkSystray,
                [this](QCheckBox *checkBox){
            vkSystray->set_cameraAdded(checkBox);
        });

        // Signal wird an Systray geschickt wenn eine Camera entfernt wurde
        // Ok funktioniert
        connect(vkCameraController_wl,
                &QvkCameraController_wl::signal_forSystrayCameraRemoved,
                vkSystray,
                [this](QString value){
            QList<QAction *> listAction = vkSystray->findChildren<QAction *>();
            for(int i = 0; i < listAction.count(); i++ ){
                QAction *action = listAction.at(i);
                if(value.section(":::", 0, 0) == action->data().toString().section("_", 1, 1)){
                    action->deleteLater();
                    break;
                }
            }
        });

        // Signal ON OFF kommt von Systray
        // Ok funktioniert
        connect(vkSystray,
                &QvkSystray_wl::signal_cameraOnOff,
                vkSystray,
                [this](QCheckBox *checkBoxSystray){
            QCheckBox *checkBox = nullptr;
            QList<QCheckBox *> listCheckBox = ui->centralwidget->findChildren<QCheckBox *>();
            for(int i = 0; i < listCheckBox.count(); i++){
                checkBox = listCheckBox.at(i);
                if(checkBox->objectName() == checkBoxSystray->objectName()){
                    checkBox->click();
                    break;
                }
            }
        });

        // Wenn Stop geklickt wurde geht Signal an Systray
        connect(this,
                &QvkMainWindow_wl::signal_gst_pipeline_finished,
                vkSystray,
                [=](){
            vkSystray->slot_gstPipelineFinished();
        });
    }

    vkCameraController_wl->init();


    QvkPlayerController_wl *vkPlayerController_wl = new QvkPlayerController_wl(ui);
    connect(ui->pushButtonPlay,
            &QPushButton::clicked,
            this, [=](){
        QDir dir(ui->lineEditVideoPath->text());
        QStringList filters;
        filters << global::name + "*";
        QStringList videoFileList = dir.entryList(filters, QDir::Files, QDir::Time);
        QString string;
        string.append(ui->lineEditVideoPath->text());
        string.append("/");
        string.append(videoFileList.at(0));
        vkPlayerController_wl->init();
        vkPlayerController_wl->setMediaFile(string);
        vkPlayerController_wl->show();
        vkPlayerController_wl->ui->pushButtonStop->click();
        vkPlayerController_wl->ui->pushButtonPlay->click();
    });

    // Sprachen in ComboBox einlesen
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
    connect(ui->comboBoxLanguage,
            &QComboBox::currentIndexChanged,
            this,
            [=](int index){
        slot_languageChanged(index);
    });

    // ------------------------- Magnifier --------------------------------------------

    QvkMagnifier_wl *vkMagnifier_wl = new QvkMagnifier_wl;
    QvkMagnifierPortal_wl *vkMagnifierPortal_wl = new QvkMagnifierPortal_wl;
    QvkMagnifierPipeWire_wl *vkMagnifierPipeWire_wl = new QvkMagnifierPipeWire_wl;

    connect(ui->checkBoxMagnifier,
            &QCheckBox::clicked,
            this,
            [this, vkMagnifierPortal_wl, vkMagnifier_wl](bool bo){
        if (bo == true){
            // Value 1 = MONITOR
            // Value 2 = WINDOW
            uint sourceType = 1;

            // Value 1 = HIDDEN;
            // Value 2 = EMBEDDED;
            uint mousecursorONOff = 1;

            vkMagnifierPortal_wl->slot_startScreenCast(sourceType, mousecursorONOff);
        }else{
            vkMagnifierPortal_wl->slot_stopScreenCast();
            vkMagnifier_wl->clearMask();
            vkMagnifier_wl->mouseUnderMagnifier = false;
            vkMagnifier_wl->close();
        }
    });

    // Im Portaldialog wurde Fullscreen ausgewählt und fd und path wird an pipewire gesendet
    connect(vkMagnifierPortal_wl,
            &QvkMagnifierPortal_wl::signal_portal_fd_path,
            this,
            [vkMagnifierPipeWire_wl, vkMagnifier_wl](QString vk_fd, QString vk_path){
        vkMagnifierPipeWire_wl->startStream(vk_fd, vk_path);
        vkMagnifier_wl->show();
    });

    // Lupe wurde über den Desktop z.b KDE roter Punkt beendet
    connect(vkMagnifierPortal_wl,
            &QvkMagnifierPortal_wl::signal_portal_stopped,
            this,
            [vkMagnifier_wl, this](){
        vkMagnifier_wl->close();
        ui->checkBoxMagnifier->setChecked(false);
    });

    // Bild wurde von der pipewiresrc empfangen und wird an die Lupe weitergeleitet
    connect(vkMagnifierPipeWire_wl,
            &QvkMagnifierPipeWire_wl::signal_frameReceived,
            vkMagnifier_wl,
            [vkMagnifier_wl](QImage image){
          vkMagnifier_wl->slot_setCurrentPicture(image);
    });

    // Restore Token in den Settings speichern
    connect(vkMagnifierPortal_wl,
            &QvkMagnifierPortal_wl::signal_portal_restoretoken,
            this,
            [vkMagnifierPortal_wl](QString token){
        QvkSettings_wl vkSettings_wl;
        vkSettings_wl.saveMagnifierRestoreToken(token);
    });
    // -----------------------------------------------------------------

    ui->checkBoxMagnifier->setEnabled(false);
    vkSettings_wl.readAll( ui, this );
    vkSettings_wl.readAreaScreencast( vkRegionChoise_wl );
    ui->checkBoxMagnifier->setEnabled(true);
    checkVideoDirectory(ui->lineEditVideoPath->text());

    // Hint: Settings X und Y für die Camera werden eingelesen in
    // QvkCameraSurface_wl::QvkCameraSurface_wl()

    // Hint: Settings für Audiogeräte werden eingelesen in
    // QvkAudioPipewireController_wl::init()
}


QvkMainWindow_wl::~QvkMainWindow_wl()
{
}


void QvkMainWindow_wl::closeEvent( QCloseEvent *event )
{
    Q_UNUSED(event);


    qDebug();
    qDebug().noquote() << global::nameOutput << "QvkMainWindow_wl::closeEvent Begin close";

    ui->pushButtonStop->click();
    vkSettings_wl.saveAll( ui, this );
    vkSettings_wl.saveAreaScreencast( vkRegionChoise_wl->get_XRecordArea() / vkRegionChoise_wl->screen()->devicePixelRatio(),
                                      vkRegionChoise_wl->get_YRecordArea() / vkRegionChoise_wl->screen()->devicePixelRatio(),
                                      vkRegionChoise_wl->get_WidthRecordArea() / vkRegionChoise_wl->screen()->devicePixelRatio(),
                                      vkRegionChoise_wl->get_HeightRecordArea() / vkRegionChoise_wl->screen()->devicePixelRatio()
                                      );

    // Gespeichert in den Settings wird es siehe QvkCameraSingle_wl::slot_checkBoxCameraOnOff
    QList<QCheckBox *> listCheckBoxCameraOnOff = ui->centralwidget->findChildren<QCheckBox *>();
    for(int i = 0; i < listCheckBoxCameraOnOff.count(); i++){
        QCheckBox *checkBoxCameraOnOff = listCheckBoxCameraOnOff.at(i);
        if(checkBoxCameraOnOff->objectName().contains("checkBoxCameraVideoID_")){
            if(checkBoxCameraOnOff->isChecked() == true){
                checkBoxCameraOnOff->click();
            }
        }
    }

    vkSystray->deleteLater();
    vkHelpBrowser_wl->deleteLater();

    // Audio Levelmeter ausschalten da das Programm zum Schluß hin sonst abstürtzt.
    QList<QToolButton *> list = ui->scrollAreaAudioDevice->findChildren<QToolButton *>();
    for(int i = 0; i < list.count(); i++){
        QToolButton *toolButton = list.at(i);
        if (toolButton->isChecked()){
            toolButton->click();
        }
    }

    qDebug().noquote() << global::nameOutput << "QvkMainWindow_wl::closeEvent End close";
}


void QvkMainWindow_wl::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange){
        ui->retranslateUi(this);

        ui->labelSourcecodeUrl->setText("<a style=color:#3daee9 href='https://github.com/vkohaupt/vokoscreenNG'>" + tr("Sourcecode") + "</a>");
        ui->labelWebSiteUrl->setText("<a style=color:#3daee9; href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen.html'>" + tr("Homepage") + "</a>");
        ui->labelLanguageUrl->setText("<a style=color:#3daee9; href='https://app.transifex.com/vkohaupt/vokoscreen/'>" + tr("Translations") + "</a>");
        ui->labelDonateUrl->setText("<a style=color:#3daee9; href='https://linuxecke.volkoh.de/vokoscreen/vokoscreen-donate.html'>" + tr("Donate") + "</a>");

        vkLicenses->ui->retranslateUi(vkLicenses);
        /*
        vkHelp->uiHelp->retranslateUi( vkHelp );
        if (is_systemTrayAvailable == true){
            vkSystray->setMenuText();
        }
        */
    } else {
        QWidget::changeEvent(event);
    }
}


// Checkt den Videoordner.
// Wenn dieser keine Datei beinhaltet die vokoscreeNG unterstützt
// wird der Playbutton disabled ansonsten enabled
void QvkMainWindow_wl::checkVideoDirectory(QString path)
{
    QDir dir(path);
    QStringList filters;
    for (int i = 0; i < ui->comboBoxFormat->count(); ++i) {
        filters << "*." + ui->comboBoxFormat->itemText(i);
    }
    dir.setNameFilters(filters);
    QStringList list = dir.entryList(filters, QDir::Files);
    if (list.empty()){
        ui->pushButtonPlay->setEnabled(false);
    } else {
        ui->pushButtonPlay->setEnabled(true);
    }
}

// Language is changed from combobox
void QvkMainWindow_wl::slot_languageChanged( int )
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

    // Dialoge
    bool bo = qtTranslator.load( "qt_" + language, QLibraryInfo::path( QLibraryInfo::TranslationsPath ) );
    if ( bo == true ) {
        QCoreApplication::installTranslator( &qtTranslator );
    }
}


void QvkMainWindow_wl::slot_log_refresh()
{
    QFile file(vkLogController_wl->get_log_filePath());
    bool bo = file.open(QIODevice::ReadOnly);
    if(bo == false){
        qDebug().noquote() << global::nameOutput << "[QvkMainWindow_wl::slot_log_refresh] Can not open" << file.fileName();
        return;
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


QString QvkMainWindow_wl::get_pipewire_version()
{
    if(get_currentPackageFormat() == PackageFormat::Flatpak){
        QString app = "flatpak-spawn";
        QString version = "";
        QProcess process;
        process.setProcessChannelMode( QProcess::MergedChannels );
        process.start( app,  QStringList() << "--host" << "/usr/bin/pipewire" << "--version" );
        if ( process.waitForFinished( 30000 ) ) {
            QString text( process.readAll() );
            QStringList list = text.split( "\n" );
            version = list.at(1).section( " ", 3 );
        }
        return version;
    } else {
        QString app = "pipewire";
        QString version = "";
        QProcess process;
        process.setProcessChannelMode( QProcess::MergedChannels );
        process.start( app,  QStringList() << "--version" );
        if ( process.waitForFinished( 30000 ) ) {
            QString text( process.readAll() );
            QStringList list = text.split( "\n" );
            version = list.at(1).section( " ", 3 );
        }
        return version;
    }
}


void QvkMainWindow_wl::get_distributions_info()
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


QString QvkMainWindow_wl::get_KDE_Version()
{
    QString version;

    QString desktop = qgetenv( "XDG_CURRENT_DESKTOP" );
    if ( desktop == "KDE") {
        version = qgetenv( "KDE_SESSION_VERSION" );
    }

    return version;
}


QString QvkMainWindow_wl::get_stringPackageFormat()
{
    if (get_currentPackageFormat() == PackageFormat::AppImage){
        return "AppImage";
    }
    if (get_currentPackageFormat() == PackageFormat::Flatpak){
        return "Flatpak";
    }
    return "Nativ";
}


QvkMainWindow_wl::PackageFormat QvkMainWindow_wl::get_currentPackageFormat()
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


void QvkMainWindow_wl::set_WindowTitle()
{
    setWindowTitle( global::name + " " + global::version );
    QIcon icon( QString::fromUtf8( ":/pictures/logo/logo.png" ) );
    setWindowIcon( icon );
}


void QvkMainWindow_wl::get_system_info()
{
    qDebug().noquote() << global::nameOutput << "Version:" << global::version;
    qDebug().noquote() << global::nameOutput << "Packageformat:" << get_stringPackageFormat();
    qDebug().noquote() << global::nameOutput << "Locale:" << QLocale::system().name();
    QDateTime dateTime = QDateTime::currentDateTime();
    qDebug().noquote() << global::nameOutput << "Log from:" << dateTime.toString( "yyyy-MM-dd hh:mm:ss" );
    QLocale locale;
    qDebug().noquote() << global::nameOutput << "Country:" << QLocale::territoryToString( locale.territory() );
    qDebug().noquote() << global::nameOutput << "Qt:" << qVersion();
    qDebug().noquote() << global::nameOutput << gst_version_string();
    qDebug().noquote() << global::nameOutput << "Pipewire version:" << get_pipewire_version();
    qDebug().noquote() << global::nameOutput << "Operating system:" << QSysInfo::prettyProductName();
    qDebug().noquote() << global::nameOutput << "CPU Architecture:" << QSysInfo::currentCpuArchitecture();
    qDebug().noquote() << global::nameOutput << "Count CPU:" << QThread::idealThreadCount();
    qDebug().noquote() << global::nameOutput << global::name << "running as:" << QGuiApplication::platformName() << "client";
    qDebug().noquote() << global::nameOutput << global::name << "running on:" << qgetenv( "XDG_SESSION_TYPE" ).toLower();
    qDebug().noquote() << global::nameOutput << "Desktop:" << qgetenv( "XDG_CURRENT_DESKTOP" );
    if ( qgetenv( "XDG_CURRENT_DESKTOP" ) == "KDE" ) {
        qDebug().noquote() << global::nameOutput << "KDE Version:" << get_KDE_Version();
        if ( get_KDE_Version() >= "6" ) {
            ui->radioButtonScreencastFullscreen->setText( ui->radioButtonScreencastFullscreen->text() +
                                                          " / " +
                                                          ui->radioButtonScreencastArea->text() );
            ui->radioButtonScreencastArea->hide();
            ui->toolButtonScreencastAreaReset->hide();
        }
    }
    if ( QSystemTrayIcon::isSystemTrayAvailable() == true ) {
        qDebug().noquote() << global::nameOutput << "Systray: Supported";
    } else {
        qDebug().noquote() << global::nameOutput << "Systray: Not supported";
    }
    qDebug().noquote() << global::nameOutput << "Icon-Theme:" << QIcon::themeName();
    qDebug().noquote() << global::nameOutput << "Styles:" << QStyleFactory::keys();
    qDebug().noquote() << global::nameOutput << "Qt-PluginsPath:     " << QLibraryInfo::path( QLibraryInfo::PluginsPath );
    qDebug().noquote() << global::nameOutput << "Qt-TranslationsPath:" << QLibraryInfo::path( QLibraryInfo::TranslationsPath );
    qDebug().noquote() << global::nameOutput << "Qt-LibraryPath:     " << QLibraryInfo::path( QLibraryInfo::LibrariesPath );
    qDebug().noquote() << global::nameOutput << "SettingsPath:" << vkSettings_wl.getFileName();
    qDebug().noquote() << global::nameOutput << "LogPath:" << vkLogController_wl->get_log_filePath();

    // Clear all settings if checkBoxResetAtNextStart is set
    QString folderName_wl = global::name;
    QString fileName_wl = global::name + "_wl";
    QString groupName_wl = global::name + "_wl";
    QSettings setting( QSettings::IniFormat, QSettings::UserScope, folderName_wl, fileName_wl, nullptr );
    setting.beginGroup( groupName_wl );
    QList<QCheckBox *> listCheckBoxReset = ui->centralwidget->findChildren<QCheckBox *>();
    for ( int i = 0; i < listCheckBoxReset.count(); i++ ) {
        QCheckBox *checkBox = listCheckBoxReset.at(i);
        if ( ( checkBox->objectName() == "checkBoxResetAtNextStart" ) and
             ( setting.value( checkBox->objectName(), false ).toBool() == true ) )
        {
            setting.clear();
        }
    }
    setting.endGroup();

    qDebug().noquote() << global::nameOutput << "Default Videopath:" << QStandardPaths::writableLocation( QStandardPaths::MoviesLocation );
    if ( vkSettings_wl.getVideoPath().isEmpty() == true ) {
        qDebug().noquote() << global::nameOutput << "User Videopath:" << QStandardPaths::writableLocation( QStandardPaths::MoviesLocation );;
    } else {
        qDebug().noquote() << global::nameOutput << "User Videopath:" << vkSettings_wl.getVideoPath();
    }
    qDebug().noquote() << global::nameOutput << "Default Picturepath:" << QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );
    if ( vkSettings_wl.getPicturePath().isEmpty() == true ) {
        qDebug().noquote() << global::nameOutput << "User Picturepath:" << QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );;
    } else {
        qDebug().noquote() << global::nameOutput << "User Picturepath:" << vkSettings_wl.getPicturePath();
    }
    qDebug().noquote();
}


void QvkMainWindow_wl::set_CornerWidget()
{
    QList<QTabWidget *> list;
    list << ui->tabWidgetScreencast;
    list << ui->tabWidgetCamera;
    list << ui->tabWidgetSnapshot;
    list << ui->tabWidgetLog;

    QString cornerPicture;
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

    QPixmap pixmap( cornerPicture );
    pixmap = pixmap.scaled( QSize( 48, 48 ), Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

    for ( int i = 0; i < list.count(); i++ ) {
        QLabel *label = new QLabel();
        label->setPixmap( pixmap );
        label->setEnabled( false );
        QTabWidget *tabWidget = list.at( i );
        tabWidget->setCornerWidget( label, Qt::TopRightCorner );
    }
}


void QvkMainWindow_wl::set_Connects()
{
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->pushButtonStart->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->radioButtonScreencastFullscreen->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->radioButtonScreencastWindow->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->radioButtonScreencastArea->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->frameVideoPath->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->toolButtonScreencastAreaReset->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->frame_video->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->frame_audio->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){ui->frame_3->setDisabled(true);});
    connect(ui->pushButtonStart, &QPushButton::clicked, vkRegionMargins_wl, [=](){vkRegionMargins_wl->whatWasClicked = "pushButtonStart";});
    connect(ui->pushButtonStart, &QPushButton::clicked, this,               [=](){whatWasClicked = "pushButtonStart";});
    connect(ui->pushButtonStart, &QPushButton::clicked, this, [=](){slot_pre_portal_start();});
    connect(vkRegionMargins_wl,  &QvkRegionMargins_wl::signal_regionMargins, this, [=](){slot_portal_start();});

    connect(ui->pushButtonStop, &QPushButton::clicked, this, [=](){slot_stop();});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->pushButtonStop->setDisabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->pushButtonStart->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->pushButtonPause->setDisabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->radioButtonScreencastFullscreen->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->radioButtonScreencastWindow->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->radioButtonScreencastArea->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->frameVideoPath->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->frame_video->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->frame_audio->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){ui->frame_3->setEnabled(true);});
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){
        if (ui->radioButtonScreencastArea->isChecked() == true){
            ui->toolButtonScreencastAreaReset->setEnabled(true);
        };
    });
    connect(this, &QvkMainWindow_wl::signal_gst_pipeline_finished, this, [=](){portal_wl->slot_stopScreenCast();});

    connect(ui->pushButtonPause, &QPushButton::clicked, this, [=](){slot_Pause();});
    connect(ui->pushButtonPause, &QPushButton::clicked, this, [=](){ui->pushButtonPause->hide();});
    connect(ui->pushButtonPause, &QPushButton::clicked, this, [=](){ui->pushButtonContinue->show();});
    connect(ui->pushButtonPause, &QPushButton::clicked, this, [=](){ui->pushButtonStop->setDisabled(true);});
    connect(ui->pushButtonPause, &QPushButton::clicked, this, [=](){ui->pushButtonContinue->setEnabled(true);});

    connect(ui->pushButtonContinue, &QPushButton::clicked, this, [=](){slot_Continue();});
    connect(ui->pushButtonContinue, &QPushButton::clicked, this, [=](){ui->pushButtonContinue->setDisabled(true);});
    connect(ui->pushButtonContinue, &QPushButton::clicked, this, [=](){ui->pushButtonContinue->hide();});
    connect(ui->pushButtonContinue, &QPushButton::clicked, this, [=](){ui->pushButtonPause->show();});
    connect(ui->pushButtonContinue, &QPushButton::clicked, this, [=](){ui->pushButtonStop->setEnabled(true);});
    ui->pushButtonContinue->hide();

    connect(ui->pushButtonOpenfolder, &QPushButton::clicked, this, [=](){slot_folder();});
    connect(ui->pushButtonSnapshot_2, &QPushButton::clicked, this, [=](){ui->pushButtonSnapshot->click();});
    connect(ui->pushButtonSnapshotOpenFolder_2, &QPushButton::clicked, this, [=](){ui->pushButtonSnapshotOpenFolder->click();});

    connect(ui->radioButtonScreencastFullscreen, &QRadioButton::clicked, this, [=](){ui->toolButtonScreencastAreaReset->setDisabled(true);});
    connect(ui->radioButtonScreencastWindow,     &QRadioButton::clicked, this, [=](){ui->toolButtonScreencastAreaReset->setDisabled(true);});
    connect(ui->radioButtonScreencastArea,       &QRadioButton::clicked, this, [=](){ui->toolButtonScreencastAreaReset->setEnabled(true);});

//    connect(portal_wl, &Portal_wl::signal_portal_fd_path, this, [=](QString vk_fd, QString vk_path){slot_pre_start(vk_fd,vk_path);});
//    connect(portal_wl, &Portal_wl::signal_portal_aborted, this, [=](){slot_portal_dialog_aborted();});

    connect(ui->toolButtonScreencastAreaReset, &QToolButton::clicked, this, [=](){vkRegionChoise_wl->slot_areaReset();});
    connect(ui->toolButtonFramesReset,         &QToolButton::clicked, this, [=](){sliderFrames->setValue(25);});
    connect(ui->toolButtonOpenh264Reset,       &QToolButton::clicked, this, [=](){sliderOpenh264->setValue(23);});

    connect(ui->pushButtonSnapshot, &QPushButton::clicked, vkRegionMargins_wl, [=](){vkRegionMargins_wl->whatWasClicked = "pushButtonSnapshot";});
    connect(ui->pushButtonSnapshot, &QPushButton::clicked, this,               [=](){whatWasClicked = "pushButtonSnapshot";});
    connect(ui->pushButtonSnapshot, &QPushButton::clicked, this,               [=](){slot_snapshotHideBeforeRecording();});
    connect(ui->pushButtonSnapshotOpenFolder, &QPushButton::clicked, this,     [=](){slot_path_to_snapshot_folder();});

    connect(ui->toolButtonSnapshotFormatsReset, &QPushButton::clicked, this, [=](){
        ui->comboBoxSnapshotImageFormats->setCurrentText("png");});
    connect(ui->toolButtonSnapshotHideBeforeRecordingReset, &QPushButton::clicked, this, [=](){
        ui->checkBoxSnapshotHideBeforeRecording->setChecked(false);});
    QvkSpezialSlider *spezialSlider = ui->centralwidget->findChild<QvkSpezialSlider *>( "sliderWaitBeforeSnapshot" );
    connect(ui->toolButtonSnapshotSecondsWaitBeforeRecordingReset, &QPushButton::clicked, this, [=](){
        spezialSlider->setValue(4);});

    connect(ui->pushButton_log_openfolder, &QPushButton::clicked, this, [=](){slot_log_folder();});
    connect(ui->pushButton_log_refresh,    &QPushButton::clicked, this, [=](){slot_log_refresh();});

    connect(this, &QvkMainWindow_wl::signal_gst_eos, this, [=](){
        if ((ui->comboBoxFormat->currentText() == "mkv") or (ui->comboBoxFormat->currentText() == "mp4")){
            emit signal_gst_pipeline_finished();
        }
        if (ui->comboBoxFormat->currentText() == "gif"){
            vkConvert_mkv_gif_wl->slot_convert_mkv_to_gif(newConvertVideoFileName);
        }
    });

    connect(ui->pushButtonDonate, &QPushButton::clicked, this, [this](){
        QDesktopServices::openUrl(QUrl("https://linuxecke.volkoh.de/vokoscreen/vokoscreen-donate.html"));
    });
}


void QvkMainWindow_wl::slot_snapshotHideBeforeRecording() {
    if ( ui->checkBoxSnapshotHideBeforeRecording->isChecked() == true ) {
        qDebug().noquote() << global::nameOutput << "[Snapshot]" << "Hide this window is checked";
        showMinimized();
        hide();
    } else {
        qDebug().noquote() << global::nameOutput << "[Snapshot]" << "Hide this window is not checked";
    }
    QvkSpezialSlider *spezialSlider = ui->centralwidget->findChild<QvkSpezialSlider *>( "sliderWaitBeforeSnapshot" );
    QTimer::singleShot( spezialSlider->value() * 100, Qt::PreciseTimer, this, [=](){slot_pushButton_snapshot();});
}


void QvkMainWindow_wl::slot_pushButton_snapshot()
{
    // https://pythonhosted.org/txdbus/dbus_overview.html
    // https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Screenshot.html#
    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface *i = new QDBusInterface("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Screenshot", bus, nullptr);

    QVariantMap options;
    if ( ui->checkBox_snapshot_interactive->isChecked() == false ) {
        options["interactive"] = false;
    } else {
        options["interactive"] = true;
    }
    QDBusReply<QDBusObjectPath> reply = i->call( "Screenshot", "", options );

    if( reply.isValid() ) {
        bus.connect( "", reply.value().path(), "org.freedesktop.portal.Request", "Response", this, SLOT( slot_handle_response_snapshot(uint,QVariantMap) ) );
        qDebug().noquote() << global::nameOutput << "[Snapshot]" << reply.value().path();
    } else {
        qDebug().noquote() << global::nameOutput << "[Snapshot] Something is wrong: " << reply.error();
    }
}


void QvkMainWindow_wl::slot_handle_response_snapshot( uint responseCode, QVariantMap results )
{
    if ( responseCode == 0 ) {
        QUrl url( results["uri"].toString() );
        QFileInfo fileInfo( url.toLocalFile() );
        path_to_snapshot_folder = fileInfo.absolutePath();
        QString filePath_org = fileInfo.absoluteFilePath();

        if ( filePath_org > "" ) {
            if ( whatWasClicked == "pushButtonSnapshot" ) {
                QPixmap pixmap = QPixmap( filePath_org );
                QString filePath_new = path_to_snapshot_folder +
                        "/" +
                        global::name +
                        "-" +
                        QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss.zzz" ) +
                        "." +
                        ui->comboBoxSnapshotImageFormats->currentText().toUtf8();
                pixmap.save( filePath_new );

                QFile file( filePath_org );
                file.remove();

                if ( ui->checkBoxSnapshotShowBallonInSystray->isChecked() == true ) {
                    QvkShowMessage_wl *vkShowMessage_wl = new QvkShowMessage_wl();
                    vkShowMessage_wl->set_StatusIcon( ":/pictures/snapshot/snapshot.png" );
                    vkShowMessage_wl->set_Image( filePath_new );
                    vkShowMessage_wl->set_timeOut( 10000 );
                    vkShowMessage_wl->set_text("");
                    vkShowMessage_wl->set_WindowTitle( "Snapshot" );
                    vkShowMessage_wl->set_folderPath( path_to_snapshot_folder );
                }

                qDebug().noquote() << global::nameOutput << "[Snapshot] Saved under:" << filePath_new;
            }
        }
    } else {
        qDebug().noquote() << global::nameOutput << "[Snapshot] Unable to take a screenshot" << results["uri"];
    }

    show();
}


void QvkMainWindow_wl::slot_path_to_snapshot_folder()
{
    if ( path_to_snapshot_folder == "" ) {
        path_to_snapshot_folder = QStandardPaths::writableLocation( QStandardPaths::PicturesLocation );
    }

    if ( QDesktopServices::openUrl( QUrl( "file:///" + path_to_snapshot_folder, QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


void QvkMainWindow_wl::supportedImageFormats()
{
    QList<QByteArray> listFormats = QImageWriter::supportedImageFormats();
    if ( listFormats.empty() == false ) {
        for ( int x = 0; x < listFormats.count(); x++ ) {
            ui->comboBoxSnapshotImageFormats->addItem( QString( listFormats.at(x) ) );
        }
    }

    ui->comboBoxSnapshotImageFormats->setCurrentIndex( ui->comboBoxSnapshotImageFormats->findText( "png" ) );
}

//------------------------------------------------
//             pushButtonStart
//                   |
//            slot_pre_portal_start
//                   |
//            slot_portal_start
//                   |
//     portal_wl->slot_startScreenCast
//                   |
//           "Show Portal Dialog"
//             |             |
//          Accepted       Cancel
//             |             |
//      slot_pre_start  slot_portal_dialog_aborted
//             |
//         Countdown
//          |     |
//     Accepted Cancel
//        |
//
//------------------------------------------------

void QvkMainWindow_wl::slot_pre_portal_start()
{
    qDebug().noquote() << global::nameOutput << "[QvkMainWindow_wl] slot_pre_portal_start()";

    if ( ui->radioButtonScreencastArea->isChecked() ) {
        vkRegionMargins_wl->setVisible(true);
        vkRegionMargins_wl->slot_singleShot(true);
    }

    if ( ui->radioButtonScreencastWindow->isChecked() ) {
        slot_portal_start();
    }

    if ( ui->radioButtonScreencastFullscreen->isChecked() ) {
        slot_portal_start();
    }
}


void QvkMainWindow_wl::slot_portal_start()
{
    // Value 1 = MONITOR
    // Value 2 = WINDOW
    uint sourceType = 1;
    if ( ui->radioButtonScreencastFullscreen->isChecked() ) {
        qDebug();
        qDebug().noquote() << global::nameOutput << "Start portal fullscreen";
        sourceType = 1;
    }

    if ( ui->radioButtonScreencastWindow->isChecked() ) {
        qDebug();
        qDebug().noquote() << global::nameOutput << "Start portal window";
        sourceType = 2;
    }

    if ( ui->radioButtonScreencastArea->isChecked() ) {
        qDebug();
        qDebug().noquote() << global::nameOutput << "Start portal area";
        sourceType = 1;
    }

    // Value 1 = HIDDEN;
    // Value 2 = EMBEDDED;
    uint mousecursorONOff = 2;
    if ( ui->checkBoxMouseCursorOnOff->isChecked() == true ) {
        qDebug().noquote() << global::nameOutput << "Mouse cursor is not recording";
        mousecursorONOff = 1;
    }

    if ( ui->checkBoxMouseCursorOnOff->isChecked() == false ) {
        qDebug().noquote() << global::nameOutput << "Mouse cursor is recording";
        mousecursorONOff = 2;
    }

    portal_wl->slot_startScreenCast( sourceType, mousecursorONOff );
}


QString QvkMainWindow_wl::get_Area_Videocrop()
{
    QString videocrop = "";
    vkRegionChoise_wl->set_recordMode( true );
    int divTop = 0;
    int divRight = 0;
    int divBottom = 0;
    int divLeft = 0;

    divTop    = vkRegionMargins_wl->get_top();
    divRight  = vkRegionMargins_wl->get_right();
    divBottom = vkRegionMargins_wl->get_bottom();
    divLeft   = vkRegionMargins_wl->get_left();

    QString top    = QString::number( vkRegionChoise_wl->get_YRecordArea() + divTop );
    QString right  = QString::number( vkRegionChoise_wl->get_width_from_window() - ( vkRegionChoise_wl->get_XRecordArea() + vkRegionChoise_wl->get_WidthRecordArea() - divRight ) );
    QString bottom = QString::number( vkRegionChoise_wl->get_height_from_window() - ( vkRegionChoise_wl->get_YRecordArea() + vkRegionChoise_wl->get_HeightRecordArea() - divBottom ) );
    QString left   = QString::number( vkRegionChoise_wl->get_XRecordArea() + divLeft );
    videocrop = "videocrop top=" + top + " " + "right=" + right + " " + "bottom=" + bottom + " " + "left=" + left;

    qDebug().noquote() << global::nameOutput << "Area crop from the screen"
                       << vkRegionChoise_wl->screen()->name() + ","
                       << vkRegionChoise_wl->screen()->manufacturer() + ","
                       << vkRegionChoise_wl->screen()->model() + ","
                       << QString::number( vkRegionChoise_wl->screen()->size().width() ) + "x" + QString::number( vkRegionChoise_wl->screen()->size().height() ) + videocrop;

    return videocrop;
}


void QvkMainWindow_wl::slot_pre_start( QString vk_fd, QString vk_path )
{

    if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true ) {
        qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized this window is checked";
        showMinimized();
    } else {
        qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized this window is not checked";
    }

    if ( sliderScreencastCountDown->value() > 0 ) {
        QvkCountdown_wl vkCountdown_wl;
        vkCountdown_wl.timer->start();
        vkCountdown_wl.animationTimer->start();
        vkCountdown_wl.countValue = sliderScreencastCountDown->value();
        int ret = vkCountdown_wl.exec();

        if ( ret == QDialog::Accepted ) {
            if ( QSystemTrayIcon::isSystemTrayAvailable() == true ) {
                vkSystray->startAction->setDisabled(true);
                vkSystray->stopAction->setEnabled(true);
                vkSystray->pauseAction->setEnabled(true);
                vkSystray->continueAction->setDisabled(true);
                vkSystray->slot_setRecordIcon();
            }
            slot_start_gst( vk_fd, vk_path );
        }

        if ( ret == QDialog::Rejected ) {
            ui->pushButtonStart->setEnabled( true );
            ui->pushButtonStop->setDisabled( true );
            ui->radioButtonScreencastFullscreen->setEnabled( true );
            ui->radioButtonScreencastWindow->setEnabled( true );
            ui->radioButtonScreencastArea->setEnabled( true );
            if ( ui->radioButtonScreencastArea->isChecked() == true ){
                ui->toolButtonScreencastAreaReset->setEnabled( true );
            }
            ui->frameVideoPath->setEnabled( true );
            ui->frame_video->setEnabled( true );
            ui->frame_audio->setEnabled( true );
            ui->frame_3->setEnabled( true );
            if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true ) {
                qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized this window is checked";
                hide();
                show();
            }
            if ( QSystemTrayIcon::isSystemTrayAvailable() == true ) {
                vkSystray->startAction->setEnabled(true);
                vkSystray->stopAction->setDisabled(true);
                vkSystray->pauseAction->setDisabled(true);
                vkSystray->continueAction->setDisabled(true);
                vkSystray->slot_setSystrayIcon();
            }
            portal_wl->slot_stopScreenCast();
        }

    } else {
        slot_start_gst( vk_fd, vk_path );
        if ( QSystemTrayIcon::isSystemTrayAvailable() == true ) {
            vkSystray->startAction->setDisabled(true);
            vkSystray->stopAction->setEnabled(true);
            vkSystray->pauseAction->setEnabled(true);
            vkSystray->continueAction->setDisabled(true);
            vkSystray->slot_setRecordIcon();
        }
    }
}


QString QvkMainWindow_wl::Pipeline_structured_output( QString pipeline )
{
    QString string;
    QString nl;

    nl = "\\";
    string = pipeline.prepend( "gst-launch-1.0 -e " + nl + "\n    " );

    string = pipeline.replace( "mux.", "mux. " + nl + "\n   " );
    string = pipeline.replace( "mix.", "mix. " + nl + "\n   " );
    string = pipeline.replace( "!", nl + "\n        !" );
    string.append( "\n" );
    return string;
}


QStringList QvkMainWindow_wl::VK_getSelectedAudioDevice()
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


//---------------------------------------------------------------------------------------------------
GstBusSyncReply QvkMainWindow_wl::call_bus_message( GstBus *bus, GstMessage *message, gpointer data )
{
    Q_UNUSED(bus);
    switch (GST_MESSAGE_TYPE (message)){
    case GST_MESSAGE_ERROR:
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_ERROR";
        break;
    case GST_MESSAGE_EOS:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_EOS";
        QvkMainWindow_wl *self = static_cast<QvkMainWindow_wl*>(data);
        QMetaObject::invokeMethod(self, [self, message](){
            emit self->signal_gst_eos();
        }, Qt::QueuedConnection);
        break;
    }
    case GST_MESSAGE_DURATION_CHANGED:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_DURATION_CHANGED";
        break;
    }
    case GST_MESSAGE_STEP_DONE:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_STEP_DONE";
        break;
    }
    case GST_MESSAGE_TAG:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_TAG";
        break;
    }
    case GST_MESSAGE_STATE_CHANGED:{
        QvkMainWindow_wl *self = static_cast<QvkMainWindow_wl*>(data);
        GstElement *pipelineSelf = self->pipeline;
        if (GST_MESSAGE_SRC(message) == GST_OBJECT(pipelineSelf)){
            GstState old_state, new_state, pending;
            gst_message_parse_state_changed(message, &old_state, &new_state, &pending);
            qDebug().noquote() << global::nameOutput << "Pipeline state changed from:"
                               << gst_element_state_get_name(old_state)
                               << "to" << gst_element_state_get_name(new_state);
        }

        break;
    }
    case GST_MESSAGE_STREAM_START:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_STREAM_START";
        break;
    }
    case GST_MESSAGE_APPLICATION:{
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_APPLICATION";
        break;
    }
    default:
        break;
    }

    return GST_BUS_PASS;
}


/*
rate-control=quality (0): Schaltet die automatische Begrenzung ab und zwingt den Encoder,
sich rein auf das visuelle Ergebnis zu konzentrieren.

gop-size: Ein höherer Abstand zwischen den Schlüsselbildern (Keyframes) erhöht die Qualität
bei gleichbleibender Bitrate drastisch, da weniger speicherintensive I-Frames erzeugt werden.

complexity=high (2): Aktiviert alle erweiterten Algorithmen des Encoders, um das Bild sauberer
zu berechnen (kostet etwas mehr CPU).

slice-num=1: Verhindert, dass das Bild in unabhängige Streifen (Slices) zerlegt wird.
Ein einziges Slice liefert die beste Bildqualität.

        // 1. Qualitäts-Modus aktivieren (0 = Quality, 1 = Bitrate)
        g_object_set(G_OBJECT(encoder), "rate-control", 0, NULL);

        // 2. Ziel-Bitrate extrem hoch ansetzen (Wert in Bits pro Sekunde, z.B. 25 Mbit/s)
        g_object_set(G_OBJECT(encoder), "bitrate", 25000000, NULL);

        // 3. Maximale Berechnungs-Komplexität für das beste Bild (0 = Low, 1 = Medium, 2 = High)
        g_object_set(G_OBJECT(encoder), "complexity", 2, NULL);

        // 4. GOP-Größe erhöhen (z.B. alle 90 Bilder ein Keyframe bei 30fps = alle 3 Sekunden)
        g_object_set(G_OBJECT(encoder), "gop-size", 90, NULL);

        // 5. Slice-Anzahl auf 1 setzen (keine Zerstückelung des Bildes)
        g_object_set(G_OBJECT(encoder), "slice-num", 1, NULL);

        // 6. Adaptive Quantisierung einschalten (optimiert Details basierend auf Bewegung)
        g_object_set(G_OBJECT(encoder), "adaptive-quantization", TRUE, NULL);
    }
*/

void QvkMainWindow_wl::slot_start_gst( QString vk_fd, QString vk_path )
{
    ui->pushButtonStop->setEnabled( true );
    ui->pushButtonPause->setEnabled( true );

    QThread::msleep( static_cast<unsigned long>( sliderSecondWaitBeforeRecording->value()) * 1000 );
    qDebug().noquote() << global::nameOutput << "SecondWaitBeforeRecording:" << sliderSecondWaitBeforeRecording->value();
    qDebug().noquote();

    /*
    resend-last=true:
    Diese Eigenschaft gehört nativ zu pipewiresrc.
    Sie sorgt dafür, dass PipeWire den exakt gleichen
    (zuletzt gecachten) Frame sofort noch einmal in die Pipeline schiebt,
    wenn die Desktop-Oberfläche keine neuen Änderungen meldet.

    keepalive-time=40:
    Steuert das periodische Senden des letzten Video- oder Audio-Frames (Buffers),
    falls vom Quellgerät oder Server über einen längeren Zeitraum keine neuen Daten empfangen werden.

    max-size-time=2000000000 (2 Sekunden):
    Der Wert wird in Nanosekunden angegeben.
    2.000.000.000 Nanosekunden entsprechen exakt 2 Sekunden Pufferzeit.
    Wenn Ihr System (z. B. durch den Encoder) kurz ausgelastet ist,
    kann die Queue Bilder von bis zu 2 Sekunden zwischenspeichern,
    ohne dass die Aufnahme abbricht oder Frames verloren gehen.

    max-size-buffers=0 (Deaktiviert):
    Wir limitieren nicht nach der Anzahl der Bilder.
    Da Sie bei 10 fps in 2 Sekunden genau 20 Frames haben,
    regelt das Zeitlimit dies bereits perfekt.

    max-size-bytes=0 (Deaktiviert):
    Wir limitieren nicht nach der Speichergröße in Bytes.
    Da Bildschirminhalte mal sehr einfach (Terminal = wenige Bytes)
    und mal sehr komplex (Video/Spiel = viele Bytes) sind,
    ist ein Byte-Limit hier gefährlich und kann zum vorzeitigen Blockieren führen.
    */
    QStringList stringList;
    stringList << QString("pipewiresrc fd=")
                  .append(vk_fd)
                  .append(" path=")
                  .append("\"" + vk_path + "\"")
                  .append(" do-timestamp=true")
                  .append(" resend-last=true")
                  .append(" keepalive-time=" + QString::number(1000 / sliderFrames->value()));
    stringList << "videoconvert";
    stringList << "videorate";
    stringList << "queue max-size-buffers=0 max-size-time=2000000000 max-size-bytes=0";
    if (ui->radioButtonScreencastArea->isChecked()){stringList << get_Area_Videocrop();}
    stringList << "video/x-raw, framerate=" + QString::number(sliderFrames->value()) + "/1";

    /*
    // StringList zum erzeugen von einer sehr großen Datei
    QStringList stringList;
    stringList << "videotestsrc num-buffers=10000";  // Generiert 100.000 Frames (simuliert riesige Datei)
    stringList << "video/x-raw,width=3840,height=2360,framerate=60/1"; // 4K Auflösung @ 60 FPS 3840 × 2160 Pixel
    stringList << "videoconvert";
    stringList << "videorate";
    stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
    if ( ui->radioButtonScreencastArea->isChecked() ) { stringList << get_Area_Videocrop(); }
*/

    QString value;
    QStringList list;
    list << "openh264enc" ;
    list << "qp-min=" + QString::number( sliderOpenh264->value() );
    list << "qp-max=" + QString::number( sliderOpenh264->value() );
    list << "usage-type=camera"; // We need camera not screen. With screen and a fast sequence of images the video jerks.
    list << "complexity=low";
    list << "multi-thread=" + QString::number( 0 );
    list << "slice-mode=auto"; // Number of slices equal to number of threads
    value = list.join( " " );
    value.append( " ! h264parse" );
    stringList << value;

    // Only if one or more audiodevice is selected
    if ( ( VK_getSelectedAudioDevice().count() > 0 ) and ( ui->comboBoxAudioCodec->count() > 0 ) ) {
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }

    // Pipeline for one selected audiodevice
    if ( ( VK_getSelectedAudioDevice().count() == 1 ) and ( ui->comboBoxAudioCodec->count() > 0 ) )
    {
        stringList << "pipewiresrc target-object=" + VK_getSelectedAudioDevice().at(0).section(":::", 0, 0);
        stringList << "audioconvert";
        stringList << "audiorate";
        stringList << "audio/x-raw, channels=2";
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << ui->comboBoxAudioCodec->currentData().toString();
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }

    // Pipeline for more as one audiodevice
    if ( ( VK_getSelectedAudioDevice().count() > 1 ) and ( ui->comboBoxAudioCodec->count() > 0 ) )
    {
        if ( ui->checkBoxSeparatedAudioTracks->isChecked() == false ) {
            for ( int x = 0; x < VK_getSelectedAudioDevice().count(); x++ )
            {
                stringList << "pipewiresrc target-object=" + VK_getSelectedAudioDevice().at(x).section(":::", 0, 0);
                stringList << "audioconvert";
                stringList << "audioresample";
                stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
                stringList << "mix.";
            }
            stringList << "audiomixer name=mix";
            stringList << "audioconvert";
            stringList << "audiorate";
            stringList << "audio/x-raw, channels=2";
            stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
            stringList << ui->comboBoxAudioCodec->currentData().toString();
            stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
            stringList << "mux.";
        } else {
            for ( int x = 0; x < VK_getSelectedAudioDevice().count(); x++ ) {
                stringList << "pipewiresrc target-object=" + VK_getSelectedAudioDevice().at(x).section(":::", 0, 0);
                stringList << "audio/x-raw,channels=2";
                stringList << "audioconvert";
                stringList << "audioresample";
                stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
                stringList << ui->comboBoxAudioCodec->currentData().toString();
                stringList << "mux.";
            }
        }
    }

    if ((ui->comboBoxFormat->currentText() == "mkv") or (ui->comboBoxFormat->currentText() == "gif")){
        stringList << "matroskamux name=mux writing-app=" + global::name + "_" + QString( global::version ).replace( " ", "_" );
    }
    if (ui->comboBoxFormat->currentText() == "mp4"){
        stringList << "mp4mux name=mux fragment-duration=2000";
    }

    stringList.removeAll( "" );

    QString newVideoFilename;
    if ((ui->comboBoxFormat->currentText() == "mkv") or (ui->comboBoxFormat->currentText() == "mp4")){
        newVideoFilename = global::name +
                "-" +
                QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss" ) +
                "." +
                ui->comboBoxFormat->currentText();
        stringList << "filesink location=\"" + ui->lineEditVideoPath->text() + "/" + newVideoFilename + "\"";
    }

    if (ui->comboBoxFormat->currentText() == "gif"){
        newVideoFilename = global::name +
                "-" +
                QDateTime::currentDateTime().toString( "yyyy-MM-dd_hh-mm-ss" ) +
                ".mkv";
        stringList << "filesink location=\"" + ui->lineEditVideoPath->text() + "/" + newVideoFilename + "\"";
    }

    newConvertVideoFileName = ui->lineEditVideoPath->text() + "/" + newVideoFilename;

    QString VK_Pipeline = stringList.join( " ! " );
    VK_Pipeline = VK_Pipeline.replace( "mix. !", "mix." );
    VK_Pipeline = VK_Pipeline.replace( "mux. !", "mux." );

    qDebug().noquote() << global::nameOutput << "Free disk space at the beginning of the recording:" << ui->labelFreeSize->text() << "MB";
    qDebug();
    qDebug().noquote() << global::nameOutput << "Separated audio tracks:" << ui->checkBoxSeparatedAudioTracks->isChecked();
    qDebug();
    qDebug().noquote() << global::nameOutput << "Start record with:" << VK_Pipeline;
    qDebug();
    qDebug().noquote() << Pipeline_structured_output( VK_Pipeline );

    QByteArray byteArray = VK_Pipeline.toUtf8();
    const gchar *line = byteArray.constData();
    GError *error = nullptr;
    pipeline = gst_parse_launch( line, &error );

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    gst_bus_set_sync_handler(bus, (GstBusSyncHandler)call_bus_message, this, nullptr);
    gst_object_unref(bus);

    // Start playing
    GstStateChangeReturn ret = gst_element_set_state(pipeline, GST_STATE_PLAYING);
    switch (ret){
        case GST_STATE_CHANGE_FAILURE:{
                qDebug().noquote() << global::nameOutput
                                   << "Start was clicked"
                                   << "GST_STATE_CHANGE_FAILURE. Unable to set the pipeline to the playing state."
                                   << "Returncode ="
                                   << ret; // 0
                gst_object_unref(pipeline);
                return;
            }
        case GST_STATE_CHANGE_SUCCESS:{
                qDebug().noquote() << global::nameOutput
                                   << "Start was clicked"
                                   << "GST_STATE_CHANGE_SUCCESS. The state was changed synchronously!"
                                   << "Returncode ="
                                   << ret; // 1
                break;
            }
        case GST_STATE_CHANGE_ASYNC:{
                // Hier wartet man oft mit gst_element_get_state() auf den Erfolg
                qDebug().noquote() << global::nameOutput
                                   << "Start was clicked"
                                   << "GST_STATE_CHANGE_ASYNC. info: State transition is proceeding asynchronously (prerolling)..."
                                   << "Returncode ="
                                   << ret; // 2
                break;
            }
        case GST_STATE_CHANGE_NO_PREROLL:{
                qDebug().noquote() << global::nameOutput
                                   << "Start was clicked"
                                   << "GST_STATE_CHANGE_NO_PREROLL"
                                   << "Returncode ="
                                   << ret; // 3
                break;
            }
    }

    emit signal_beginRecordTime( QTime::currentTime().toString( "hh:mm:ss" ) );
    emit signal_newVideoFilename( newVideoFilename );
}

void QvkMainWindow_wl::slot_stop()
{
    // wait for EOS
    bool a = gst_element_send_event( pipeline, gst_event_new_eos() );
    Q_UNUSED(a);

    GstClockTime timeout = 5 * GST_SECOND;
    GstMessage *msg = gst_bus_timed_pop_filtered( GST_ELEMENT_BUS (pipeline), timeout, GST_MESSAGE_EOS );
    Q_UNUSED(msg);

    GstStateChangeReturn ret ;
    Q_UNUSED(ret);
    ret = gst_element_set_state( pipeline, GST_STATE_PAUSED );
    Q_UNUSED(ret);
    ret = gst_element_set_state( pipeline, GST_STATE_READY );
    Q_UNUSED(ret);
    ret = gst_element_set_state( pipeline, GST_STATE_NULL );
    Q_UNUSED(ret);
    gst_object_unref( pipeline );
    qDebug().noquote() << global::nameOutput << "Stop record";
    qDebug().noquote() << global::nameOutput << "Free disk space at the end of the recording:" << ui->labelFreeSize->text() << "MB";

    if ( ui->radioButtonScreencastArea->isChecked() ) {
        vkRegionChoise_wl->set_recordMode( false );
        vkRegionChoise_wl->repaint();
        vkRegionChoise_wl->setMask( vkRegionChoise_wl->pixmap.mask() );
    }

    if ( ui->checkBoxMinimizedWhenRecordingStarts->isChecked() == true ) {
        qDebug().noquote() << global::nameOutput << "[Screencast]" << "Minimized this window is checked";
        hide();
        show();
    }
}


void QvkMainWindow_wl::slot_portal_dialog_aborted()
{
    ui->pushButtonStart->setEnabled( true );
    ui->pushButtonStop->setEnabled( false );
    ui->radioButtonScreencastFullscreen->setEnabled( true );
    ui->radioButtonScreencastWindow->setEnabled( true );
    ui->radioButtonScreencastArea->setEnabled( true );
    ui->frameVideoPath->setEnabled( true );
    ui->frame_video->setEnabled( true );
    if (ui->comboBoxFormat->currentText() == "gif"){
        ui->frame_audio->setDisabled(true);
    }else{
        ui->frame_audio->setEnabled(true);
    }
    ui->frame_3->setEnabled( true );
    if ( ui->radioButtonScreencastArea->isChecked() == true ) {
        ui->toolButtonScreencastAreaReset->setEnabled( true );
    }

    if ( QSystemTrayIcon::isSystemTrayAvailable() == true ) {
        vkSystray->startAction->setEnabled(true);
        vkSystray->stopAction->setEnabled(false);
        vkSystray->pauseAction->setEnabled(false);
        vkSystray->continueAction->setEnabled(false);
        vkSystray->slot_setSystrayIcon();
    }
}


void QvkMainWindow_wl::set_SpezialSliders()
{
    sliderScreencastCountDown = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_10->insertWidget( 5, sliderScreencastCountDown );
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
    sliderFrames->setMaximum( 60 );
    sliderFrames->setValue( 0 );
    sliderFrames->show();

    sliderSecondWaitBeforeRecording = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_9->insertWidget( 1, sliderSecondWaitBeforeRecording );
    sliderSecondWaitBeforeRecording->setObjectName( "sliderSecondWaitBeforeRecording" );
    sliderSecondWaitBeforeRecording->setMinimum( 0 );
    sliderSecondWaitBeforeRecording->setMaximum( 3 );
    sliderSecondWaitBeforeRecording->setValue( 1 );
    sliderSecondWaitBeforeRecording->setPageStep( 1 );
    sliderSecondWaitBeforeRecording->show();

    sliderOpenh264 = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_openh264->insertWidget( 1, sliderOpenh264 );
    sliderOpenh264->setObjectName( "sliderOpenh264" );
    sliderOpenh264->setTracking( true );
    sliderOpenh264->setMinimum( 1 ); // we need minimum 1, with 0 we get wrong colors.
    sliderOpenh264->setMaximum( 51 );
    sliderOpenh264->setValue( 23 );
    sliderOpenh264->show();

    sliderWaitBeforeSnapshot = new QvkSpezialSlider( Qt::Horizontal );
    ui->horizontalLayout_59->insertWidget( 1, sliderWaitBeforeSnapshot );
    sliderWaitBeforeSnapshot->setObjectName( "sliderWaitBeforeSnapshot" );
    sliderWaitBeforeSnapshot->setMinimum( 0 );
    sliderWaitBeforeSnapshot->setMaximum( 30 );
    sliderWaitBeforeSnapshot->setValue( 4 );
    sliderWaitBeforeSnapshot->setDecimalPoint( true );
    sliderWaitBeforeSnapshot->show();
}


void QvkMainWindow_wl::messageBox( QString value )
{
    QPixmap pixmap( ":/pictures/status/warning.png" );
    pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
    QMessageBox *messageBox = new QMessageBox();
    QIcon icon( QString::fromUtf8( ":/pictures/logo/logo.png" ) );
    messageBox->setWindowIcon( icon );
    messageBox->setWindowTitle( global::name + " " + global::version );
    messageBox->setIconPixmap( pixmap );
    messageBox->setText( "Wayland desktop session detected" );
    messageBox->setInformativeText( ( "Please install the package\n" + value ) );
    messageBox->exec();
    exit(0);
}


void QvkMainWindow_wl::set_check_screencast_elements_available()
{
    QStringList list;
    list << "pipewiresrc";
    list << "videoconvert";
    list << "videorate";
    list << "queue";
    list << "h264parse";
    list << "audioconvert";
    list << "audiorate";
    list << "audioresample";
    list << "audiomixer";
    list << "filesink";
    list << "videocrop";

    qDebug().noquote() << global::nameOutput << "--- Screencast: GStreamer elements ---";
    qDebug().noquote() << global::nameOutput << "Symbols: (+) available, (-) not available";

    for ( int i = 0; i < list.count(); i++ ) {
        GstElementFactory *factory = gst_element_factory_find( QString( list.at(i) ).toLatin1() );
        if ( !factory ) {
            qDebug().noquote() << global::nameOutput << "-" << list.at(i);
            if ( list.at(i) == "pipewiresrc" ) {
                messageBox( "gstreamer-plugin-pipewire" );
            }
        } else {
            qDebug().noquote() << global::nameOutput << "+" << list.at(i);
            gst_object_unref( factory );
        }
    }
    qDebug();
}


void QvkMainWindow_wl::set_check_GIF_convert_elements_available()
{
    QStringList list;
    list << "filesrc";
    list << "matroskademux";
    list << "h264parse";
    list << "openh264dec";
    list << "queue";
    list << "videoconvert";
    list << "gifenc";
    list << "filesink";

    qDebug();
    qDebug().noquote() << global::nameOutput << "--- Convert to GIF: GStreamer elements ---";
    qDebug().noquote() << global::nameOutput << "Symbols: (+) available, (-) not available";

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


void QvkMainWindow_wl::set_check_WEBM_convert_elements_available()
{
    QStringList list;
    list << "filesrc";
    list << "matroskademux";
    list << "h264parse";
    list << "openh264dec";
    list << "queue";
    list << "videoconvert";
    list << "vp8enc";
    list << "webmmux";
    list << "filesink";
    list << "uridecodebin";
    list << "audioconvert";
    list << "audiorate";
    list << "vorbisenc";

    qDebug().noquote() << global::nameOutput << "--- Convert to WEBM: GStreamer elements ---";
    qDebug().noquote() << global::nameOutput << "Symbols: (+) available, (-) not available";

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


void QvkMainWindow_wl::set_RegionChoice()
{
    vkRegionChoise_wl = new QvkRegionChoise_wl();
    connect(ui->radioButtonScreencastArea, &QRadioButton::toggled, this, [=](bool value){vkRegionChoise_wl->setVisible(value);});
    vkRegionChoise_wl->slot_init();
}


void QvkMainWindow_wl::slot_newVideoPath()
{
    QvkDirDialog *vkDirDialog = new QvkDirDialog;
    if ( vkDirDialog->exec() == QDialog::Accepted ) {
        if ( !vkDirDialog->selectedFiles().empty() ) {
            ui->lineEditVideoPath->setText( vkDirDialog->selectedFiles().at(0) );
        }
    }
}


void QvkMainWindow_wl::slot_videoFileSystemWatcherSetNewPath()
{
    if ( !videoFileSystemWatcher->directories().isEmpty() ) {
        videoFileSystemWatcher->removePaths( videoFileSystemWatcher->directories() );
    }
    videoFileSystemWatcher->addPath( ui->lineEditVideoPath->text() );
}


void QvkMainWindow_wl::slot_folder()
{
    if ( QDesktopServices::openUrl( QUrl( "file:///" + ui->lineEditVideoPath->text(), QUrl::TolerantMode ) ) == false ) {
        QPixmap pixmap( ":/pictures/status/information.png" );
        pixmap = pixmap.scaled( 64, 64, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );

        QMessageBox msgBox( this );
        msgBox.setText( tr( "No filemanager found." ) + "\n" + tr( "Please install a filemanager." ) );
        msgBox.setWindowTitle( global::name + " " + global::version );
        msgBox.setIconPixmap( pixmap );
        msgBox.exec();
    }
}


void QvkMainWindow_wl::slot_log_folder()
{
    QUrl url( vkLogController_wl->get_log_filePath() );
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


void QvkMainWindow_wl::slot_Pause()
{
    if ( ui->pushButtonStart->isEnabled() == false ) {
        qDebug().noquote() << global::nameOutput << "Pause was clicked";
        GstStateChangeReturn ret = gst_element_set_state( pipeline, GST_STATE_PAUSED );
        if ( ret == GST_STATE_CHANGE_FAILURE )   { qDebug().noquote() << global::nameOutput << "Pause was clicked" << "GST_STATE_CHANGE_FAILURE" << "Returncode =" << ret;   } // 0
        if ( ret == GST_STATE_CHANGE_SUCCESS )   { qDebug().noquote() << global::nameOutput << "Pause was clicked" << "GST_STATE_CHANGE_SUCCESS" << "Returncode =" << ret;   } // 1
        if ( ret == GST_STATE_CHANGE_ASYNC )     { qDebug().noquote() << global::nameOutput << "Pause was clicked" << "GST_STATE_CHANGE_ASYNC" << "Returncode =" << ret;   }   // 2
        if ( ret == GST_STATE_CHANGE_NO_PREROLL ){ qDebug().noquote() << global::nameOutput << "Pause was clicked" << "GST_STATE_CHANGE_NO_PREROLL" << "Returncode =" << ret; }// 3

        /* wait until it's up and running or failed */
        if (gst_element_get_state (pipeline, nullptr, nullptr, -1) == GST_STATE_CHANGE_FAILURE) {
            g_error ("Failed to go into PAUSED state");
        }
    }
}

/*
void QvkMainWindow_wl::slot_Continue()
{
    if ( ( ui->pushButtonStart->isEnabled() == false ) and ( ui->pushButtonContinue->isEnabled() == true ) ) {
        GstStateChangeReturn ret = gst_element_set_state( pipeline, GST_STATE_PLAYING );
        if ( ret == GST_STATE_CHANGE_FAILURE )   { qDebug().noquote() << global::nameOutput << "Continue was clicked" << "GST_STATE_CHANGE_FAILURE" << "Returncode =" << ret;   } // 0
        if ( ret == GST_STATE_CHANGE_SUCCESS )   { qDebug().noquote() << global::nameOutput << "Continue was clicked" << "GST_STATE_CHANGE_SUCCESS" << "Returncode =" << ret;   } // 1
        if ( ret == GST_STATE_CHANGE_ASYNC )     { qDebug().noquote() << global::nameOutput << "Continue was clicked" << "GST_STATE_CHANGE_ASYNC" << "Returncode =" << ret;   }   // 2
        if ( ret == GST_STATE_CHANGE_NO_PREROLL ){ qDebug().noquote() << global::nameOutput << "Continue was clicked" << "GST_STATE_CHANGE_NO_PREROLL" << "Returncode =" << ret; }// 3

        // wait until it's up and running or failed
        if (gst_element_get_state (pipeline, nullptr, nullptr, -1) == GST_STATE_CHANGE_FAILURE) {
            g_error ("Failed to go into PLAYING state");
        } else {
            qDebug().noquote() << global::nameOutput << "Continue was clicked";
        }
    }
}
*/

void QvkMainWindow_wl::slot_Continue()
{
    if ( ( ui->pushButtonStart->isEnabled() == false ) and ( ui->pushButtonContinue->isEnabled() == true ) ) {

        // 1. ZUERST prüfen, ob der Pointer überhaupt noch gültig ist
        if ( pipeline == nullptr || !GST_IS_ELEMENT(pipeline) ) {
            qDebug().noquote() << global::nameOutput << "Continue aborted: pipeline is null or invalid";
            return;
        }

        // 2. Prüfen, in welchem Zustand die Pipeline aktuell ist (ohne zu blockieren: Timeout = 0)
        GstState current_state = GST_STATE_NULL;
        gst_element_get_state( pipeline, &current_state, nullptr, 0 );
        if ( current_state < GST_STATE_PAUSED ) {
            qDebug().noquote() << global::nameOutput << "Continue aborted: pipeline is no longer active (State:" << gst_element_state_get_name(current_state) << ")";
            return;
        }

        // 3. Jetzt erst den Zustand auf PLAYING setzen
        GstStateChangeReturn ret = gst_element_set_state( pipeline, GST_STATE_PLAYING );
        qDebug().noquote() << global::nameOutput << "Continue was clicked, Returncode =" << ret;

        // 4. Mit Timeout (z. B. 2 Sekunden = 2 * GST_SECOND) statt -1 warten, damit die GUI nicht einfriert
        if ( gst_element_get_state( pipeline, nullptr, nullptr, 2 * GST_SECOND ) == GST_STATE_CHANGE_FAILURE ) {
            qWarning().noquote() << global::nameOutput << "Failed to go into PLAYING state";
        } else {
            qDebug().noquote() << global::nameOutput << "Continue succeeded";
        }
    }
}
