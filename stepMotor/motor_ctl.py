#!/usr/bin/env python3
"""CLI для управления шаговым двигателем через motor_cli.ino по Serial.

Использование:
  motor_ctl.py right                 - разовая команда, выход
  motor_ctl.py left
  motor_ctl.py stop
  motor_ctl.py speed 5
  motor_ctl.py                       - интерактивный режим (right/left/stop/speed N/exit)
  motor_ctl.py --port /dev/ttyUSB1 right
"""

import argparse
import sys
import time

import serial

DEFAULT_PORT = "/dev/ttyUSB0"
DEFAULT_BAUD = 9600

VALID_COMMANDS = {"right", "left", "stop"}


def normalize(cmd_args):
    if not cmd_args:
        return None
    word = cmd_args[0].lower()
    if word in VALID_COMMANDS:
        return word.upper()
    if word == "speed":
        if len(cmd_args) != 2:
            raise ValueError("speed требует значение, например: speed 5")
        return f"SPEED {cmd_args[1]}"
    raise ValueError(f"неизвестная команда: {word}")


def open_connection(port, baud):
    ser = serial.Serial(port, baud, timeout=2)
    time.sleep(2)  # Arduino перезагружается при открытии порта (DTR)
    ser.reset_input_buffer()
    line = ser.readline().decode(errors="replace").strip()
    if line != "READY":
        print(f"Предупреждение: не получили READY от платы (получено: {line!r})", file=sys.stderr)
    return ser


def send(ser, command):
    ser.write((command + "\n").encode())
    reply = ser.readline().decode(errors="replace").strip()
    return reply


def run_once(ser, cmd_args):
    command = normalize(cmd_args)
    reply = send(ser, command)
    print(reply if reply else "(нет ответа от платы)")


def run_interactive(ser):
    print("Интерактивный режим. Команды: right, left, stop, speed <ms>, exit")
    while True:
        try:
            line = input("motor> ").strip()
        except (EOFError, KeyboardInterrupt):
            print()
            break
        if not line:
            continue
        if line.lower() in ("exit", "quit"):
            break
        try:
            command = normalize(line.split())
        except ValueError as e:
            print(f"Ошибка: {e}")
            continue
        reply = send(ser, command)
        print(reply if reply else "(нет ответа от платы)")

    send(ser, "STOP")


def main():
    parser = argparse.ArgumentParser(description="Управление шаговым двигателем по Serial")
    parser.add_argument("--port", default=DEFAULT_PORT, help=f"Serial-порт (по умолчанию {DEFAULT_PORT})")
    parser.add_argument("--baud", type=int, default=DEFAULT_BAUD, help=f"Скорость (по умолчанию {DEFAULT_BAUD})")
    parser.add_argument("command", nargs="*", help="right | left | stop | speed <ms>")
    args = parser.parse_args()

    try:
        ser = open_connection(args.port, args.baud)
    except serial.SerialException as e:
        print(f"Не удалось открыть порт {args.port}: {e}", file=sys.stderr)
        sys.exit(1)

    try:
        if args.command:
            run_once(ser, args.command)
        else:
            run_interactive(ser)
    except ValueError as e:
        print(f"Ошибка: {e}", file=sys.stderr)
        sys.exit(1)
    finally:
        ser.close()


if __name__ == "__main__":
    main()
