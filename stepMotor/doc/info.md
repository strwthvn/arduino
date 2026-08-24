
**Состав схемы**

- Униполярный шаговый двигатель 24BYJ48, 12V DC
- ULN2003A
- Arduino NANO



**Подключение ULN2003A (DIP-16) — Arduino Nano — 24BYJ48:**

```
ULN2003A pinout (DIP16, вид сверху):
        ┌──U──┐
  IN1 1 │      │ 16 OUT1
  IN2 2 │      │ 15 OUT2
  IN3 3 │      │ 14 OUT3
  IN4 4 │      │ 13 OUT4
  IN5 5 │      │ 12 OUT5
  IN6 6 │      │ 11 OUT6
  IN7 7 │      │ 10 OUT7
  GND 8 │      │  9 COM
        └──────┘
```

**Схема соединений:**

| ULN2003A | Куда |
|---|---|
| IN1 | Arduino D8 |
| IN2 | Arduino D9 |
| IN3 | Arduino D10 |
| IN4 | Arduino D11 |
| OUT1 | Оранжевый (фаза A) |
| OUT2 | Жёлтый (фаза B) |
| OUT3 | Розовый (фаза C) |
| OUT4 | Синий (фаза D) |
| COM (pin 9) | +12V (внешний источник) |
| GND (pin 8) | GND внешнего 12V и GND Arduino (общая земля!) |
| Красный провод мотора | +12V (тот же источник, что и COM) |


