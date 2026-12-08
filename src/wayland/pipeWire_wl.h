#ifndef PIPEWIRE_WL_H
#define PIPEWIRE_WL_H

// include checked
#include <QElapsedTimer>
#include <QObject>
#include <QImage>
#include <QMutex>

#include <gst/app/gstappsink.h>

struct Data {
    QString vk_fd;
    QString vk_path;
    QString framerate;
    QString keepaliveTime;
    QString filename;
    QString qpMinMax;
    QString audioEncoder;
    QStringList audioDevices;
};

class PipeWire_wl : public QObject {
    Q_OBJECT

public:
    explicit PipeWire_wl(QObject *parent = nullptr);
    ~PipeWire_wl();

    //bool startStream(QString vk_fd, QString vk_path, QString framerate, QString keepaliveTtime, QString filename, QString qpMinMax);
    bool startStream(const Data &m_data);
    void stopStream();
    void pauseStream();
    void continueStream();
    Data m_data;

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
    int countSelectedAudioDevices = 0;
    QStringList audioStringList;

    GstElement *pipeline = nullptr;
    GstElement *appsink = nullptr;
    
    QImage currentFrame;
    QMutex frameMutex;

    // GStreamer Callback
    static GstFlowReturn onNewSample(GstAppSink *sink, gpointer userData);
    static GstBusSyncReply call_bus_message( GstBus *bus, GstMessage *message, gpointer user_data );

};
#endif
