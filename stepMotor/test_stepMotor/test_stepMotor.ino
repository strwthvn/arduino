// Тест шагового двигателя 28BYJ-48 через ULN2003A
// IN1..IN4 -> D8..D11 (см. stepMotor/doc/info.md)

const int IN1 = 8;
const int IN2 = 9;
const int IN3 = 10;
const int IN4 = 11;

// half-step последовательность, порядок фаз соответствует прямому
// подключению IN1-IN4 без перестановки пинов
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

const int STEP_DELAY_MS = 2;
const int STEPS_PER_TEST = 4096; // ~1 оборот выходного вала (28BYJ-48, half-step)

void writeStep(int stepIndex) {
  digitalWrite(IN1, SEQ[stepIndex][0]);
  digitalWrite(IN2, SEQ[stepIndex][1]);
  digitalWrite(IN3, SEQ[stepIndex][2]);
  digitalWrite(IN4, SEQ[stepIndex][3]);
}

void rotate(int steps, bool forward) {
  for (int i = 0; i < steps; i++) {
    int idx = forward ? (i % 8) : (7 - (i % 8));
    writeStep(idx);
    delay(STEP_DELAY_MS);
  }
}

void coilsOff() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

void setup() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  rotate(STEPS_PER_TEST, true);   // по часовой
  delay(500);
  rotate(STEPS_PER_TEST, false);  // против часовой

  coilsOff(); // снять питание с обмоток
}

void loop() {
  // тест разовый, ничего не делаем
}
