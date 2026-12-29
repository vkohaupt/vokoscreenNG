#include "pipeWire_wl.h"
#include "global.h"

#include <QDebug>
#include <QImage>

#include <gst/video/video.h>

PipeWire_wl::PipeWire_wl(QObject *parent) : QObject(parent) {
}

PipeWire_wl::~PipeWire_wl() {
    cleanupPipeline();
}

GstBusSyncReply PipeWire_wl::call_bus_message(GstBus *bus, GstMessage *message, gpointer data)
{
    Q_UNUSED(bus);
    PipeWire_wl *self = static_cast<PipeWire_wl*>(data);

    switch (GST_MESSAGE_TYPE(message)) {
    case GST_MESSAGE_ERROR: {
        GError *err = nullptr;
        gchar *debug = nullptr;
        gst_message_parse_error(message, &err, &debug);
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_ERROR:" << (err ? err->message : "");
        g_clear_error(&err);
        g_free(debug);

        QMetaObject::invokeMethod(self, [self]() {
            self->cleanupPipeline();
        }, Qt::QueuedConnection);
        break;
    }
    case GST_MESSAGE_EOS: {
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_EOS";
        QMetaObject::invokeMethod(self, [self]() {
            self->cleanupPipeline();
            emit self->signal_gst_eos();
        }, Qt::QueuedConnection);
        break;
    }
    case GST_MESSAGE_STREAM_START: {
        qDebug().noquote() << global::nameOutput << "GST_MESSAGE_STREAM_START";
        QMetaObject::invokeMethod(self, [self]() {
            emit self->signal_gst_start();
        }, Qt::QueuedConnection);
        break;
    }
    default:
        break;
    }

    return GST_BUS_PASS;
}


bool PipeWire_wl::startStream(const Data &m_data)
{
    cleanupPipeline();

    totalPausedNs = 0;
    isPaused = false;
    audioStringList = m_data.audioDevices; // Enhält nur die selected audio devices

    QStringList stringList;
    stringList << QString("pipewiresrc name=screen_src fd=%1 path=\"%2\" do-timestamp=true resend-last=true keepalive-time=%3")
                  .arg(m_data.vk_fd, m_data.vk_path, m_data.keepaliveTime);
    stringList << "videoconvert";
    stringList << "videorate";
    // videoscale: // Bei gleichen Abmaßen von X und Y wird das Bild durchgereicht,
    // bei ungeraden auf gerade Zahlen angepasst.
    // Player können damit besser umgehen und es erscheinen keine farbige Ränder
    stringList << "videoscale";
    stringList << "queue max-size-buffers=0 max-size-time=2000000000 max-size-bytes=0";
    stringList << QString("video/x-raw, framerate=%1/1").arg(m_data.framerate);

    if (m_data.areaRecord == true){ // Bereichsaufnahme ist ausgewählt
        stringList << m_data.areaValues;
    }

    QStringList encList;
    encList << "openh264enc name=enc"
            << "rate-control=off" // Wichtig: Deaktiviert das Bitraten-Limit, damit qp-min/qp-max greifen
            << QString("qp-min=%1").arg(m_data.qpMinMax)
            << QString("qp-max=%1").arg(m_data.qpMinMax)
            << "usage-type=camera"
            << "complexity=high"    // Maximale Qualität bei der Bewegungsschätzung (vorher: low)
            << "multi-thread=1"     // Kein Qualitätsverlust durch Thread-Grenzen (vorher: 2)
            << "slice-mode=n-slices"
            << "num-slices=1"       // Ganzes Bild am Stück komprimieren (vorher: 2)
            << "gop-size=60";

    // config-interval=-1 sorgt dafür, dass SPS/PPS vor jedem Keyframe gesendet werden!
    stringList << encList.join(" ") + " ! h264parse name=parser config-interval=-1";

    // Only if one or more audiodevice is selected
    if (!m_data.audioDevices.isEmpty()){
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }

    // Pipeline for one selected audiodevice
    if (m_data.audioDevices.count() == 1){
        QString id = m_data.audioDevices.at(0).section(":::", 0, 0);
        stringList << QString("pipewiresrc name=audio_src_%1 do-timestamp=true target-object=%1").arg(id);
        stringList << "audioconvert";
        stringList << "audioresample"; // NEU: Resampling auf 48kHz ermöglichen
        stringList << QString("audiorate name=audiorate_%1").arg(id);
        stringList << "audio/x-raw, rate=48000, channels=2"; // ANGEPASST: Feste 48kHz
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << m_data.audioEncoder;
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }

    // Pipeline for more as one selected audiodevice
    if (m_data.audioDevices.count() > 1) {
        for(int x = 0; x < m_data.audioDevices.count(); x++){
            QString id = m_data.audioDevices.at(x).section(":::", 0, 0);
/*            stringList << QString("pipewiresrc name=audio_src_%1 do-timestamp=true target-object=%1").arg(id);
            stringList << "audioconvert";
            stringList << "audioresample";
            stringList << "audio/x-raw, rate=48000, channels=2"; // NEU: Einheitliche 48kHz vor dem Mixer
            stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
            stringList << "mix.";
*/
            stringList << QString("pipewiresrc name=audio_src_%1 do-timestamp=true provide-clock=false target-object=%1").arg(id);
            stringList << "audioconvert";
            stringList << "audioresample";
            stringList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
            stringList << "mix.";

        }
/*
        stringList << "audiomixer name=mix";
        stringList << "audioconvert";
        stringList << "audiorate name=audiorate_mix";
        stringList << "audio/x-raw, rate=48000, channels=2"; // ANGEPASST: Konsistente 48kHz nach dem Mixer
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << m_data.audioEncoder;
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
*/
        stringList << "audiomixer name=mix";
        stringList << "audioconvert";
        stringList << "audiorate name=audiorate_mix skip-to-first=true";
        stringList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
        stringList << "valve name=audio_valve drop=false";
        stringList << m_data.audioEncoder;
        stringList << "queue max-size-buffers=0 max-size-bytes=0 max-size-time=2000000000";
        stringList << "mux.";

    }

    stringList << "matroskamux name=mux";
    stringList << QString("filesink location=%1").arg(m_data.filename);

    QString pipelineString = stringList.join(" ! ");
    pipelineString = pipelineString.replace( "mix. !", "mix." );
    pipelineString = pipelineString.replace( "mux. !", "mux." );

    // Strukturierter Ausdruck
    QString ss = pipelineString;
    QString string = "";
    QString nl = "\\";
    string = ss.prepend( "gst-launch-1.0 -e " + nl + "\n    " );
    string = ss.replace( "mux.", "mux. " + nl + "\n   " );
    string = ss.replace( "mix.", "mix. " + nl + "\n   " );
    string = ss.replace( "!", nl + "\n        !" );
    string.append( "\n" );
    qDebug().noquote() << global::nameOutput << string;

    GError *error = nullptr;
    pipeline = gst_parse_launch(pipelineString.toUtf8().constData(), &error);
    if (!pipeline || error) {
        qDebug().noquote() << global::nameOutput << "Pipeline Fehler:" << (error ? error->message : "unbekannt");
        g_clear_error(&error);
        cleanupPipeline();
        return false;
    }

    // Gemeinsame Callback-Funktion für Video- und Audio-Probe:
    // Übernimmt sowohl das Pausieren (DROP) als auch die exakte Zeitstempel-Korrektur
    auto pauseProbeCallback = [](GstPad *pad, GstPadProbeInfo *info, gpointer user_data) -> GstPadProbeReturn {
        Q_UNUSED(pad);
        PipeWire_wl *self = static_cast<PipeWire_wl*>(user_data);
        GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);

        if (!buf) return GST_PAD_PROBE_OK;

        // Solange pausiert: Buffer sauber droppen (Events bleiben unberührt!)
        if (self->isPaused) {
            return GST_PAD_PROBE_DROP;
        }

        buf = gst_buffer_make_writable(buf);
        GST_PAD_PROBE_INFO_DATA(info) = buf;

        guint64 offset = static_cast<guint64>(self->totalPausedNs);

        if (GST_BUFFER_PTS_IS_VALID(buf)) {
            GST_BUFFER_PTS(buf) = (GST_BUFFER_PTS(buf) > offset)
                                  ? (GST_BUFFER_PTS(buf) - offset) : 0;
        }
        if (GST_BUFFER_DTS_IS_VALID(buf)) {
            GST_BUFFER_DTS(buf) = (GST_BUFFER_DTS(buf) > offset)
                                  ? (GST_BUFFER_DTS(buf) - offset) : 0;
        }
        return GST_PAD_PROBE_OK;
    };

    // Hilfsfunktion zum Anhängen der Probe an das src-Pad eines beliebigen Elements
    auto attachPauseProbe = [this, pauseProbeCallback](const char *elementName) {
        GstElement *elem = gst_bin_get_by_name(GST_BIN(pipeline), elementName);
        if (elem) {
            GstPad *srcPad = gst_element_get_static_pad(elem, "src");
            if (srcPad) {
                gst_pad_add_probe(srcPad, GST_PAD_PROBE_TYPE_BUFFER, pauseProbeCallback, this, nullptr);
                gst_object_unref(srcPad);
            }
            gst_object_unref(elem);
        }
    };

    // 1. Probe für Video anhängen
    attachPauseProbe("parser");

    // 2. Probe für Audio anhängen (falls ein oder mehrere Audiogeräte aktiv sind)
    if (m_data.audioDevices.count() == 1) {
        QString id = m_data.audioDevices.at(0).section(":::", 0, 0);
        attachPauseProbe(QString("audiorate_%1").arg(id).toLatin1());
        qDebug().noquote() << global::nameOutput << "Probe" << QString("audiorate_%1").arg(id).toLatin1();
    } else if (m_data.audioDevices.count() > 1) {
        attachPauseProbe("audiorate_mix");
        qDebug().noquote() << global::nameOutput << "Probe audiorate_mix";
    }


    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    gst_bus_set_sync_handler(bus, (GstBusSyncHandler)call_bus_message, this, nullptr);
    gst_object_unref(bus);

    GstStateChangeReturn ret = gst_element_set_state(pipeline, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
        qDebug().noquote() << global::nameOutput << "Konnte Pipeline nicht starten";
        cleanupPipeline();
        return false;
    }

    return true;
}


void PipeWire_wl::pauseStream()
{
    if (!pipeline || isPaused) return;

    pauseTimer.start();
    isPaused = true;
    qDebug().noquote() << global::nameOutput << "Pause record";
}

void PipeWire_wl::continueStream()
{
    if (!pipeline || !isPaused) return;

    totalPausedNs += pauseTimer.nsecsElapsed();

    // Keyframe direkt am Encoder anfordern
    GstElement *enc = gst_bin_get_by_name(GST_BIN(pipeline), "enc");
    if (enc) {
        GstPad *srcPad = gst_element_get_static_pad(enc, "src");
        if (srcPad) {
            GstEvent *forceKeyUnit = gst_video_event_new_upstream_force_key_unit(
                GST_CLOCK_TIME_NONE, TRUE, 0);
            gst_pad_send_event(srcPad, forceKeyUnit);
            gst_object_unref(srcPad);
        }
        gst_object_unref(enc);
    }

    isPaused = false;
    qDebug().noquote() << global::nameOutput << "Continue record";
}


void PipeWire_wl::stopStream()
{
    if (!pipeline) return;

    qDebug().noquote() << global::nameOutput << "Sende EOS zum Beenden...";

    if (isPaused) {
        totalPausedNs += pauseTimer.nsecsElapsed();
        isPaused = false;
        // Wichtig: Falls pausiert, muss die Pipeline laufen, damit EOS durchfließen kann
        gst_element_set_state(pipeline, GST_STATE_PLAYING);
    }
/*
    // Hilfsfunktion (Lambda), die das EOS direkt in den Datenstrom hinter die Live-Source schiebt
    auto sendEosToSrcPad = [this](const char* srcName) {
        GstElement *src = gst_bin_get_by_name(GST_BIN(pipeline), srcName);
        if (src) {
            GstPad *srcpad = gst_element_get_static_pad(src, "src");
            if (srcpad) {
                qDebug().noquote() << global::nameOutput << "Sende EOS an SrcPad von:" << srcName;
                gst_pad_push_event(srcpad, gst_event_new_eos());
                gst_object_unref(srcpad);
            }
            gst_object_unref(src);
        }
    };

    // Beide Sources (Video & Audio) beenden, damit der Muxer sauber abschließen kann
    sendEosToSrcPad("screen_src");

    for(int x = 0; x < audioStringList.count(); x++){
        QString id = audioStringList.at(x).section(":::", 0, 0);
        sendEosToSrcPad(QString("audio_src_%1").arg(id).toLatin1());
    }
///////////////////////////////
    // Hilfsfunktion (Lambda), die die Live-Source sauber beendet und EOS downstream schickt
     auto sendEosToSrcPad = [this](const char* srcName) {
         GstElement *src = gst_bin_get_by_name(GST_BIN(pipeline), srcName);
         if (src) {
             GstPad *srcpad = gst_element_get_static_pad(src, "src");
             if (srcpad) {
                 GstPad *peer = gst_pad_get_peer(srcpad);

                 qDebug().noquote() << global::nameOutput << "Stoppe Source und sende EOS hinter:" << srcName;

                 // 1. Source hart stoppen (trennt bei pipewiresrc sofort die PipeWire-Loop,
                 //    sodass keine weiteren Frames mehr nachgeschoben werden)
                 gst_element_set_state(src, GST_STATE_NULL);

                 // 2. EOS an das nachfolgende Sink-Pad senden (korrekte GStreamer-Richtung!),
                 //    damit Queue, Encoder und Muxer die Datei sauber finalisieren
                 if (peer) {
                     gst_pad_send_event(peer, gst_event_new_eos());
                     gst_object_unref(peer);
                 }

                 gst_object_unref(srcpad);
             }
             gst_object_unref(src);
         }
     };
*/

    auto sendEosToSrcPad = [this](const char* srcName) {
        GstElement *src = gst_bin_get_by_name(GST_BIN(pipeline), srcName);
        if (src) {
            GstPad *srcpad = gst_element_get_static_pad(src, "src");
            if (srcpad) {
                GstPad *peer = gst_pad_get_peer(srcpad);

                qDebug().noquote() << global::nameOutput << "Sende EOS an Peer und stoppe Source:" << srcName;

                // 1. ZUERST EOS in das nachfolgende Sink-Pad (videoconvert0:sink) schicken,
                //    solange das Pad noch aktiv und nicht flushing ist!
                if (peer) {
                    gst_pad_send_event(peer, gst_event_new_eos());
                    gst_object_unref(peer);
                }

                // 2. DANACH die Live-Source (pipewiresrc) auf NULL setzen,
                //    damit sie keine weiteren Frames mehr nachschieben kann
                gst_element_set_state(src, GST_STATE_NULL);

                gst_object_unref(srcpad);
            }
            gst_object_unref(src);
        }
    };

    // Beide Sources (Video & Audio) beenden, damit der Muxer sauber abschließen kann
    sendEosToSrcPad("screen_src");

    for (int x = 0; x < audioStringList.count(); x++) {
        QString id = audioStringList.at(x).section(":::", 0, 0);
        sendEosToSrcPad(QString("audio_src_%1").arg(id).toLatin1().constData());
    }

}


void PipeWire_wl::cleanupPipeline()
{
    if (!pipeline) return;

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    if (bus) {
        gst_bus_set_sync_handler(bus, nullptr, nullptr, nullptr);
        gst_object_unref(bus);
    }

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(pipeline);
    pipeline = nullptr;
    isPaused = false;

    qDebug().noquote() << global::nameOutput << "Pipeline sauber beendet und freigegeben";
}


