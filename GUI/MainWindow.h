#pragma once
#include <QMainWindow>
#include <QByteArray>
#include <QVector>
#include <QElapsedTimer>

class WinSerial;
class QComboBox;
class QPushButton;
class QLabel;
class QTimer;
class VoltagePlot;

struct RecordedSample {
    QString timestamp;
    qint64 stm32Millis;
    double ain0;
    double ain1;
};

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void refreshPorts();
    void toggleConnection();
    void toggleDemo();
    void onSerialBytes();
    void processLine(const QByteArray &line);
    void appendReading(qint64 millis, double ain0V, double ain1V);
    void exportCsv();
    void setStatus(const QString &text, const QString &color);

    WinSerial *m_port;
    QTimer *m_pollTimer;
    QTimer *m_demoTimer;
    QComboBox *m_portList;
    QPushButton *m_connectButton;
    QPushButton *m_demoButton;
    QLabel *m_status;
    QLabel *m_v0;
    QLabel *m_v1;
    QLabel *m_delta;
    QLabel *m_count;
    QLabel *m_lastLine;
    VoltagePlot *m_plot;
    QByteArray m_buffer;
    QVector<RecordedSample> m_samples;
    QElapsedTimer m_clock;
    quint64 m_receivedCount = 0;
    bool m_demo = false;
};
