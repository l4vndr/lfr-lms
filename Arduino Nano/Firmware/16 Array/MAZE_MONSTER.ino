/*
 * ============================================================
 * PROJECT: P-Bot - 16 CHANNEL MAZE SOLVER
 * BOARD: Arduino Nano (ATmega328P)
 * MOTOR DRIVER: TB6612FNG
 * SENSOR: 16-channel analog IR array using 16:1 MUX
 *
 * ALGORITHM:
 *   1. Left-first exploration
 *   2. Record junction decisions
 *   3. Detect final platform
 *   4. Simplify route
 *   5. Wait for manual repositioning
 *   6. Replay optimized route
 *
 * NO OLED
 * NO ENCODERS
 * NO MAZE GRAPH
 *
 * ============================================================
 */

// ============================================================
// 0. INCLUDES, AVR MACROS AND ENUMS
// ============================================================

#include <Arduino.h>
#include <avr/io.h>

#ifndef cbi
#define cbi(sfr, bit) (_SFR_BYTE(sfr) &= ~_BV(bit))
#endif

#ifndef sbi
#define sbi(sfr, bit) (_SFR_BYTE(sfr) |= _BV(bit))
#endif

enum DetectedCase {
  CASE_STRAIGHT,
  CASE_LEFT_TURN,
  CASE_RIGHT_TURN,
  CASE_T_JUNCTION,
  CASE_CROSS_JUNCTION,
  CASE_DEAD_END
};

enum RobotMode {
  MODE_EXPLORE,
  MODE_WAIT_TO_SOLVE,
  MODE_SOLVE,
  MODE_FINISHED,
  MODE_ERROR
};

// ============================================================
// 1. PIN CONFIGURATION
// ============================================================

// TB6612FNG - Left Motor
#define AIN1 10
#define AIN2 8
#define PWMA 6

// TB6612FNG - Right Motor
#define BIN1 11
#define BIN2 12
#define PWMB 9

#define STBY A3

// Multiplexer
#define s0 4
#define s1 5
#define s2 2
#define s3 3

#define SENSOR_PIN A2

// Buttons
#define CAL_BUTTON A0
#define START_BUTTON A1

// Status LED
#define STATUS_LED 13

// ============================================================
// 2. SENSOR CONFIGURATION
// ============================================================

const byte NUM_SENSORS = 16;

// Preserve the polarity from the supplied working code.
bool isBlackLine = 0;

int minValues[NUM_SENSORS];
int maxValues[NUM_SENSORS];
int threshold[NUM_SENSORS];

int sensorValue[NUM_SENSORS];
bool sensorArray[NUM_SENSORS];

int sensorWeight[NUM_SENSORS] = {7, 6,  5,  4,  3,  2,  1,  0,
                                 0, -1, -2, -3, -4, -5, -6, -7};

int activeSensors = 0;
int onLine = 0;

float error = 0;

// ============================================================
// 3. PID CONFIGURATION
// ============================================================

float Kp = 0.06;
float Ki = 0.0;
float Kd = 1.0;

float P = 0;
float I = 0;
float D = 0;

float previousError = 0;
float PIDvalue = 0;

int currentSpeed = 30;
int lfSpeed = 120;

int leftSpeed = 0;
int rightSpeed = 0;

// ============================================================
// 4. MOVEMENT CONFIGURATION
// ============================================================

#define TURN_SPEED 100
#define INCH_SPEED 80

#define TURN_TIMEOUT_MS 3000
#define BLIND_SPIN_MS 120

#define JUNCTION_COOLDOWN_MS 300
#define DEAD_END_CONFIRM_MS 120

// ============================================================
// 5. SENSOR GROUP CONFIGURATION
// ============================================================

// Sensor indices:
// 0-3   : Left
// 4-11  : Center / Straight
// 12-15 : Right

#define CENTER_LEFT 7
#define CENTER_RIGHT 8

#define LEFT_START 0
#define LEFT_END 3

#define RIGHT_START 12
#define RIGHT_END 15

#define STRAIGHT_START 4
#define STRAIGHT_END 11

// ============================================================
// 6. FINAL PLATFORM DETECTION
// ============================================================

// Forward probe duration.
// Tune according to actual robot speed and platform size.

#define END_PROBE_MS 80

// Maximum average normalized sensor change.
// Lower value = stricter stability requirement.

#define END_AVG_DIFF 70

// Maximum permitted binary sensor changes.

#define END_MAX_MASK_CHANGES 2

// A broad surface should activate at least this many sensors.

#define END_MIN_ACTIVE_SENSORS 10

// ============================================================
// 7. MAZE STORAGE
// ============================================================

#define MAX_PATH_LENGTH 120

// Exploration route
char exploredPath[MAX_PATH_LENGTH];
byte exploredLength = 0;

// Optimized route
char shortestPath[MAX_PATH_LENGTH];
byte shortestLength = 0;

// Current solve position
byte solveIndex = 0;

// ============================================================
// 8. ROBOT STATE
// ============================================================

RobotMode robotMode = MODE_EXPLORE;

unsigned long lastJunctionTime = 0;
unsigned long lineLostTime = 0;

bool junctionLatched = false;

// ============================================================
// 9. FUNCTION PROTOTYPES
// ============================================================

int sensorRead(int sensor);

void readLine();

void motor1run(int speed);
void motor2run(int speed);

void drive(int left, int right);
void stopMotors();

void rotateLeft();
void rotateRight();

int countActive(byte start, byte end);

bool centerOnBlack();
bool leftBranchDetected();
bool rightBranchDetected();
bool straightDetected();

DetectedCase detectCurrentCase();
bool isJunction(DetectedCase c);

void resetPID();
void linefollow();

bool turnUntilCenterOnBlack(bool turnLeft);
bool executeTurn(char token);

bool probeFinalPlatform(bool &leftSeen, bool &rightSeen, bool &straightSeen);

bool recordMove(char token);
void simplifyPath();

void handleExplorationNode(DetectedCase c);
void handleSolveNode(DetectedCase c);

void finishExploration();
void finishSolve();

void executeRobot();

void setSolverError(const __FlashStringHelper *message);

// ============================================================
// 10. MOTOR CONTROL
// ============================================================

// Positive speed = forward.
// Direction conventions retained from working code.

void motor1run(int speed) {

  speed = constrain(speed, -255, 255);

  if (speed > 0) {

    digitalWrite(AIN1, LOW);
    digitalWrite(AIN2, HIGH);

    analogWrite(PWMA, speed);
  }

  else if (speed < 0) {

    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, LOW);

    analogWrite(PWMA, -speed);
  }

  else {

    digitalWrite(AIN1, HIGH);
    digitalWrite(AIN2, HIGH);

    analogWrite(PWMA, 255);
  }
}

void motor2run(int speed) {

  speed = constrain(speed, -255, 255);

  if (speed > 0) {

    digitalWrite(BIN1, LOW);
    digitalWrite(BIN2, HIGH);

    analogWrite(PWMB, speed);
  }

  else if (speed < 0) {

    digitalWrite(BIN1, HIGH);
    digitalWrite(BIN2, LOW);

    analogWrite(PWMB, -speed);
  }

  else {

    digitalWrite(BIN1, HIGH);
    digitalWrite(BIN2, HIGH);

    analogWrite(PWMB, 255);
  }
}

void drive(int left, int right) {

  motor1run(left);
  motor2run(right);
}

void stopMotors() { drive(0, 0); }

void rotateLeft() { drive(-TURN_SPEED, TURN_SPEED); }

void rotateRight() { drive(TURN_SPEED, -TURN_SPEED); }

// ============================================================
// 11. SENSOR READING
// ============================================================

int sensorRead(int sensor) {

  digitalWrite(s0, sensor & 0x01);
  digitalWrite(s1, sensor & 0x02);
  digitalWrite(s2, sensor & 0x04);
  digitalWrite(s3, sensor & 0x08);

  delayMicroseconds(5);

  return analogRead(SENSOR_PIN);
}

void readLine() {

  onLine = 0;

  for (byte i = 0; i < NUM_SENSORS; i++) {

    if (maxValues[i] <= minValues[i]) {

      sensorValue[i] = 0;
      sensorArray[i] = false;

      continue;
    }

    if (isBlackLine) {

      sensorValue[i] = map(sensorRead(i), minValues[i], maxValues[i], 0, 1000);
    }

    else {

      sensorValue[i] = map(sensorRead(i), minValues[i], maxValues[i], 1000, 0);
    }

    sensorValue[i] = constrain(sensorValue[i], 0, 1000);

    sensorArray[i] = sensorValue[i] > 500;

    if (sensorArray[i]) {
      onLine = 1;
    }
  }
}

// ============================================================
// 12. SENSOR GROUP DETECTION
// ============================================================

int countActive(byte start, byte end) {

  int count = 0;

  for (byte i = start; i <= end; i++) {

    if (sensorArray[i]) {
      count++;
    }
  }

  return count;
}

bool centerOnBlack() {

  return (sensorArray[CENTER_LEFT] || sensorArray[CENTER_RIGHT]);
}

bool leftBranchDetected() { return countActive(LEFT_START, LEFT_END) >= 2; }

bool rightBranchDetected() { return countActive(RIGHT_START, RIGHT_END) >= 2; }

bool straightDetected() {

  return countActive(STRAIGHT_START, STRAIGHT_END) >= 1;
}

bool wideSurfaceDetected() {

  return countActive(0, 15) >= END_MIN_ACTIVE_SENSORS;
}

// ============================================================
// 13. JUNCTION CLASSIFICATION
// ============================================================

DetectedCase detectCurrentCase() {

  readLine();

  bool left = leftBranchDetected();
  bool right = rightBranchDetected();
  bool straight = straightDetected();

  if (!onLine) {
    return CASE_DEAD_END;
  }

  if (left && right) {
    return CASE_CROSS_JUNCTION;
  }

  if (left && straight) {
    return CASE_T_JUNCTION;
  }

  if (right && straight) {
    return CASE_T_JUNCTION;
  }

  if (left) {
    return CASE_LEFT_TURN;
  }

  if (right) {
    return CASE_RIGHT_TURN;
  }

  return CASE_STRAIGHT;
}

bool isJunction(DetectedCase c) {

  return (c == CASE_LEFT_TURN || c == CASE_RIGHT_TURN || c == CASE_T_JUNCTION ||
          c == CASE_CROSS_JUNCTION);
}

// ============================================================
// 14. PID LINE FOLLOWING
// ============================================================

void resetPID() {

  P = 0;
  I = 0;
  D = 0;

  previousError = 0;
}

void linefollow() {

  error = 0;
  activeSensors = 0;

  for (byte i = 0; i < NUM_SENSORS; i++) {

    if (sensorArray[i]) {

      error += (sensorWeight[i] * sensorValue[i]);

      activeSensors++;
    }
  }

  if (activeSensors == 0) {
    return;
  }

  error /= activeSensors;

  P = error;
  I += error;
  D = error - previousError;

  PIDvalue = (Kp * P + Ki * I + Kd * D);

  previousError = error;

  leftSpeed = currentSpeed - PIDvalue;
  rightSpeed = currentSpeed + PIDvalue;

  leftSpeed = constrain(leftSpeed, -100, 255);
  rightSpeed = constrain(rightSpeed, -100, 255);

  drive(leftSpeed, rightSpeed);
}

// ============================================================
// 15. TURN CONTROL
// ============================================================

// Turn until the center sensors lose the old line and
// reacquire the new line.

bool turnUntilCenterOnBlack(bool turnLeft) {

  unsigned long startTime = millis();

  bool centerLeftLine = false;

  if (turnLeft) {
    rotateLeft();
  }

  else {
    rotateRight();
  }

  delay(BLIND_SPIN_MS);

  while (millis() - startTime < TURN_TIMEOUT_MS) {

    readLine();

    bool center = centerOnBlack();

    if (!center) {
      centerLeftLine = true;
    }

    if (centerLeftLine && center) {

      stopMotors();

      delay(50);

      resetPID();

      return true;
    }

    if (turnLeft) {
      rotateLeft();
    }

    else {
      rotateRight();
    }
  }

  stopMotors();

  Serial.println(F("TURN TIMEOUT"));

  return false;
}

// ============================================================
// 16. ROUTE TOKEN EXECUTION
// ============================================================

// L = Left
// S = Straight
// R = Right
// B = U-turn

bool executeTurn(char token) {

  Serial.print(F("EXECUTING: "));
  Serial.println(token);

  switch (token) {

  case 'L':

    return turnUntilCenterOnBlack(true);

  case 'R':
  case 'B':

    return turnUntilCenterOnBlack(false);

  case 'S':

    resetPID();

    return true;
  }

  return false;
}

// ============================================================
// 17. FINAL PLATFORM DETECTION
// ============================================================

uint16_t getSensorMask() {

  uint16_t mask = 0;

  for (byte i = 0; i < NUM_SENSORS; i++) {

    if (sensorArray[i]) {

      mask |= ((uint16_t)1 << i);
    }
  }

  return mask;
}

byte countMaskChanges(uint16_t a, uint16_t b) {

  uint16_t difference = a ^ b;

  byte count = 0;

  for (byte i = 0; i < NUM_SENSORS; i++) {

    if (difference & ((uint16_t)1 << i)) {
      count++;
    }
  }

  return count;
}

// Returns true when a stable, broad line-colored platform
// is detected after a controlled forward probe.

bool probeFinalPlatform(bool &leftSeen, bool &rightSeen, bool &straightSeen) {

  int before[NUM_SENSORS];

  readLine();

  uint16_t beforeMask = getSensorMask();

  leftSeen |= leftBranchDetected();
  rightSeen |= rightBranchDetected();
  straightSeen |= straightDetected();

  for (byte i = 0; i < NUM_SENSORS; i++) {

    before[i] = sensorValue[i];
  }

  // ----------------------------------------------------------
  // Move forward while sampling branch availability.
  // ----------------------------------------------------------

  unsigned long start = millis();

  drive(INCH_SPEED, INCH_SPEED);

  while (millis() - start < END_PROBE_MS) {

    readLine();

    if (leftBranchDetected()) {
      leftSeen = true;
    }

    if (rightBranchDetected()) {
      rightSeen = true;
    }

    if (straightDetected()) {
      straightSeen = true;
    }
  }

  stopMotors();

  delay(20);

  readLine();

  uint16_t afterMask = getSensorMask();

  long totalDifference = 0;

  for (byte i = 0; i < NUM_SENSORS; i++) {

    totalDifference += abs(sensorValue[i] - before[i]);
  }

  int averageDifference = totalDifference / NUM_SENSORS;

  byte maskChanges = countMaskChanges(beforeMask, afterMask);

  bool broadSurface = wideSurfaceDetected();

  Serial.print(F("END DIFF: "));
  Serial.print(averageDifference);

  Serial.print(F(" MASK CHANGE: "));
  Serial.print(maskChanges);

  Serial.print(F(" BROAD: "));
  Serial.println(broadSurface);

  bool stablePattern = (averageDifference <= END_AVG_DIFF &&
                        maskChanges <= END_MAX_MASK_CHANGES);

  return stablePattern && broadSurface;
}

// ============================================================
// 18. ROUTE RECORDING
// ============================================================

bool recordMove(char token) {

  if (exploredLength >= MAX_PATH_LENGTH) {

    setSolverError(F("PATH MEMORY FULL"));

    return false;
  }

  exploredPath[exploredLength++] = token;

  Serial.print(F("RECORDED: "));
  Serial.println(token);

  return true;
}

// ============================================================
// 19. ROUTE SIMPLIFICATION
// ============================================================

// Convert relative turns into angles.
//
// L = +90
// S =   0
// R = -90
// B = 180

int tokenAngle(char token) {

  switch (token) {

  case 'L':
    return 90;
  case 'R':
    return -90;
  case 'S':
    return 0;
  case 'B':
    return 180;
  }

  return 0;
}

char angleToken(int angle) {

  while (angle > 180) {
    angle -= 360;
  }

  while (angle < -180) {
    angle += 360;
  }

  if (angle == 90)
    return 'L';
  if (angle == -90)
    return 'R';
  if (angle == 0)
    return 'S';

  return 'B';
}

// Reduce X-B-Y into one equivalent turn.
//
// Examples:
// L-B-L = S
// L-B-S = R
// R-B-L = B
//
// Repeat until no more reductions are possible.

void simplifyPath() {

  shortestLength = 0;

  for (byte i = 0; i < exploredLength; i++) {

    shortestPath[shortestLength++] = exploredPath[i];

    while (shortestLength >= 3 && shortestPath[shortestLength - 2] == 'B') {

      int a = tokenAngle(shortestPath[shortestLength - 3]);

      int b = 180;

      int c = tokenAngle(shortestPath[shortestLength - 1]);

      char replacement = angleToken(a + b + c);

      shortestPath[shortestLength - 3] = replacement;

      shortestLength -= 2;

      Serial.print(F("REDUCED: "));
      Serial.println(replacement);
    }
  }

  Serial.println(F("\n=============================="));
  Serial.println(F("OPTIMIZED ROUTE"));
  Serial.println(F("=============================="));

  for (byte i = 0; i < shortestLength; i++) {

    Serial.print(shortestPath[i]);
    Serial.print(' ');
  }

  Serial.println();

  Serial.print(F("TOTAL DECISIONS: "));
  Serial.println(shortestLength);
}

// ============================================================
// 20. PRINT ORIGINAL ROUTE
// ============================================================

void printExplorationPath() {

  Serial.println(F("\nEXPLORATION ROUTE"));

  for (byte i = 0; i < exploredLength; i++) {

    Serial.print(exploredPath[i]);
    Serial.print(' ');
  }

  Serial.println();

  Serial.print(F("TOTAL DECISIONS: "));
  Serial.println(exploredLength);
}

// ============================================================
// 21. EXPLORATION COMPLETE
// ============================================================

void finishExploration() {

  stopMotors();

  robotMode = MODE_WAIT_TO_SOLVE;

  digitalWrite(STATUS_LED, HIGH);

  Serial.println(F("\n================================"));
  Serial.println(F("       EXPLORATION COMPLETE"));
  Serial.println(F("================================"));

  printExplorationPath();

  simplifyPath();

  Serial.println(F("\nPLACE BOT AT ORIGINAL START"));
  Serial.println(F("KEEP SAME ORIENTATION"));
  Serial.println(F("PRESS A1 TO SOLVE"));

  // Three flashes indicate ready for repositioning.
  for (byte i = 0; i < 3; i++) {

    digitalWrite(STATUS_LED, HIGH);
    delay(250);

    digitalWrite(STATUS_LED, LOW);
    delay(250);
  }

  // Permanent ON means waiting for repositioning.
  digitalWrite(STATUS_LED, HIGH);
}

// ============================================================
// 22. EXPLORATION NODE HANDLER
// ============================================================

void handleExplorationNode(DetectedCase c) {

  stopMotors();

  digitalWrite(STATUS_LED, HIGH);

  char action = 'S';

  // ----------------------------------------------------------
  // DEAD END
  // ----------------------------------------------------------

  if (c == CASE_DEAD_END) {

    Serial.println(F("DEAD END"));

    action = 'B';
  }

  // ----------------------------------------------------------
  // JUNCTION OR BROAD PLATFORM
  // ----------------------------------------------------------

  else {

    bool leftAvailable = leftBranchDetected();

    bool rightAvailable = rightBranchDetected();

    bool straightAvailable = straightDetected();

    // --------------------------------------------------------
    // END PLATFORM PROBE
    // --------------------------------------------------------

    bool endpoint =
        probeFinalPlatform(leftAvailable, rightAvailable, straightAvailable);

    if (endpoint) {

      finishExploration();

      return;
    }

    // --------------------------------------------------------
    // LEFT-FIRST PRIORITY
    // --------------------------------------------------------

    if (leftAvailable) {

      action = 'L';
    }

    else if (straightAvailable) {

      action = 'S';
    }

    else if (rightAvailable) {

      action = 'R';
    }

    else {

      action = 'B';
    }
  }

  // ----------------------------------------------------------
  // RECORD DECISION
  // ----------------------------------------------------------

  if (!recordMove(action)) {
    return;
  }

  // ----------------------------------------------------------
  // EXECUTE DECISION
  // ----------------------------------------------------------

  if (!executeTurn(action)) {

    setSolverError(F("EXPLORATION TURN FAILED"));

    return;
  }

  lastJunctionTime = millis();

  lineLostTime = 0;

  junctionLatched = true;

  digitalWrite(STATUS_LED, LOW);

  Serial.println(F("EXPLORATION STEP COMPLETE"));
}

// ============================================================
// 23. SOLVE NODE HANDLER
// ============================================================

void handleSolveNode(DetectedCase c) {

  stopMotors();

  // ----------------------------------------------------------
  // DEAD END
  // ----------------------------------------------------------

  if (c == CASE_DEAD_END) {

    if (solveIndex < shortestLength && shortestPath[solveIndex] == 'B') {

      char action = shortestPath[solveIndex++];

      Serial.println(F("SOLVE: U-TURN"));

      if (!executeTurn(action)) {

        setSolverError(F("SOLVE TURN FAILED"));

        return;
      }

      lastJunctionTime = millis();

      junctionLatched = true;

      return;
    }

    setSolverError(F("UNEXPECTED DEAD END"));

    return;
  }

  // ----------------------------------------------------------
  // END PLATFORM CHECK
  // ----------------------------------------------------------

  bool leftSeen = leftBranchDetected();

  bool rightSeen = rightBranchDetected();

  bool straightSeen = straightDetected();

  bool endpoint = probeFinalPlatform(leftSeen, rightSeen, straightSeen);

  if (endpoint) {

    finishSolve();

    return;
  }

  // ----------------------------------------------------------
  // NEXT INSTRUCTION
  // ----------------------------------------------------------

  if (solveIndex >= shortestLength) {

    setSolverError(F("ROUTE EXHAUSTED"));

    return;
  }

  char action = shortestPath[solveIndex++];

  Serial.print(F("SOLVE STEP "));
  Serial.print(solveIndex);

  Serial.print(F(": "));
  Serial.println(action);

  if (!executeTurn(action)) {

    setSolverError(F("SOLVE TURN FAILED"));

    return;
  }

  lastJunctionTime = millis();

  junctionLatched = true;

  lineLostTime = 0;
}

// ============================================================
// 24. MAZE SOLVED
// ============================================================

void finishSolve() {

  stopMotors();

  robotMode = MODE_FINISHED;

  Serial.println(F("\n================================"));
  Serial.println(F("          MAZE SOLVED"));
  Serial.println(F("================================"));

  // Five flashes.
  for (byte i = 0; i < 5; i++) {

    digitalWrite(STATUS_LED, HIGH);
    delay(250);

    digitalWrite(STATUS_LED, LOW);
    delay(250);
  }

  // Permanently ON.
  digitalWrite(STATUS_LED, HIGH);

  stopMotors();
}

// ============================================================
// 25. ERROR HANDLER
// ============================================================

void setSolverError(const __FlashStringHelper *message) {

  stopMotors();

  robotMode = MODE_ERROR;

  Serial.print(F("SOLVER ERROR: "));
  Serial.println(message);

  // Ten rapid flashes.
  for (byte i = 0; i < 10; i++) {

    digitalWrite(STATUS_LED, HIGH);
    delay(100);

    digitalWrite(STATUS_LED, LOW);
    delay(100);
  }

  digitalWrite(STATUS_LED, HIGH);
}

// ============================================================
// 26. ROBOT EXECUTION
// ============================================================

void executeRobot() {

  DetectedCase currentCase = detectCurrentCase();

  bool junctionDetected = (isJunction(currentCase) || wideSurfaceDetected());

  // ----------------------------------------------------------
  // JUNCTION DETECTION
  // ----------------------------------------------------------

  if (junctionDetected) {

    lineLostTime = 0;

    if (!junctionLatched &&
        millis() - lastJunctionTime > JUNCTION_COOLDOWN_MS) {

      junctionLatched = true;

      if (robotMode == MODE_EXPLORE) {

        handleExplorationNode(currentCase);
      }

      else if (robotMode == MODE_SOLVE) {

        handleSolveNode(currentCase);
      }

      return;
    }
  }

  // ----------------------------------------------------------
  // CLEAR JUNCTION LATCH AFTER LEAVING JUNCTION
  // ----------------------------------------------------------

  else if (currentCase != CASE_DEAD_END) {

    junctionLatched = false;
  }

  // ----------------------------------------------------------
  // DEAD END
  // ----------------------------------------------------------

  if (currentCase == CASE_DEAD_END) {

    if (lineLostTime == 0) {

      lineLostTime = millis();
    }

    if (!junctionLatched && millis() - lineLostTime >= DEAD_END_CONFIRM_MS &&
        millis() - lastJunctionTime > JUNCTION_COOLDOWN_MS) {

      junctionLatched = true;

      if (robotMode == MODE_EXPLORE) {

        handleExplorationNode(CASE_DEAD_END);
      }

      else if (robotMode == MODE_SOLVE) {

        handleSolveNode(CASE_DEAD_END);
      }

      lineLostTime = 0;

      return;
    }

    return;
  }

  lineLostTime = 0;

  // ----------------------------------------------------------
  // NORMAL PID LINE FOLLOWING
  // ----------------------------------------------------------

  if (currentSpeed < lfSpeed) {

    currentSpeed++;
  }

  linefollow();
}

// ============================================================
// 27. CALIBRATION
// ============================================================

void calibrate() {

  Serial.println(F("CALIBRATION START"));

  stopMotors();

  digitalWrite(STATUS_LED, HIGH);

  for (byte i = 0; i < NUM_SENSORS; i++) {

    minValues[i] = sensorRead(i);
    maxValues[i] = sensorRead(i);
  }

  unsigned long startTime = millis();

  // Rotate to expose sensors to both surfaces.

  while (millis() - startTime < 3000) {

    motor1run(150);
    motor2run(-150);

    for (byte i = 0; i < NUM_SENSORS; i++) {

      int value = sensorRead(i);

      if (value < minValues[i]) {
        minValues[i] = value;
      }

      if (value > maxValues[i]) {
        maxValues[i] = value;
      }
    }
  }

  stopMotors();

  delay(100);

  for (byte i = 0; i < NUM_SENSORS; i++) {

    threshold[i] = (minValues[i] + maxValues[i]) / 2;

    Serial.print(threshold[i]);
    Serial.print(' ');
  }

  Serial.println();

  digitalWrite(STATUS_LED, LOW);

  resetPID();

  Serial.println(F("CALIBRATION COMPLETE"));
}

// ============================================================
// 28. BUTTON WAIT
// ============================================================

void waitForButtonRelease(byte pin) {

  delay(30);

  while (digitalRead(pin) == LOW) {
    delay(5);
  }

  delay(50);
}

// ============================================================
// 29. SETUP
// ============================================================

void setup() {

  Serial.begin(115200);

  // ADC prescaler = 16.
  sbi(ADCSRA, ADPS2);
  cbi(ADCSRA, ADPS1);
  cbi(ADCSRA, ADPS0);

  // Motors
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);

  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);

  pinMode(PWMA, OUTPUT);
  pinMode(PWMB, OUTPUT);

  // Standby
  pinMode(STBY, OUTPUT);

  digitalWrite(STBY, HIGH);

  // Multiplexer
  pinMode(s0, OUTPUT);
  pinMode(s1, OUTPUT);
  pinMode(s2, OUTPUT);
  pinMode(s3, OUTPUT);

  // Buttons
  pinMode(CAL_BUTTON, INPUT_PULLUP);
  pinMode(START_BUTTON, INPUT_PULLUP);

  // LED
  pinMode(STATUS_LED, OUTPUT);

  digitalWrite(STATUS_LED, LOW);

  stopMotors();

  Serial.println(F("\nP-Bot MAZE SOLVER"));
  Serial.println(F("=============================="));

  // ----------------------------------------------------------
  // CALIBRATION
  // ----------------------------------------------------------

  Serial.println(F("PRESS A0 TO CALIBRATE"));

  while (digitalRead(CAL_BUTTON) == HIGH) {

    stopMotors();
  }

  waitForButtonRelease(CAL_BUTTON);

  calibrate();

  // ----------------------------------------------------------
  // START EXPLORATION
  // ----------------------------------------------------------

  Serial.println(F("PRESS A1 TO START EXPLORATION"));

  while (digitalRead(START_BUTTON) == HIGH) {

    stopMotors();
  }

  waitForButtonRelease(START_BUTTON);

  exploredLength = 0;
  shortestLength = 0;

  solveIndex = 0;

  currentSpeed = 30;

  resetPID();

  lastJunctionTime = millis();

  junctionLatched = false;

  lineLostTime = 0;

  robotMode = MODE_EXPLORE;

  Serial.println(F("\nEXPLORATION STARTED"));
}

// ============================================================
// 30. MAIN LOOP
// ============================================================

void loop() {

  // ----------------------------------------------------------
  // EMERGENCY STOP
  // A0 stops the robot during all active phases.
  // ----------------------------------------------------------

  if (digitalRead(CAL_BUTTON) == LOW && robotMode != MODE_FINISHED &&
      robotMode != MODE_ERROR) {

    stopMotors();

    setSolverError(F("EMERGENCY STOP"));

    return;
  }

  // ----------------------------------------------------------
  // EXPLORATION
  // ----------------------------------------------------------

  if (robotMode == MODE_EXPLORE) {

    executeRobot();

    return;
  }

  // ----------------------------------------------------------
  // WAIT FOR MANUAL REPOSITIONING
  // ----------------------------------------------------------

  if (robotMode == MODE_WAIT_TO_SOLVE) {

    stopMotors();

    digitalWrite(STATUS_LED, HIGH);

    if (digitalRead(START_BUTTON) == LOW) {

      waitForButtonRelease(START_BUTTON);

      // The robot must now be at the same starting
      // position and orientation as exploration.

      solveIndex = 0;

      currentSpeed = 30;

      resetPID();

      lastJunctionTime = millis();

      lineLostTime = 0;

      junctionLatched = false;

      robotMode = MODE_SOLVE;

      digitalWrite(STATUS_LED, LOW);

      Serial.println(F("\nSHORTEST PATH SOLVING STARTED"));

      return;
    }

    return;
  }

  // ----------------------------------------------------------
  // SHORTEST PATH SOLVING
  // ----------------------------------------------------------

  if (robotMode == MODE_SOLVE) {

    executeRobot();

    return;
  }

  // ----------------------------------------------------------
  // FINISHED
  // ----------------------------------------------------------

  if (robotMode == MODE_FINISHED) {

    stopMotors();

    digitalWrite(STATUS_LED, HIGH);

    return;
  }

  // ----------------------------------------------------------
  // ERROR
  // ----------------------------------------------------------

  if (robotMode == MODE_ERROR) {

    stopMotors();

    digitalWrite(STATUS_LED, HIGH);

    return;
  }
}
