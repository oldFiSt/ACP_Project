#include "WinSerial.h"

#ifndef Q_OS_WIN
#error WinSerial uses the Windows API.
#endif

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <QRegularExpression>
#include <algorithm>
#include <cwchar>
#include <vector>

static QString winError(const QString &prefix)
{
    const DWORD code = GetLastError();
    wchar_t *message = nullptr;
    const DWORD len = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                         FORMAT_MESSAGE_IGNORE_INSERTS,
                                     nullptr, code, 0, reinterpret_cast<LPWSTR>(&message), 0, nullptr);
    const QString detail = (len && message) ? QString::fromWCharArray(message).trimmed()
                                             : QString("Код ошибки Windows: %1").arg(code);
    if (message) LocalFree(message);
    return prefix + ": " + detail;
}

WinSerial::~WinSerial()
{
    close();
}

QStringList WinSerial::availablePorts()
{
    // QueryDosDeviceW returns a double-null-terminated list including COM ports.
    // This does not require SetupAPI or Qt SerialPort.
    std::vector<wchar_t> names(65536, L'\0');
    if (!QueryDosDeviceW(nullptr, names.data(), static_cast<DWORD>(names.size())))
        return {};

    QStringList result;
    const QRegularExpression comPattern(QStringLiteral("^COM[0-9]+$"),
                                        QRegularExpression::CaseInsensitiveOption);
    for (const wchar_t *p = names.data(); *p; p += wcslen(p) + 1) {
        const QString name = QString::fromWCharArray(p);
        if (comPattern.match(name).hasMatch())
            result.append(name.toUpper());
    }
    std::sort(result.begin(), result.end(), [](const QString &a, const QString &b) {
        return a.mid(3).toInt() < b.mid(3).toInt();
    });
    result.removeDuplicates();
    return result;
}

bool WinSerial::open(const QString &name)
{
    close();
    m_error.clear();
    if (!QRegularExpression("^COM[0-9]+$", QRegularExpression::CaseInsensitiveOption)
             .match(name).hasMatch()) {
        m_error = "Неверное имя COM-порта";
        return false;
    }

    const QString path = QStringLiteral("\\\\.\\") + name;
    HANDLE h = CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
                           0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        m_error = winError("Не удалось открыть " + name + " (возможно, порт занят)");
        return false;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(h, &dcb)) {
        m_error = winError("GetCommState");
        CloseHandle(h);
        return false;
    }
    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    if (!SetCommState(h, &dcb)) {
        m_error = winError("SetCommState (115200, 8N1)");
        CloseHandle(h);
        return false;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = MAXDWORD;
    if (!SetCommTimeouts(h, &timeouts)) {
        m_error = winError("SetCommTimeouts");
        CloseHandle(h);
        return false;
    }
    PurgeComm(h, PURGE_RXCLEAR);
    m_handle = h;
    m_name = name;
    return true;
}

void WinSerial::close()
{
    if (m_handle) {
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
    m_name.clear();
}

bool WinSerial::isOpen() const
{
    return m_handle != nullptr;
}

QByteArray WinSerial::readAll()
{
    if (!isOpen()) return {};
    HANDLE h = static_cast<HANDLE>(m_handle);
    DWORD errors = 0;
    COMSTAT status{};
    if (!ClearCommError(h, &errors, &status)) {
        m_error = winError("Ошибка чтения COM-порта");
        close();
        return {};
    }
    if (status.cbInQue == 0) return {};
    const DWORD bytesToRead = (std::min)(status.cbInQue, DWORD(4096));
    char buffer[4096];
    DWORD bytesRead = 0;
    if (!ReadFile(h, buffer, bytesToRead, &bytesRead, nullptr)) {
        m_error = winError("ReadFile");
        close();
        return {};
    }
    return QByteArray(buffer, static_cast<qsizetype>(bytesRead));
}
