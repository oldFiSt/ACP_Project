#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// Minimal Windows COM-port reader for the ST-LINK Virtual COM Port.
// This avoids QtSerialPort and uses only Windows API + QtCore/QtWidgets.
class WinSerial final {
public:
    WinSerial() = default;
    ~WinSerial();
    WinSerial(const WinSerial &) = delete;
    WinSerial &operator=(const WinSerial &) = delete;

    static QStringList availablePorts();
    bool open(const QString &name);
    void close();
    bool isOpen() const;
    QByteArray readAll(); // non-blocking: returns only currently buffered bytes
    QString portName() const { return m_name; }
    QString errorString() const { return m_error; }

private:
    void *m_handle = nullptr;
    QString m_name;
    QString m_error;
};
