#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <EEPROM.h>

const int MOTOR_IN1   = 7;
const int MOTOR_IN2   = 8;
const int MOTOR_ENA   = 3;
const int IR_PIN      = 13;
const int S0          = 4;
const int S1          = 5;
const int S2          = 10;
const int S3          = 11;
const int COLOR_OUT   = 2;
const int SERVO_PIN   = 6;

const int MOTOR_SPEED       = 60;
const int ANGLE_RED         = 45;
const int ANGLE_GREEN       = 90;
const int ANGLE_BLUE        = 135;
const int ANGLE_NEUTRAL     = 0;
const int READ_SAMPLES      = 5;
const int DIVERT_TIME_MS    = 800;
const unsigned long IR_DEBOUNCE_MS = 500;

const int EEPROM_ADDR = 0;

struct SavedCounters {
  int red;
  int green;
  int blue;
  int unknown;
  uint16_t checksum;
};

enum State { WAIT, DETECT, IDENTIFY, DIRECT, UPDATE };
State currentState = WAIT;

enum Color { RED, GREEN, BLUE, UNKNOWN };
Color detectedColor = UNKNOWN;

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo servo;

int countRed     = 0;
int countGreen   = 0;
int countBlue    = 0;
int countUnknown = 0;

long freqRed, freqGreen, freqBlue;

unsigned long stateEntryTime = 0;
unsigned long lastIRTime     = 0;

bool stateInit = false;

void motorOn();
void motorOff();
long readColorFreq(int s2val, int s3val);
void readColor();
Color decodeColor();
void moveServo(Color c);
void updateLCD();
void changeState(State next);
void saveToEEPROM();
void loadFromEEPROM();

uint16_t calcChecksum(int r, int g, int b, int u) {
  return (uint16_t)(r + g + b + u + 42);
}

void saveToEEPROM() {
  SavedCounters data;
  data.red      = countRed;
  data.green    = countGreen;
  data.blue     = countBlue;
  data.unknown  = countUnknown;
  data.checksum = calcChecksum(countRed, countGreen, countBlue, countUnknown);
  EEPROM.put(EEPROM_ADDR, data);
}

void loadFromEEPROM() {
  SavedCounters data;
  EEPROM.get(EEPROM_ADDR, data);

  uint16_t expected = calcChecksum(data.red, data.green, data.blue, data.unknown);
  bool valid = (data.checksum == expected)
            && (data.red     >= 0) && (data.red     < 30000)
            && (data.green   >= 0) && (data.green   < 30000)
            && (data.blue    >= 0) && (data.blue    < 30000)
            && (data.unknown >= 0) && (data.unknown < 30000);

  if (valid) {
    countRed     = data.red;
    countGreen   = data.green;
    countBlue    = data.blue;
    countUnknown = data.unknown;
  } else {
    countRed = countGreen = countBlue = countUnknown = 0;
    saveToEEPROM();
  }
}

void setup() {
  Serial.begin(9600);

  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);
  pinMode(IR_PIN, INPUT);
  pinMode(S0, OUTPUT); pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT); pinMode(S3, OUTPUT);
  pinMode(COLOR_OUT, INPUT);

  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW);

  servo.attach(SERVO_PIN);
  servo.write(ANGLE_NEUTRAL);

  lcd.init();
  lcd.backlight();
  lcd.clear();
  lcd.print("  Sorting Conveyor   ");

  loadFromEEPROM();

  delay(1200);
  updateLCD();
  motorOn();
}

void loop() {
  switch (currentState) {

    case WAIT:
      if (digitalRead(IR_PIN) == LOW && millis() - lastIRTime > IR_DEBOUNCE_MS) {
        lastIRTime = millis();
        changeState(DETECT);
      }
      break;

    case DETECT:
      if (!stateInit) {
        motorOff();
        stateInit = true;
      }
      if (millis() - stateEntryTime >= 200) changeState(IDENTIFY);
      break;

    case IDENTIFY:
      readColor();
      detectedColor = decodeColor();
      Serial.print("R:"); Serial.print(freqRed);
      Serial.print(" G:"); Serial.print(freqGreen);
      Serial.print(" B:"); Serial.println(freqBlue);
      changeState(DIRECT);
      break;

    case DIRECT:
      if (!stateInit) {
        moveServo(detectedColor);
        delay(80);
        motorOn();
        stateInit = true;
      }
      if (millis() - stateEntryTime >= DIVERT_TIME_MS) {
        servo.write(ANGLE_NEUTRAL);
        delay(300);
        changeState(UPDATE);
      }
      break;

    case UPDATE:
      switch (detectedColor) {
        case RED:     countRed++;     break;
        case GREEN:   countGreen++;   break;
        case BLUE:    countBlue++;    break;
        case UNKNOWN: countUnknown++; break;
      }
      saveToEEPROM();
      updateLCD();
      motorOn();
      changeState(WAIT);
      break;
  }
}

void motorOn() {
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, MOTOR_SPEED);
}

void motorOff() {
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, 0);
}

long readColorFreq(int s2val, int s3val) {
  digitalWrite(S2, s2val);
  digitalWrite(S3, s3val);
  delay(20);
  long sum = 0;
  for (int i = 0; i < READ_SAMPLES; i++) {
    sum += pulseIn(COLOR_OUT, LOW, 10000UL);
    delay(5);
  }
  return sum / READ_SAMPLES;
}

void readColor() {
  freqRed   = readColorFreq(LOW,  LOW);
  freqGreen = readColorFreq(HIGH, HIGH);
  freqBlue  = readColorFreq(LOW,  HIGH);
}

Color decodeColor() {
  if (freqRed == 0 && freqGreen == 0 && freqBlue == 0) return UNKNOWN;
  const float T = 0.80;
  if (freqRed   < freqGreen * T && freqRed   < freqBlue  * T) return RED;
  if (freqGreen < freqRed   * T && freqGreen < freqBlue  * T) return GREEN;
  if (freqBlue  < freqRed   * T && freqBlue  < freqGreen * T) return BLUE;
  return UNKNOWN;
}

void moveServo(Color c) {
  int angle = ANGLE_NEUTRAL;
  if (c == RED)   angle = ANGLE_RED;
  if (c == GREEN) angle = ANGLE_GREEN;
  if (c == BLUE)  angle = ANGLE_BLUE;
  servo.write(angle);
  Serial.print("Servo -> "); Serial.print(angle); Serial.println(" deg");
}

void updateLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("R:"); lcd.print(countRed);
  lcd.print(" G:"); lcd.print(countGreen);
  lcd.print(" B:"); lcd.print(countBlue);
  lcd.setCursor(0, 1);
  switch (detectedColor) {
    case RED:     lcd.print("Last: RED       "); break;
    case GREEN:   lcd.print("Last: GREEN     "); break;
    case BLUE:    lcd.print("Last: BLUE      "); break;
    case UNKNOWN: lcd.print("Last: ???       "); break;
  }
}

void changeState(State next) {
  const char* names[] = { "WAIT", "DETECT", "IDENTIFY", "DIRECT", "UPDATE" };
  Serial.print(names[currentState]);
  Serial.print(" -> ");
  Serial.println(names[next]);
  currentState   = next;
  stateEntryTime = millis();
  stateInit      = false;
}