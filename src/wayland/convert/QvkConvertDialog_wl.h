#ifndef QVKCONVERTDIALOG_WL_H
#define QVKCONVERTDIALOG_WL_H

#include <QDialog>
#include <gst/gst.h>
#include <QTimer>
#include <QDateTime>

namespace Ui {
class QvkConvertDialog_wl;
}

class QvkConvertDialog_wl : public QDialog
{
    Q_OBJECT

public:
    explicit QvkConvertDialog_wl(QString filePath, QWidget *parent = nullptr);
    ~QvkConvertDialog_wl();
    Ui::QvkConvertDialog_wl *ui;


private:
    QString muxerVideoFilename = "";
    static gboolean set_pipeline_null_idle(gpointer data);
    static GstBusSyncReply call_bus_message_convert_gif(GstBus *bus, GstMessage *message, gpointer data);
    static bool is_FileOpenByAnyProcess(QString targetFilePath);
    GstElement *pipelineGIF = nullptr;
    QTimer *m_timer = nullptr;
    QTime remaining_time_start;
    qint64 oldTime = QDateTime::currentSecsSinceEpoch();
    bool abort = false;

public slots:
    void slot_convert_mkv_to_gif(QString filePath);

private slots:
    void slot_onTick100ms();

signals:
    void signal_gst_eos(QString msg);
    void signal_gst_convert_finished();
    void signal_gst_stream_start();
    void signal_progress_changed(qreal percent);
    void signal_gst_stream_start_time(QTime timeStart);
    void signal_gst_stream_position_duration(qreal pos_ms, qreal dur_ms);

protected:
    void closeEvent(QCloseEvent *event) override;

};

#endif // QVKCONVERTDIALOG_WL_H
