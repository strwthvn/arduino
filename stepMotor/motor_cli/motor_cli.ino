// Управление шаговым двигателем 28BYJ-48 (ULN2003A) по Serial-командам
// IN1..IN4 -> D8..D11 (см. stepMotor/doc/info.md)
//
// Команды (текстовые строки, завершённые \n), регистр не важен:
//   RIGHT       - начать вращение по часовой
//   LEFT        - начать вращение против часовой
//   STOP        - остановить, снять питание с обмоток
//   SPEED <ms>  - задержка между полушагами в мс (1..1000), меньше = быстрее

const int IN1 = 8;
const int IN2 = 9;
const int IN3 = 10;
const int IN4 = 11;

const int SEQ[8][4] = {
  {1, 0, 0, 0},
  {1, 1, 0, 0},
  {0, 1, 0, 0},
  {0, 1, 1, 0},
  {0, 0, 1, 0},
  {0, 0, 1, 1},
  {0, 0, 0, 1},
  {1, 0, 0, 1},
};

enum MotorState { IDLE, ROTATE_RIGHT, ROTATE_LEFT };

MotorState state = IDLE;
int stepIndex = 0;
unsigned long stepDelayMs = 3;
unsigned long lastStepAt = 0;

void writeStep(int idx) {
  digitalWrite(IN1, SEQ[idx][0]);
  digitalWrite(IN2, SEQ[idx][1]);
  digitalWrite(IN3, SEQ[idx][2]);
  digitalWrite(IN4, SEQ[idx][3]);
}

void coilsOff() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "RIGHT") {
    state = ROTATE_RIGHT;
    Serial.println("OK RIGHT");
  } else if (cmd == "LEFT") {
    state = ROTATE_LEFT;
    Serial.println("OK LEFT");
  } else if (cmd == "STOP") {
    state = IDLE;
    coilsOff();
    Serial.println("OK STOP");
  } else if (cmd.startsWith("SPEED ")) {
    long val = cmd.substring(6).toInt();
    if (val >= 1 && val <= 1000) {
      stepDelayMs = val;
      Serial.print("OK SPEED ");
      Serial.println(stepDelayMs);
    } else {
      Serial.println("ERR SPEED RANGE 1..1000");
    }
  } else if (cmd.length() > 0) {
    Serial.print("ERR UNKNOWN ");
    Serial.println(cmd);
  }
}

void setup() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  coilsOff();

  Serial.begin(9600);
  Serial.println("READY");
}

void loop() {
  if (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    handleCommand(cmd);
  }

  if (state != IDLE && millis() - lastStepAt >= stepDelayMs) {
    lastStepAt = millis();
    if (state == ROTATE_RIGHT) {
      stepIndex = (stepIndex + 1) % 8;
    } else {
      stepIndex = (stepIndex + 7) % 8;
    }
    writeStep(stepIndex);
  }
}
