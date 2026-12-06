#include "pipeWire_wl.h"
#include "global.h"

#include <QDebug>
#include <QImage>
#include <QMutexLocker>
#include <QThread>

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

    QStringList stringList;
    stringList << QString("pipewiresrc fd=%1 path=\"%2\" do-timestamp=true resend-last=true keepalive-time=%3")
                  .arg(m_data.vk_fd, m_data.vk_path, m_data.keepaliveTime);
    stringList << "videoconvert";
    stringList << "videorate";
    stringList << "queue max-size-buffers=0 max-size-time=2000000000 max-size-bytes=0";
    stringList << QString("video/x-raw, framerate=%1/1").arg(m_data.framerate);

    // Hinweis zum Überprüfen ob mehere Kerne herangezogen werden
    // Konsole --> htop --> Shift H zeigt alle Kerne
/*    QStringList encList;
    encList << "openh264enc name=enc"
            << QString("qp-min=%1").arg(m_data.qpMinMax)
            << QString("qp-max=%1").arg(m_data.qpMinMax)
            << "usage-type=camera"
            << "complexity=low"
            << QString("multi-thread=%1").arg(QThread::idealThreadCount())
            << "slice-mode=n-slices"
            << QString("num-slices=%1").arg(QThread::idealThreadCount());
*/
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
//    if ( ( VK_getSelectedAudioDevice().count() > 0 ) and ( ui->comboBoxAudioCodec->count() > 0 ) ) {
    if (m_data.audioDevices.isEmpty() == false){
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }
//    }



    // Pipeline for one selected audiodevice
//    if ( ( VK_getSelectedAudioDevice().count() == 1 ) and ( ui->comboBoxAudioCodec->count() > 0 ) )
//    {
    if (m_data.audioDevices.isEmpty() == false){
        stringList << "pipewiresrc target-object=" + m_data.audioDevices.at(0).section(":::", 0, 0);
        stringList << "audioconvert";
        stringList << "audiorate";
        stringList << "audio/x-raw, channels=2";
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << m_data.audioEncoder;
        stringList << "queue max-size-buffers=0 max-size-time=0 max-size-bytes=104857600";
        stringList << "mux.";
    }
//    }
/*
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

*/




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

    // Pad-Probe direkt am src-Pad von h264parse:
    // Übernimmt sowohl das Pausieren (DROP) als auch die exakte Zeitstempel-Korrektur
    GstElement *parser = gst_bin_get_by_name(GST_BIN(pipeline), "parser");
    if (parser) {
        GstPad *srcPad = gst_element_get_static_pad(parser, "src");
        if (srcPad) {
            gst_pad_add_probe(srcPad, GST_PAD_PROBE_TYPE_BUFFER,
                [](GstPad *pad, GstPadProbeInfo *info, gpointer user_data) -> GstPadProbeReturn {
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
                }, this, nullptr);
            gst_object_unref(srcPad);
        }
        gst_object_unref(parser);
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
    }

    // EOS direkt in das sink-Pad von matroskamux senden, damit die MKV sofort abgeschlossen wird
    GstElement *mux = gst_bin_get_by_name(GST_BIN(pipeline), "mux");
    if (mux) {
        GstPad *sinkPad = gst_element_get_static_pad(mux, "video_0");
        if (!sinkPad) {
            // Fallback: erstes verfügbare Sink-Pad von matroskamux holen
            GstIterator *it = gst_element_iterate_sink_pads(mux);
            GValue item = G_VALUE_INIT;
            if (gst_iterator_next(it, &item) == GST_ITERATOR_OK) {
                sinkPad = GST_PAD(g_value_dup_object(&item));
                g_value_unset(&item);
            }
            gst_iterator_free(it);
        }

        if (sinkPad) {
            gst_pad_send_event(sinkPad, gst_event_new_eos());
            gst_object_unref(sinkPad);
        } else {
            gst_element_send_event(pipeline, gst_event_new_eos());
        }
        gst_object_unref(mux);
    } else {
        gst_element_send_event(pipeline, gst_event_new_eos());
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
