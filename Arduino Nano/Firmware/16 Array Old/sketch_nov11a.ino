/*
C-BOT Mini OS
Author: Arin Kumar
*/

#ifndef cbi
#define cbi(sfr, bit) (_SFR_BYTE(sfr) &= ~_BV(bit))
#endif
#ifndef sbi
#define sbi(sfr, bit) (_SFR_BYTE(sfr) |= _BV(bit))
#endif

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

//------------------ OLED -------------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

//------------------ PINS -------------------
#define AIN1 12
#define BIN1 10
#define AIN2 11
#define BIN2 9
#define PWMA 5
#define PWMB 6
#define buzzer 4

#define s0 15
#define s1 16
#define s2 17
#define s3 8

#define BTN1 3
#define BTN2 7

//------------------ LFR VARIABLES -------------------
bool isBlackLine = 1;
unsigned int numSensors = 16;
int P, D, I, previousError, PIDvalue;
double error;
int lsp, rsp;
int lfSpeed = 255;
int currentSpeed = 30;
int activeSensors;
float Kp = 0.06;
float Kd = 1;
float Ki = 0;
int onLine = 1;

int sensorWeight[16] = { 7, 6, 5, 4, 3, 2, 1, 0, 0, -1, -2, -3, -4, -5, -6, -7 };
int minValues[16], maxValues[16], threshold[16], sensorValue[16], sensorArray[16];

//------------------ FUNCTION DECLARATIONS -------------------
void displayText(const char* text, int x, int y, int textSize, uint16_t color);
void playCBOTSound();
void showMenu();
void runLFR();
void runLMS();
// void displaySensors();
void calibrate();
void readLine();
void motor1run(int speed);
void motor2run(int speed);
int sensorRead(int sensor);
bool waitForBtnPress(int pin);
bool longPressDetected(int pin);

//------------------ SETUP -------------------
void setup() {
  sbi(ADCSRA, ADPS2);
  cbi(ADCSRA, ADPS1);
  cbi(ADCSRA, ADPS0);

  pinMode(BTN1, INPUT_PULLUP);
  pinMode(BTN2, INPUT_PULLUP);
  pinMode(buzzer, OUTPUT);
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);
  pinMode(PWMA, OUTPUT);
  pinMode(PWMB, OUTPUT);
  pinMode(s0, OUTPUT);
  pinMode(s1, OUTPUT);
  pinMode(s2, OUTPUT);
  pinMode(s3, OUTPUT);
  pinMode(13, OUTPUT);
  digitalWrite(13, HIGH);

  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();

  // --- Centered Splash Screen ---
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);

  // Compute centered position
  const char* title = "C-BOT";
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(title, 0, 0, &x1, &y1, &w, &h);

  // Center coordinates for 128×64 screen
  int16_t x = (SCREEN_WIDTH - w) / 2;
  int16_t y = (SCREEN_HEIGHT - h) / 2;

  display.setCursor(x, y);
  display.print(title);
  display.display();

  playCBOTSound();
  delay(750);

  // Go to main menu
  showMenu();
}

//------------------ LOOP -------------------
void loop() {
  // Menu control handled inside showMenu()
}

//------------------ MENU LOGIC -------------------
void showMenu() {
  int selected = 0;
  const char* options[2] = { "Line Follower", "Line Maze Solver" };

  while (true) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.println("C-BOT (C) A.W.J. V1.0");

    for (int i = 0; i < 2; i++) {
      display.setCursor(10, 20 + i * 12);
      if (i == selected) display.print("> ");
      else display.print("  ");
      display.println(options[i]);
    }
    display.display();

    // BTN1 cycles options
    if (!digitalRead(BTN1)) {
      beep();
      selected = (selected + 1) % 2;
      delay(250);
    }

    // BTN2 selects
    if (!digitalRead(BTN2)) {
      beep();
      if (selected == 0) runLFR();
      else runLMS();
    }
  }
}


//------------------ LFR LOGIC -------------------
void runLFR() {
  displayText("Press BTN1 to Calibrate", 0, 0, 1, SSD1306_WHITE);
  while (digitalRead(BTN1)) {}
  displayText("Calibrating...", 0, 0, 1, SSD1306_WHITE);
  beep();
  delay(2000);
  calibrate();

  displayText("Press BTN2 to Start", 0, 0, 1, SSD1306_WHITE);
  while (digitalRead(BTN2))
    ;  // Wait for press
  beep();

  displayText("Running LFR...", 0, 0, 1, SSD1306_WHITE);
  delay(2000);

  double startTime = millis();
  double lastUpdate = 0;

  currentSpeed = 30;
  previousError = 0;
  I = 0;

  while (true) {
    digitalWrite(s0, 0);
    digitalWrite(s1, 0);
    digitalWrite(s2, 0);
    digitalWrite(s3, 0);
    readLine();

    if (currentSpeed < lfSpeed) currentSpeed++;
    if (onLine == 1) linefollow();
    else {
      if (error > 1000) {
        motor1run(-100);
        motor2run(255);
      } else if (error < -1000) {
        motor1run(255);
        motor2run(-100);
      }
    }

    // If any button pressed -> stop
    if (!digitalRead(BTN1) || !digitalRead(BTN2)) {
      motor1run(0);
      motor2run(0);
      beep();
      displayText("Stopped. Returning...", 0, 0, 1, SSD1306_WHITE);
      delay(1000);
      showMenu();
      return;
    }

    // Top half = sensors, bottom = timer (updated every 150ms)
    if (millis() - lastUpdate >= 100) {
      showSensorsAndTime(startTime);

      lastUpdate = millis();
    }
  }
}

void showSensorsAndTime(double startTime) {
  display.clearDisplay();
  // Sensor bars (top half)
  int barWidth = 128 / 16;
  for (int i = 0; i < 16; i++) {
    int x = i * barWidth;
    if (sensorArray[i])
      display.fillRect(x, 0, barWidth - 1, 32, SSD1306_WHITE);
    else
      display.drawRect(x, 0, barWidth - 1, 32, SSD1306_WHITE);
  }

  // Timer (bottom half)
  double elapsed = (millis() - startTime) / 1000;
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 50);
  display.print("Time: ");
  display.print(elapsed);
  display.print("s");
  display.display();
}

//------------------ LMS LOGIC (placeholder) -------------------
void runLMS() {
  displayText("LMS Mode (TODO)", 0, 0, 1, SSD1306_WHITE);
  delay(2000);
  showMenu();
}

//------------------ DISPLAY & BUZZER -------------------
void displayText(const char* text, int x, int y, int textSize, uint16_t color) {
  display.clearDisplay();
  display.setTextSize(textSize);
  display.setTextColor(color);
  display.setCursor(x, y);
  display.println(text);
  display.display();
}

void playCBOTSound() {
  int melody[] = { 330, 330, 392, 330, 440, 392, 330, 262, 294, 330 };
  int noteDurations[] = { 200, 200, 200, 200, 300, 300, 200, 200, 200, 400 };
  for (int i = 0; i < 10; i++) {
    tone(buzzer, melody[i], noteDurations[i]);
    delay(noteDurations[i] * 1.1);
  }
  noTone(buzzer);
}

void beep() {
  tone(buzzer, 1000, 50);
  delay(60);
  noTone(buzzer);
}

//------------------ SENSOR & MOTOR -------------------
void calibrate() {
  for (int i = 0; i < 16; i++) {
    minValues[i] = sensorRead(i);
    maxValues[i] = sensorRead(i);
  }
  for (int i = 0; i < 3000; i++) {
    motor1run(70);
    motor2run(-70);
    for (int j = 0; j < 16; j++) {
      int val = sensorRead(j);
      if (val < minValues[j]) minValues[j] = val;
      if (val > maxValues[j]) maxValues[j] = val;
    }
  }
  motor1run(0);
  motor2run(0);
}

void readLine() {
  onLine = 0;
  for (int i = 0; i < 16; i++) {
    sensorValue[i] = map(sensorRead(i), minValues[i], maxValues[i], 0, 1000);
    sensorValue[i] = constrain(sensorValue[i], 0, 1000);
    sensorArray[i] = sensorValue[i] > 500;
    if (sensorArray[i]) onLine = 1;
  }
  // if (millis() - lastDisplayUpdate >= displayInterval) {
  //   displaySensors();
  //   lastDisplayUpdate = millis();
  // }
}

void motor1run(int s) {
  s = constrain(s, -255, 255);
  if (s > 0) {
    digitalWrite(AIN1, 1);
    digitalWrite(AIN2, 0);
    analogWrite(PWMA, s);
  } else if (s < 0) {
    digitalWrite(AIN1, 0);
    digitalWrite(AIN2, 1);
    analogWrite(PWMA, -s);
  } else {
    digitalWrite(AIN1, 1);
    digitalWrite(AIN2, 1);
    analogWrite(PWMA, 0);
  }
}

void motor2run(int s) {
  s = constrain(s, -255, 255);
  if (s > 0) {
    digitalWrite(BIN1, 1);
    digitalWrite(BIN2, 0);
    analogWrite(PWMB, s);
  } else if (s < 0) {
    digitalWrite(BIN1, 0);
    digitalWrite(BIN2, 1);
    analogWrite(PWMB, -s);
  } else {
    digitalWrite(BIN1, 1);
    digitalWrite(BIN2, 1);
    analogWrite(PWMB, 0);
  }
}

int sensorRead(int sensor) {
  digitalWrite(s0, sensor & 0x01);
  digitalWrite(s1, sensor & 0x02);
  digitalWrite(s2, sensor & 0x04);
  digitalWrite(s3, sensor & 0x08);
  return analogRead(0);
}

// Button click feedback


void linefollow() {
  error = 0;
  activeSensors = 0;

  for (int i = 0; i < 16; i++) {
    if (sensorArray[i]) {
      error += sensorWeight[i] * sensorArray[i] * sensorValue[i];
    }
    activeSensors += sensorArray[i];
  }
  error = error / activeSensors;

  P = error;
  I = I + error;
  D = error - previousError;

  PIDvalue = (Kp * P) + (Ki * I) + (Kd * D);
  previousError = error;

  lsp = currentSpeed - PIDvalue;
  rsp = currentSpeed + PIDvalue;


  if (lsp > 255) {
    lsp = 255;
  }
  if (lsp < -100) {
    lsp = -100;
  }
  if (rsp > 255) {
    rsp = 255;
  }
  if (rsp < -100) {
    rsp = -100;
  }
  motor1run(lsp);
  motor2run(rsp);
}
