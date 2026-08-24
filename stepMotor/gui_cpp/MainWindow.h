#pragma once

#include <QMainWindow>
#include <QSerialPort>
#include <QList>

class QComboBox;
class QPushButton;
class QLabel;
class QSpinBox;
class QSlider;
class QToolButton;
class QPlainTextEdit;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void refreshPorts();
    void toggleConnection();
    void sendDirection(const QString &command);
    void onSpeedSliderReleased();
    void onSpeedSliderMoved(int rawValue);
    void onAdvancedSpeedEdited();
    void onReadyRead();
    void onSerialError(QSerialPort::SerialPortError error);
    void onReadyTimeout();
    void onSpinnerTick();
    void onDetailsToggled(bool expanded);

private:
    void connectPort();
    void disconnectPort();
    void tryAutoConnect();
    void sendCommand(const QString &command);
    void setConnectedUi(bool connected);
    void updateDirectionHighlight();
    void applySpeedMs(int delayMs, bool syncSlider);
    void setStatusDot(const QString &color);
    void log(const QString &text);

    QSerialPort *m_serial = nullptr;
    QString m_direction;
    bool m_awaitingReady = false;
    QByteArray m_rxBuffer;

    QComboBox *m_portCombo;
    QPushButton *m_refreshBtn;
    QPushButton *m_connectBtn;
    QLabel *m_statusDot;
    QLabel *m_statusLabel;
    QLabel *m_spinnerLabel;
    QTimer *m_spinnerTimer;
    int m_spinnerFrame = 0;

    QPushButton *m_leftBtn;
    QPushButton *m_stopBtn;
    QPushButton *m_rightBtn;

    QSlider *m_speedSlider;
    QLabel *m_speedValueLabel;

    QToolButton *m_detailsToggle;
    QWidget *m_detailsPanel;
    QSpinBox *m_speedSpinAdvanced;
    QPlainTextEdit *m_log;

    QList<QWidget *> m_controlWidgets;
};
