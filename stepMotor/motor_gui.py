#!/usr/bin/env python3
"""Qt-приложение для управления шаговым двигателем через motor_cli.ino."""

import sys
import time

import serial
import serial.tools.list_ports
from PySide6.QtGui import QFont
from PySide6.QtWidgets import (
    QApplication, QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
    QPushButton, QLabel, QComboBox, QSpinBox, QPlainTextEdit, QGroupBox,
)

DEFAULT_BAUD = 9600
CONNECT_WAIT_S = 2  # Arduino перезагружается при открытии порта (DTR)


class MotorControlWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("Управление шаговым двигателем")
        self.ser = None
        self.direction = None

        self._build_ui()
        self._refresh_ports()
        self._set_connected_ui(False)

    def _build_ui(self):
        central = QWidget()
        self.setCentralWidget(central)
        layout = QVBoxLayout(central)

        conn_box = QGroupBox("Подключение")
        conn_layout = QHBoxLayout(conn_box)
        self.port_combo = QComboBox()
        self.port_combo.setEditable(True)
        self.refresh_btn = QPushButton("Обновить")
        self.refresh_btn.clicked.connect(self._refresh_ports)
        self.connect_btn = QPushButton("Подключить")
        self.connect_btn.clicked.connect(self._toggle_connection)
        conn_layout.addWidget(QLabel("Порт:"))
        conn_layout.addWidget(self.port_combo, 1)
        conn_layout.addWidget(self.refresh_btn)
        conn_layout.addWidget(self.connect_btn)
        layout.addWidget(conn_box)

        self.status_label = QLabel("Отключено")
        layout.addWidget(self.status_label)

        dir_box = QGroupBox("Направление")
        dir_layout = QHBoxLayout(dir_box)
        self.left_btn = QPushButton("◀ Влево")
        self.stop_btn = QPushButton("■ Стоп")
        self.right_btn = QPushButton("Вправо ▶")
        for btn in (self.left_btn, self.stop_btn, self.right_btn):
            btn.setMinimumHeight(48)
        self.left_btn.clicked.connect(lambda: self._send_direction("LEFT"))
        self.right_btn.clicked.connect(lambda: self._send_direction("RIGHT"))
        self.stop_btn.clicked.connect(lambda: self._send_direction("STOP"))
        dir_layout.addWidget(self.left_btn)
        dir_layout.addWidget(self.stop_btn)
        dir_layout.addWidget(self.right_btn)
        layout.addWidget(dir_box)

        speed_box = QGroupBox("Скорость (задержка между полушагами, мс)")
        speed_layout = QHBoxLayout(speed_box)
        self.speed_spin = QSpinBox()
        self.speed_spin.setRange(1, 1000)
        self.speed_spin.setValue(3)
        self.speed_spin.editingFinished.connect(self._apply_speed)
        self.speed_apply_btn = QPushButton("Применить")
        self.speed_apply_btn.clicked.connect(self._apply_speed)
        speed_layout.addWidget(self.speed_spin)
        speed_layout.addWidget(self.speed_apply_btn)
        layout.addWidget(speed_box)

        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        self.log.setMaximumBlockCount(500)
        layout.addWidget(self.log, 1)

        self.control_widgets = [
            self.left_btn, self.stop_btn, self.right_btn,
            self.speed_spin, self.speed_apply_btn,
        ]

    def _refresh_ports(self):
        current = self.port_combo.currentText()
        self.port_combo.clear()
        ports = [p.device for p in serial.tools.list_ports.comports()]
        if not ports:
            ports = ["/dev/ttyUSB0"]
        self.port_combo.addItems(ports)
        if current in ports:
            self.port_combo.setCurrentText(current)

    def _set_connected_ui(self, connected):
        for w in self.control_widgets:
            w.setEnabled(connected)
        self.connect_btn.setText("Отключить" if connected else "Подключить")
        self.port_combo.setEnabled(not connected)
        self.refresh_btn.setEnabled(not connected)

    def _toggle_connection(self):
        if self.ser is None:
            self._connect()
        else:
            self._disconnect()

    def _connect(self):
        port = self.port_combo.currentText().strip()
        if not port:
            self._log("Не выбран порт")
            return
        self.status_label.setText(f"Подключение к {port}...")
        self.connect_btn.setEnabled(False)
        QApplication.processEvents()
        try:
            ser = serial.Serial(port, DEFAULT_BAUD, timeout=2)
            time.sleep(CONNECT_WAIT_S)
            ser.reset_input_buffer()
            line = ser.readline().decode(errors="replace").strip()
        except serial.SerialException as e:
            self.connect_btn.setEnabled(True)
            self.status_label.setText("Ошибка подключения")
            self._log(f"Ошибка подключения к {port}: {e}")
            return

        self.ser = ser
        self.direction = None
        self.connect_btn.setEnabled(True)
        if line == "READY":
            self.status_label.setText(f"Подключено: {port}")
            self._log(f"Подключено к {port}, плата готова")
        else:
            self.status_label.setText(f"Подключено: {port} (нет READY)")
            self._log(f"Подключено к {port}, но не получили READY (получено: {line!r})")
        self._set_connected_ui(True)
        self._apply_speed()

    def _disconnect(self):
        if self.ser is not None:
            self._send_command("STOP")
            self.ser.close()
            self.ser = None
        self.direction = None
        self._update_direction_highlight()
        self.status_label.setText("Отключено")
        self._set_connected_ui(False)
        self._log("Отключено")

    def _send_command(self, command):
        if self.ser is None:
            return None
        try:
            self.ser.write((command + "\n").encode())
            reply = self.ser.readline().decode(errors="replace").strip()
        except serial.SerialException as e:
            self._log(f"Ошибка связи: {e}")
            self._disconnect()
            return None
        self._log(f"> {command}")
        self._log(f"< {reply if reply else '(нет ответа)'}")
        return reply

    def _send_direction(self, command):
        self._send_command(command)
        self.direction = command if command != "STOP" else None
        self._update_direction_highlight()

    def _update_direction_highlight(self):
        bold = QFont()
        bold.setBold(True)
        normal = QFont()
        self.left_btn.setFont(bold if self.direction == "LEFT" else normal)
        self.right_btn.setFont(bold if self.direction == "RIGHT" else normal)

    def _apply_speed(self):
        self._send_command(f"SPEED {self.speed_spin.value()}")

    def _log(self, text):
        self.log.appendPlainText(text)

    def closeEvent(self, event):
        if self.ser is not None:
            self._disconnect()
        event.accept()


def main():
    app = QApplication(sys.argv)
    window = MotorControlWindow()
    window.resize(420, 480)
    window.show()
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
