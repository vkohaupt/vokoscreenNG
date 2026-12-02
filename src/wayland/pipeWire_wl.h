#ifndef PIPEWIRE_WL_H
#define PIPEWIRE_WL_H

// include checked
#include <QObject>
#include <QImage>
#include <QMutex>

#include <gst/app/gstappsink.h>

class PipeWire_wl : public QObject {
    Q_OBJECT

public:
    explicit PipeWire_wl(QObject *parent = nullptr);
    ~PipeWire_wl();

    bool startStream(QString vk_fd, QString vk_path);
    void stopStream();

signals:
    // Signal wird gefeuert, sobald ein neuer Frame bereitsteht
    void signal_frameReceived(const QImage &frame);

private:
    GstElement *pipeline = nullptr;
    GstElement *appsink = nullptr;
    
    QImage currentFrame;
    QMutex frameMutex;

    // GStreamer Callback
    static GstFlowReturn onNewSample(GstAppSink *sink, gpointer userData);
};
#endif
