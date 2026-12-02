#include "pipeWire_wl.h"
#include "global.h"

#include <QDebug>
#include <QImage>
#include <QMutexLocker>

PipeWire_wl::PipeWire_wl(QObject *parent) : QObject(parent) {
}

PipeWire_wl::~PipeWire_wl() {
}


bool PipeWire_wl::startStream(QString vk_fd, QString vk_path)
{
    return true;
}


void PipeWire_wl::stopStream() {
}


// Dieser Callback wird im GStreamer-Thread ausgeführt
GstFlowReturn PipeWire_wl::onNewSample(GstAppSink *sink, gpointer userData) {
    auto *streamer = static_cast<PipeWire_wl*>(userData);

    // Frame aus der Pipeline ziehen
    GstSample *sample = gst_app_sink_pull_sample(sink);
    if (!sample) return GST_FLOW_ERROR;

    GstBuffer *buffer = gst_sample_get_buffer(sample);
    GstCaps *caps = gst_sample_get_caps(sample);
    GstStructure *structure = gst_caps_get_structure(caps, 0);

    int width = 0, height = 0;
    gst_structure_get_int(structure, "width", &width);
    gst_structure_get_int(structure, "height", &height);

    GstMapInfo map;
    if (gst_buffer_map(buffer, &map, GST_MAP_READ)) {
        // Daten in ein QImage konvertieren (Deep Copy, da GStreamer-Buffer gleich freigegeben wird)
        QImage img(map.data, width, height, QImage::Format_RGBA8888);
        QImage clonedImg = img.copy();

        gst_buffer_unmap(buffer, &map);

        // Frame Thread-sicher in die Variable schreiben
        {
            QMutexLocker locker(&streamer->frameMutex);
            streamer->currentFrame = clonedImg;
        }

        // Signal an den Qt-Main-Thread senden
        emit streamer->signal_frameReceived(clonedImg);
    }

    gst_sample_unref(sample);
    return GST_FLOW_OK;
}
