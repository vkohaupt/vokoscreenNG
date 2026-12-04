#ifndef PIPEWIRE_WL_H
#define PIPEWIRE_WL_H

// include checked
#include <QElapsedTimer>
#include <QObject>
#include <QImage>
#include <QMutex>

#include <gst/app/gstappsink.h>

struct BenutzerDaten {
    QString vk_fd;
    QString vk_path;
    QString framerate;
    QString keepaliveTime;
    QString filename;
    QString qpMinMax;
};

class PipeWire_wl : public QObject {
    Q_OBJECT

public:
    explicit PipeWire_wl(QObject *parent = nullptr);
    ~PipeWire_wl();

    //bool startStream(QString vk_fd, QString vk_path, QString framerate, QString keepaliveTtime, QString filename, QString qpMinMax);
    bool startStream(const BenutzerDaten &m_daten);
    void stopStream();
    void pauseStream();
    void continueStream();
    BenutzerDaten m_daten;

signals:
    // Signal wird gefeuert, sobald ein neuer Frame bereitsteht
    void signal_gst_frame_received(const QImage &frame);
    void signal_gst_eos();
    void signal_gst_start();

private:
    QElapsedTimer pauseTimer;
    qint64 totalPausedNs = 0; // Gesamte pausierte Zeit in Nanosekunden
    bool isPaused = false;
    void cleanupPipeline();

    GstElement *pipeline = nullptr;
    GstElement *appsink = nullptr;
    
    QImage currentFrame;
    QMutex frameMutex;

    // GStreamer Callback
    static GstFlowReturn onNewSample(GstAppSink *sink, gpointer userData);
    static GstBusSyncReply call_bus_message( GstBus *bus, GstMessage *message, gpointer user_data );

};
#endif
