#include "MainWindow.h"
#include "VoltagePlot.h"
#include "WinSerial.h"
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <cmath>

static QFrame *makeCard(const QString &title, const QString &color, QLabel *&value, QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName("metricCard");
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 16, 20, 17);
    layout->setSpacing(10);
    auto *name = new QLabel(title, card);
    name->setStyleSheet("color:#9fb1c8;font-size:13px;font-weight:600;background:transparent;");
    value = new QLabel("— В", card);
    value->setStyleSheet(QString("color:%1;font-size:28px;font-weight:700;background:transparent;").arg(color));
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(name);
    layout->addWidget(value);
    return card;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), m_port(new WinSerial()), m_pollTimer(new QTimer(this)), m_demoTimer(new QTimer(this))
{
    setWindowTitle("ADS1220 — монитор напряжения | STM32F103RB");
    resize(1120, 760);
    setMinimumSize(770, 570);
    m_clock.start();

    auto *central = new QWidget(this);
    setCentralWidget(central);
    central->setObjectName("mainRoot");
    auto *main = new QVBoxLayout(central);
    main->setContentsMargins(27, 22, 27, 22);
    main->setSpacing(18);

    auto *title = new QLabel("ADS1220  /  Монитор напряжения", central);
    title->setObjectName("screenTitle");
    auto *subtitle = new QLabel("STM32F103RB  •  24-битный АЦП  •  AIN0 и AIN1 относительно GND", central);
    subtitle->setObjectName("mutedText");
    main->addWidget(title);
    main->addWidget(subtitle);

    auto *testNotice = new QLabel(
        "ТЕСТ UART: при тестовой прошивке значения генерирует STM32, а не измеряет ADS1220.", central);
    testNotice->setStyleSheet("color:#f6c376;background:transparent;font-size:12px;font-weight:600;");
    testNotice->setWordWrap(true);
    main->addWidget(testNotice);

    auto *controls = new QFrame(central);
    controls->setObjectName("toolbar");
    auto *buttons = new QHBoxLayout(controls);
    buttons->setContentsMargins(13, 12, 13, 12);
    m_portList = new QComboBox(controls);
    m_portList->setMinimumWidth(210);
    auto *scan = new QPushButton("Обновить COM", controls);
    m_connectButton = new QPushButton("Подключиться", controls);
    m_connectButton->setObjectName("primaryButton");
    m_demoButton = new QPushButton("Демо", controls);
    auto *csv = new QPushButton("Сохранить CSV", controls);
    buttons->addWidget(m_portList, 2);
    buttons->addWidget(scan);
    buttons->addWidget(m_connectButton);
    buttons->addWidget(m_demoButton);
    buttons->addWidget(csv);
    main->addWidget(controls);

    m_status = new QLabel(central);
    m_status->setObjectName("statusText");
    setStatus("НЕТ ПОДКЛЮЧЕНИЯ — откройте COM-порт или проверьте интерфейс в деморежиме", "#d8a46a");
    main->addWidget(m_status);

    auto *metricRow = new QHBoxLayout();
    metricRow->setSpacing(14);
    metricRow->addWidget(makeCard("AIN0 относительно GND", "#5bdaac", m_v0, central));
    metricRow->addWidget(makeCard("AIN1 относительно GND", "#73abf7", m_v1, central));
    metricRow->addWidget(makeCard("AIN0 − AIN1 (расчёт)", "#f6c376", m_delta, central));
    main->addLayout(metricRow);

    auto *plotCard = new QFrame(central);
    plotCard->setObjectName("plotCard");
    auto *plotLayout = new QVBoxLayout(plotCard);
    plotLayout->setContentsMargins(12, 13, 12, 13);
    auto *plotHeader = new QHBoxLayout();
    auto *plotTitle = new QLabel("ИСТОРИЯ НАПРЯЖЕНИЯ  •  ПОСЛЕДНИЕ 15 СЕКУНД", plotCard);
    plotTitle->setStyleSheet("color:#dce7f6;font-weight:700;font-size:12px;letter-spacing:1px;background:transparent;");
    auto *legend = new QLabel("<span style='color:#5bdaac'>● AIN0</span>　<span style='color:#73abf7'>● AIN1</span>", plotCard);
    legend->setStyleSheet("background:transparent;font-size:12px;");
    plotHeader->addWidget(plotTitle);
    plotHeader->addStretch();
    plotHeader->addWidget(legend);
    plotLayout->addLayout(plotHeader);
    m_plot = new VoltagePlot(plotCard);
    plotLayout->addWidget(m_plot, 1);
    main->addWidget(plotCard, 1);

    auto *bottom = new QHBoxLayout();
    auto *protocol = new QLabel("Протокол UART: t_ms,AIN0_µV,AIN1_µV  •  115200, 8N1", central);
    protocol->setObjectName("mutedText");
    m_count = new QLabel("Принято отсчётов: 0", central);
    m_count->setObjectName("mutedText");
    bottom->addWidget(protocol);
    bottom->addStretch();
    bottom->addWidget(m_count);
    main->addLayout(bottom);

    m_lastLine = new QLabel("Последний UART-пакет: —", central);
    m_lastLine->setObjectName("mutedText");
    m_lastLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
    main->addWidget(m_lastLine);

    setStyleSheet(R"(
        #mainRoot { background:#0c1320; }
        #screenTitle { background:transparent; color:#f0f5fc; font-size:25px; font-weight:700; }
        #mutedText { color:#8da0ba; background:transparent; font-size:12px; }
        #toolbar, #metricCard, #plotCard { background:#172235; border:1px solid #2a3a52; border-radius:12px; }
        #metricCard QLabel, #plotCard QLabel { border:none; }
        QComboBox, QPushButton { background:#233249; color:#f0f5fc; border:1px solid #384b65;
            padding:10px 12px; border-radius:7px; font-size:12px; }
        QComboBox QAbstractItemView { background:#233249; color:#f0f5fc; selection-background-color:#355879; }
        QPushButton:hover { background:#344a64; }
        QPushButton:disabled { color:#6a7a90; }
        #primaryButton { background:#238869; border:1px solid #329d7d; font-weight:700; }
        #primaryButton:hover { background:#2aa27d; }
        #statusText { background:transparent; font-size:12px; font-weight:700; }
    )");

    connect(scan, &QPushButton::clicked, this, [this] { refreshPorts(); });
    connect(m_connectButton, &QPushButton::clicked, this, [this] { toggleConnection(); });
    connect(m_demoButton, &QPushButton::clicked, this, [this] { toggleDemo(); });
    connect(csv, &QPushButton::clicked, this, [this] { exportCsv(); });
    // Read the Windows COM port without blocking the Qt user interface.
    m_pollTimer->setInterval(25);
    connect(m_pollTimer, &QTimer::timeout, this, [this] {
        onSerialBytes();
        if (!m_port->isOpen()) {
            m_pollTimer->stop();
            m_connectButton->setText("Подключиться");
            m_portList->setEnabled(true);
            setStatus("ОШИБКА COM: " + m_port->errorString(), "#fa8989");
        }
    });

    m_demoTimer->setInterval(60);
    connect(m_demoTimer, &QTimer::timeout, this, [this] {
        double t = m_clock.elapsed() / 1000.0;
        constexpr double twoPi = 6.283185307179586;
        double ain0 = 1.0 + 0.42 * std::sin(twoPi * 0.6 * t);
        double ain1 = 0.42 + 0.18 * std::sin(twoPi * 0.6 * t + 1.3);
        appendReading(static_cast<qint64>(t * 1000), ain0, ain1);
    });
    refreshPorts();
}

MainWindow::~MainWindow()
{
    m_pollTimer->stop();
    m_port->close();
    delete m_port;
}

void MainWindow::setStatus(const QString &text, const QString &color)
{
    m_status->setText(text);
    m_status->setStyleSheet("background:transparent;font-weight:700;font-size:12px;color:" + color + ";");
}

void MainWindow::refreshPorts()
{
    QString oldPort = m_portList->currentData().toString();
    m_portList->clear();
    int candidate = -1;
    for (const auto &name : WinSerial::availablePorts()) {
        m_portList->addItem(name, name);
        if (name == oldPort) candidate = m_portList->count() - 1;
    }
    if (candidate >= 0) m_portList->setCurrentIndex(candidate);
    if (m_portList->count() == 0) m_portList->addItem("COM-порты не найдены", "");
}

void MainWindow::toggleConnection()
{
    if (m_port->isOpen()) {
        m_pollTimer->stop();
        m_port->close();
        m_connectButton->setText("Подключиться");
        m_portList->setEnabled(true);
        setStatus("ОТКЛЮЧЕНО ОТ STM32", "#d8a46a");
        return;
    }
    if (m_demo) toggleDemo();
    const QString name = m_portList->currentData().toString();
    if (name.isEmpty()) {
        QMessageBox::information(this, "COM-порт", "Подключите NUCLEO-F103RB и нажмите «Обновить COM». ");
        return;
    }
    if (!m_port->open(name)) {
        QMessageBox::warning(this, "Ошибка подключения", m_port->errorString());
        return;
    }
    m_buffer.clear();
    m_plot->clearPlot();
    m_samples.clear();
    m_clock.restart();
    m_receivedCount = 0;
    m_count->setText("Принято отсчётов: 0");
    m_lastLine->setText("Последний UART-пакет: —");
    m_connectButton->setText("Отключиться");
    m_portList->setEnabled(false);
    m_pollTimer->start();
    setStatus("COM ПОДКЛЮЧЕН — ожидаются измерения от STM32", "#f6c376");
}

void MainWindow::toggleDemo()
{
    if (m_demo) {
        m_demoTimer->stop();
        m_demo = false;
        m_demoButton->setText("Демо");
        setStatus("ДЕМОРЕЖИМ ОСТАНОВЛЕН", "#d8a46a");
    } else {
        if (m_port->isOpen()) toggleConnection();
        m_demo = true;
        m_demoButton->setText("Стоп демо");
        m_plot->clearPlot();
        m_samples.clear();
        m_clock.restart();
        m_receivedCount = 0;
        m_count->setText("Принято отсчётов: 0");
        m_lastLine->setText("Демонстрация: COM-порт не используется");
        setStatus("ДЕМО — ГРАФИК СИНТЕТИЧЕСКИЙ, ДАННЫЕ НЕ С ПЛАТЫ", "#f6c376");
        m_demoTimer->start();
    }
}

void MainWindow::onSerialBytes()
{
    m_buffer += m_port->readAll();
    // Protect against garbage input/incorrect baudrate without growing memory indefinitely.
    if (m_buffer.size() > 16384) {
        m_buffer.clear();
        setStatus("НЕКОРРЕКТНЫЕ ДАННЫЕ UART: проверьте 115200 8N1", "#fa8989");
        return;
    }
    int newlinePos = -1;
    while ((newlinePos = m_buffer.indexOf('\n')) >= 0) {
        QByteArray line = m_buffer.left(newlinePos).trimmed();
        m_buffer.remove(0, newlinePos + 1);
        processLine(line);
    }
}

void MainWindow::processLine(const QByteArray &line)
{
    const auto fields = line.split(',');
    if (fields.size() != 3) return;
    bool okTime = false, ok0 = false, ok1 = false;
    const qint64 millis = fields[0].trimmed().toLongLong(&okTime);
    const qint64 microV0 = fields[1].trimmed().toLongLong(&ok0);
    const qint64 microV1 = fields[2].trimmed().toLongLong(&ok1);
    if (!(okTime && ok0 && ok1)) return;
    const double v0 = static_cast<double>(microV0) / 1000000.0;
    const double v1 = static_cast<double>(microV1) / 1000000.0;
    if (std::abs(v0) > 10.0 || std::abs(v1) > 10.0) return;
    appendReading(millis, v0, v1);
    m_lastLine->setText("Последний UART-пакет: " + QString::fromLatin1(line));
    setStatus("ПОЛУЧАЕМ ПАКЕТЫ ОТ STM32 ПО UART  ●  " + m_port->portName(), "#5bdaac");
}

void MainWindow::appendReading(qint64 millis, double ain0V, double ain1V)
{
    const double time = m_clock.elapsed() / 1000.0;
    m_plot->addPoint(time, ain0V, ain1V);
    m_v0->setText(QString::number(ain0V, 'f', 6) + " В");
    m_v1->setText(QString::number(ain1V, 'f', 6) + " В");
    m_delta->setText(QString::number(ain0V - ain1V, 'f', 6) + " В");
    m_samples.append({QDateTime::currentDateTime().toString(Qt::ISODateWithMs), millis, ain0V, ain1V});
    while (m_samples.size() > 100000) m_samples.remove(0, 1000);
    m_count->setText("Принято отсчётов: " + QString::number(++m_receivedCount));
}

void MainWindow::exportCsv()
{
    if (m_samples.isEmpty()) {
        QMessageBox::information(this, "Нет данных", "Сначала получите несколько измерений.");
        return;
    }
    const QString fileName = QFileDialog::getSaveFileName(this, "Сохранить измерения",
                "ADS1220_measurements.csv", "CSV (*.csv)");
    if (fileName.isEmpty()) return;
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка сохранения", file.errorString());
        return;
    }
    QTextStream output(&file);
    output << "timestamp_local,stm32_ms,ain0_V,ain1_V,delta_V\n";
    for (const auto &s : m_samples) {
        output << s.timestamp << ',' << s.stm32Millis << ','
               << QString::number(s.ain0, 'f', 6) << ','
               << QString::number(s.ain1, 'f', 6) << ','
               << QString::number(s.ain0 - s.ain1, 'f', 6) << '\n';
    }
}
