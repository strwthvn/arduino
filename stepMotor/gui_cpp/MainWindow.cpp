#include "MainWindow.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSerialPortInfo>
#include <QShortcut>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace {
constexpr int kDefaultBaud = QSerialPort::Baud9600;
constexpr int kReadyTimeoutMs = 5000;
constexpr int kSpinnerIntervalMs = 120;
const QStringList kSpinnerFrames = {"⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏"};

// USB VID/PID чипа CH340 на нашей плате (Arduino Nano clone) — для автообнаружения порта.
constexpr quint16 kBoardVendorId = 0x1A86;
constexpr quint16 kBoardProductId = 0x7523;

// Half-шагов на один оборот выходного вала 28BYJ-48 (редуктор 64:1) — см. stepMotor/doc/info.md.
constexpr int kStepsPerRevolution = 4096;
constexpr double kMinRpm = 1.0;
constexpr double kMaxRpm = 14.65;  // соответствует минимальной задержке прошивки в 1 мс/полушаг
constexpr int kDefaultDelayMs = 3;
constexpr double kRpmSliderScale = 100.0;  // ползунок хранит об/мин * 100 (сотые доли)

int rpmToDelayMs(double rpm) {
    const double clamped = qBound(kMinRpm, rpm, kMaxRpm);
    const double delayMs = 60000.0 / (clamped * kStepsPerRevolution);
    return qBound(1, qRound(delayMs), 1000);
}

double delayMsToRpm(int delayMs) {
    return 60000.0 / (qMax(1, delayMs) * static_cast<double>(kStepsPerRevolution));
}

int rpmToSliderValue(double rpm) {
    return qRound(rpm * kRpmSliderScale);
}

double sliderValueToRpm(int value) {
    return value / kRpmSliderScale;
}
}  // namespace

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Управление шаговым двигателем");

    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *layout = new QVBoxLayout(central);

    auto *connBox = new QGroupBox("Подключение", central);
    auto *connLayout = new QHBoxLayout(connBox);
    m_portCombo = new QComboBox(connBox);
    m_portCombo->setEditable(true);
    m_refreshBtn = new QPushButton("Обновить", connBox);
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshPorts);
    m_connectBtn = new QPushButton("Подключить", connBox);
    connect(m_connectBtn, &QPushButton::clicked, this, &MainWindow::toggleConnection);
    connLayout->addWidget(new QLabel("Порт:", connBox));
    connLayout->addWidget(m_portCombo, 1);
    connLayout->addWidget(m_refreshBtn);
    connLayout->addWidget(m_connectBtn);
    layout->addWidget(connBox);

    auto *statusRow = new QHBoxLayout();
    m_statusDot = new QLabel(central);
    m_statusDot->setFixedSize(14, 14);
    m_statusLabel = new QLabel("Отключено", central);
    m_spinnerLabel = new QLabel(central);
    m_spinnerLabel->setStyleSheet("font-size: 16px;");
    statusRow->addWidget(m_statusDot);
    statusRow->addWidget(m_statusLabel);
    statusRow->addStretch(1);
    statusRow->addWidget(m_spinnerLabel);
    layout->addLayout(statusRow);
    setStatusDot("#888888");

    m_spinnerTimer = new QTimer(this);
    m_spinnerTimer->setInterval(kSpinnerIntervalMs);
    connect(m_spinnerTimer, &QTimer::timeout, this, &MainWindow::onSpinnerTick);

    auto *dirBox = new QGroupBox("Управление", central);
    auto *dirLayout = new QHBoxLayout(dirBox);
    m_leftBtn = new QPushButton("◀ Влево", dirBox);
    m_leftBtn->setToolTip("Клавиша ←");
    m_stopBtn = new QPushButton("■ Стоп", dirBox);
    m_stopBtn->setToolTip("Клавиша Пробел");
    m_rightBtn = new QPushButton("Вправо ▶", dirBox);
    m_rightBtn->setToolTip("Клавиша →");
    for (auto *btn : {m_leftBtn, m_stopBtn, m_rightBtn}) {
        btn->setMinimumHeight(60);
    }
    connect(m_leftBtn, &QPushButton::clicked, this, [this] { sendDirection("LEFT"); });
    connect(m_rightBtn, &QPushButton::clicked, this, [this] { sendDirection("RIGHT"); });
    connect(m_stopBtn, &QPushButton::clicked, this, [this] { sendDirection("STOP"); });
    dirLayout->addWidget(m_leftBtn);
    dirLayout->addWidget(m_stopBtn);
    dirLayout->addWidget(m_rightBtn);
    layout->addWidget(dirBox);

    connect(new QShortcut(QKeySequence(Qt::Key_Left), this), &QShortcut::activated, this,
            [this] { sendDirection("LEFT"); });
    connect(new QShortcut(QKeySequence(Qt::Key_Right), this), &QShortcut::activated, this,
            [this] { sendDirection("RIGHT"); });
    connect(new QShortcut(QKeySequence(Qt::Key_Space), this), &QShortcut::activated, this,
            [this] { sendDirection("STOP"); });

    auto *speedBox = new QGroupBox("Скорость", central);
    auto *speedLayout = new QVBoxLayout(speedBox);
    m_speedValueLabel = new QLabel(speedBox);
    m_speedValueLabel->setAlignment(Qt::AlignCenter);
    m_speedSlider = new QSlider(Qt::Horizontal, speedBox);
    m_speedSlider->setRange(rpmToSliderValue(kMinRpm), rpmToSliderValue(kMaxRpm));
    const int defaultSliderValue = qBound(m_speedSlider->minimum(),
                                           rpmToSliderValue(delayMsToRpm(kDefaultDelayMs)),
                                           m_speedSlider->maximum());
    m_speedSlider->setValue(defaultSliderValue);
    m_speedSlider->setTickPosition(QSlider::TicksBelow);
    m_speedSlider->setTickInterval(rpmToSliderValue(1.0) - rpmToSliderValue(0.0));  // риска раз в 1 об/мин
    connect(m_speedSlider, &QSlider::valueChanged, this, &MainWindow::onSpeedSliderMoved);
    connect(m_speedSlider, &QSlider::sliderReleased, this, &MainWindow::onSpeedSliderReleased);
    auto *speedEndsRow = new QHBoxLayout();
    speedEndsRow->addWidget(new QLabel(QString("%1 об/мин").arg(kMinRpm, 0, 'f', 2), speedBox));
    speedEndsRow->addStretch(1);
    speedEndsRow->addWidget(new QLabel(QString("%1 об/мин").arg(kMaxRpm, 0, 'f', 2), speedBox));
    speedLayout->addWidget(m_speedValueLabel);
    speedLayout->addWidget(m_speedSlider);
    speedLayout->addLayout(speedEndsRow);
    layout->addWidget(speedBox);
    onSpeedSliderMoved(defaultSliderValue);

    m_detailsToggle = new QToolButton(central);
    m_detailsToggle->setText("Подробности");
    m_detailsToggle->setCheckable(true);
    m_detailsToggle->setArrowType(Qt::RightArrow);
    m_detailsToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(m_detailsToggle, &QToolButton::toggled, this, &MainWindow::onDetailsToggled);
    layout->addWidget(m_detailsToggle);

    m_detailsPanel = new QWidget(central);
    auto *detailsLayout = new QVBoxLayout(m_detailsPanel);
    detailsLayout->setContentsMargins(0, 0, 0, 0);
    auto *advancedRow = new QHBoxLayout();
    advancedRow->addWidget(new QLabel("Точная задержка между полушагами (мс):", m_detailsPanel));
    m_speedSpinAdvanced = new QSpinBox(m_detailsPanel);
    m_speedSpinAdvanced->setRange(1, 1000);
    m_speedSpinAdvanced->setValue(kDefaultDelayMs);
    connect(m_speedSpinAdvanced, &QSpinBox::editingFinished, this, &MainWindow::onAdvancedSpeedEdited);
    advancedRow->addWidget(m_speedSpinAdvanced);
    detailsLayout->addLayout(advancedRow);
    m_log = new QPlainTextEdit(m_detailsPanel);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(500);
    detailsLayout->addWidget(m_log, 1);
    m_detailsPanel->setVisible(false);
    layout->addWidget(m_detailsPanel, 1);

    m_controlWidgets = {m_leftBtn, m_stopBtn, m_rightBtn, m_speedSlider, m_speedSpinAdvanced};

    refreshPorts();
    setConnectedUi(false);
    tryAutoConnect();
}

void MainWindow::refreshPorts() {
    const QString current = m_portCombo->currentText();
    m_portCombo->clear();
    QStringList ports;
    QString knownPort;
    for (const auto &info : QSerialPortInfo::availablePorts()) {
        ports << info.portName();
        if (knownPort.isEmpty() && info.hasVendorIdentifier() && info.hasProductIdentifier() &&
            info.vendorIdentifier() == kBoardVendorId && info.productIdentifier() == kBoardProductId) {
            knownPort = info.portName();
        }
    }
    if (ports.isEmpty()) {
#ifdef Q_OS_WIN
        ports << "COM3";
#else
        ports << "/dev/ttyUSB0";
#endif
    }
    m_portCombo->addItems(ports);
    if (!knownPort.isEmpty()) {
        m_portCombo->setCurrentText(knownPort);
    } else if (ports.contains(current)) {
        m_portCombo->setCurrentText(current);
    }
}

void MainWindow::tryAutoConnect() {
    if (m_serial != nullptr) {
        return;
    }
    bool found = false;
    for (const auto &info : QSerialPortInfo::availablePorts()) {
        if (info.hasVendorIdentifier() && info.hasProductIdentifier() &&
            info.vendorIdentifier() == kBoardVendorId && info.productIdentifier() == kBoardProductId) {
            found = true;
            break;
        }
    }
    if (found) {
        log("Плата обнаружена автоматически, подключаюсь...");
        connectPort();
    }
}

void MainWindow::setConnectedUi(bool connected) {
    for (auto *w : m_controlWidgets) {
        w->setEnabled(connected);
    }
    m_connectBtn->setText(connected ? "Отключить" : "Подключить");
    m_portCombo->setEnabled(!connected);
    m_refreshBtn->setEnabled(!connected);
    if (!connected) {
        m_spinnerTimer->stop();
        m_spinnerLabel->clear();
    }
}

void MainWindow::toggleConnection() {
    if (m_serial == nullptr) {
        connectPort();
    } else {
        disconnectPort();
    }
}

void MainWindow::connectPort() {
    const QString portName = m_portCombo->currentText().trimmed();
    if (portName.isEmpty()) {
        log("Не выбран порт");
        return;
    }

    auto *serial = new QSerialPort(this);
    serial->setPortName(portName);
    serial->setBaudRate(kDefaultBaud);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::OneStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);

    if (!serial->open(QIODevice::ReadWrite)) {
        setStatusDot("#e74c3c");
        log(QString("Ошибка подключения к %1: %2").arg(portName, serial->errorString()));
        delete serial;
        return;
    }

    m_serial = serial;
    m_direction.clear();
    m_rxBuffer.clear();
    m_awaitingReady = true;
    connect(m_serial, &QSerialPort::readyRead, this, &MainWindow::onReadyRead);
    connect(m_serial, &QSerialPort::errorOccurred, this, &MainWindow::onSerialError);

    setStatusDot("#f1c40f");
    m_statusLabel->setText(QString("Подключение к %1...").arg(portName));
    m_connectBtn->setText("Отключить");
    m_portCombo->setEnabled(false);
    m_refreshBtn->setEnabled(false);
    log(QString("Порт %1 открыт, ждём READY от платы").arg(portName));

    QTimer::singleShot(kReadyTimeoutMs, this, &MainWindow::onReadyTimeout);
}

void MainWindow::onReadyTimeout() {
    if (m_serial != nullptr && m_awaitingReady) {
        m_awaitingReady = false;
        setStatusDot("#f1c40f");
        m_statusLabel->setText(QString("Подключено: %1 (нет READY)").arg(m_serial->portName()));
        log("Не получили READY от платы за 5 секунд, включаю управление принудительно");
        setConnectedUi(true);
        applySpeedMs(rpmToDelayMs(sliderValueToRpm(m_speedSlider->value())), false);
    }
}

void MainWindow::disconnectPort() {
    if (m_serial != nullptr) {
        sendCommand("STOP");
        m_serial->close();
        m_serial->deleteLater();
        m_serial = nullptr;
    }
    m_direction.clear();
    updateDirectionHighlight();
    setStatusDot("#888888");
    m_statusLabel->setText("Отключено");
    setConnectedUi(false);
    log("Отключено");
}

void MainWindow::sendCommand(const QString &command) {
    if (m_serial == nullptr) {
        return;
    }
    m_serial->write((command + "\n").toUtf8());
    log("> " + command);
}

void MainWindow::sendDirection(const QString &command) {
    if (m_serial == nullptr) {
        return;
    }
    sendCommand(command);
    m_direction = (command == "STOP") ? QString() : command;
    updateDirectionHighlight();
    if (m_direction.isEmpty()) {
        m_spinnerTimer->stop();
        m_spinnerLabel->clear();
    } else {
        m_spinnerFrame = 0;
        m_spinnerTimer->start();
    }
}

void MainWindow::updateDirectionHighlight() {
    QFont bold = m_leftBtn->font();
    bold.setBold(true);
    QFont normal = m_leftBtn->font();
    normal.setBold(false);
    m_leftBtn->setFont(m_direction == "LEFT" ? bold : normal);
    m_rightBtn->setFont(m_direction == "RIGHT" ? bold : normal);
}

void MainWindow::onSpinnerTick() {
    const bool reverse = (m_direction == "LEFT");
    const int frameCount = kSpinnerFrames.size();
    const int index = reverse ? (frameCount - 1 - m_spinnerFrame % frameCount) : (m_spinnerFrame % frameCount);
    m_spinnerLabel->setText(kSpinnerFrames.at(index));
    ++m_spinnerFrame;
}

void MainWindow::onSpeedSliderMoved(int rawValue) {
    m_speedValueLabel->setText(QString("%1 об/мин").arg(sliderValueToRpm(rawValue), 0, 'f', 2));
}

void MainWindow::onSpeedSliderReleased() {
    applySpeedMs(rpmToDelayMs(sliderValueToRpm(m_speedSlider->value())), false);
}

void MainWindow::onAdvancedSpeedEdited() {
    applySpeedMs(m_speedSpinAdvanced->value(), true);
}

void MainWindow::applySpeedMs(int delayMs, bool syncSlider) {
    if (syncSlider) {
        const QSignalBlocker blocker(m_speedSlider);
        const int sliderValue = qBound(m_speedSlider->minimum(),
                                        rpmToSliderValue(delayMsToRpm(delayMs)),
                                        m_speedSlider->maximum());
        m_speedSlider->setValue(sliderValue);
        onSpeedSliderMoved(sliderValue);
    }
    {
        const QSignalBlocker blocker(m_speedSpinAdvanced);
        m_speedSpinAdvanced->setValue(delayMs);
    }
    sendCommand(QString("SPEED %1").arg(delayMs));
}

void MainWindow::onDetailsToggled(bool expanded) {
    m_detailsToggle->setArrowType(expanded ? Qt::DownArrow : Qt::RightArrow);
    m_detailsPanel->setVisible(expanded);
}

void MainWindow::setStatusDot(const QString &color) {
    m_statusDot->setStyleSheet(QString("background-color: %1; border-radius: 7px;").arg(color));
}

void MainWindow::onReadyRead() {
    if (m_serial == nullptr) {
        return;
    }
    m_rxBuffer += m_serial->readAll();

    int newlineIndex;
    while ((newlineIndex = m_rxBuffer.indexOf('\n')) != -1) {
        const QString line = QString::fromUtf8(m_rxBuffer.left(newlineIndex)).trimmed();
        m_rxBuffer.remove(0, newlineIndex + 1);
        if (line.isEmpty()) {
            continue;
        }
        if (m_awaitingReady) {
            m_awaitingReady = false;
            if (line == "READY") {
                setStatusDot("#2ecc71");
                m_statusLabel->setText(QString("Подключено: %1").arg(m_serial->portName()));
                log("Плата готова (READY)");
            } else {
                setStatusDot("#f1c40f");
                m_statusLabel->setText(QString("Подключено: %1 (нет READY)").arg(m_serial->portName()));
                log(QString("Не получили READY, первая строка: %1").arg(line));
            }
            setConnectedUi(true);
            applySpeedMs(rpmToDelayMs(sliderValueToRpm(m_speedSlider->value())), false);
        } else {
            log("< " + line);
        }
    }
}

void MainWindow::onSerialError(QSerialPort::SerialPortError error) {
    if (error == QSerialPort::NoError || m_serial == nullptr) {
        return;
    }
    setStatusDot("#e74c3c");
    log(QString("Ошибка порта: %1").arg(m_serial->errorString()));
    disconnectPort();
}

void MainWindow::log(const QString &text) {
    m_log->appendPlainText(text);
}

void MainWindow::closeEvent(QCloseEvent *event) {
    if (m_serial != nullptr) {
        disconnectPort();
    }
    event->accept();
}
