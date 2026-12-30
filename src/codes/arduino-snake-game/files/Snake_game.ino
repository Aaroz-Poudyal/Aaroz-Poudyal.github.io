// ============================================================
//   MAX7219 8x8 LED Matrix SNAKE  (No external libraries!)
//   Hardware: Arduino UNO + MAX7219 8x8 Matrix + Analog Joystick
// ============================================================

// -------------------- PIN CONFIGURATION ---------------------
const uint8_t PIN_DIN   = 12;  // Matrix DIN   -> UNO 12
const uint8_t PIN_CS    = 11;  // Matrix CS    -> UNO 11
const uint8_t PIN_CLK   = 10;  // Matrix CLK   -> UNO 10

const uint8_t PIN_JOY_X = A3;  // Joystick VRx -> UNO A3
const uint8_t PIN_JOY_Y = A4;  // Joystick VRy -> UNO A4

// -------------------- EASY TUNING OPTIONS -------------------
const uint8_t MATRIX_BRIGHTNESS = 6;     // 0 (dimmest) to 15 (brightest)
const uint8_t MATRIX_ROTATION   = 0;     // 0, 1, 2, or 3  (0/90/180/270 deg CW)
const bool    MATRIX_MIRROR_X   = false; // true if left/right looks mirrored

const bool    JOY_SWAP_XY       = false; // true if pushing up/down moves left/right
const bool    JOY_INVERT_X      = false; // true if left and right are flipped
const bool    JOY_INVERT_Y      = false; // true if up and down are flipped
const int     JOY_THRESHOLD     = 220;   // Stick deflection sensitivity (100-400)

const bool    WRAP_WALLS        = false; // false = walls kill (GG -> score), true = wrap around
const uint8_t INITIAL_LEN       = 2;     // Starting snake length
const unsigned long START_INTERVAL_MS = 380;  // Starting speed (higher = slower)
const unsigned long MIN_INTERVAL_MS   = 160;  // Fastest possible speed
const unsigned long SPEED_STEP_MS     = 4;    // Speed-up per apple eaten
const unsigned long APPLE_ON_MS       = 260;  // Apple blink ON time
const unsigned long APPLE_OFF_MS      = 110;  // Apple blink OFF time
const unsigned long GG_DISPLAY_MS     = 1500; // How long "GG" stays on screen
const unsigned long GG_GAP_MS         = 200;  // Brief blank pause before score
const unsigned long SCORE_MIN_MS      = 500;  // Min time score shows before restart

// -------------------- MAX7219 REGISTERS ---------------------
const byte REG_DECODE_MODE  = 0x09;
const byte REG_INTENSITY    = 0x0A;
const byte REG_SCAN_LIMIT   = 0x0B;
const byte REG_SHUTDOWN     = 0x0C;
const byte REG_DISPLAY_TEST = 0x0F;

// -------------------- DIRECTIONS & STATES -------------------
const int8_t DIR_NONE  = -1;
const int8_t DIR_UP    = 0;
const int8_t DIR_RIGHT = 1;
const int8_t DIR_DOWN  = 2;
const int8_t DIR_LEFT  = 3;

// Row/Column deltas indexed by DIR_UP, DIR_RIGHT, DIR_DOWN, DIR_LEFT
const int8_t DIR_DR[4] = {-1, 0, 1, 0};
const int8_t DIR_DC[4] = { 0, 1, 0, -1};

const uint8_t STATE_READY     = 0;
const uint8_t STATE_PLAYING   = 1;
const uint8_t STATE_GAME_OVER = 2;

// 3x6 capital 'G' bitmap (drawn twice side-by-side for "GG")
const byte GLYPH_G[6] = {
  0b111,
  0b100,
  0b100,
  0b101,
  0b101,
  0b111
};

// 3x5 bitmap font for displaying score (0-9) on the 8x8 matrix
const byte DIGITS[10][5] = {
  {0b111, 0b101, 0b101, 0b101, 0b111}, // 0
  {0b010, 0b110, 0b010, 0b010, 0b111}, // 1
  {0b111, 0b001, 0b111, 0b100, 0b111}, // 2
  {0b111, 0b001, 0b011, 0b001, 0b111}, // 3
  {0b101, 0b101, 0b111, 0b001, 0b001}, // 4
  {0b111, 0b100, 0b111, 0b001, 0b111}, // 5
  {0b111, 0b100, 0b111, 0b101, 0b111}, // 6
  {0b111, 0b001, 0b001, 0b001, 0b001}, // 7
  {0b111, 0b101, 0b111, 0b101, 0b111}, // 8
  {0b111, 0b101, 0b111, 0b001, 0b111}  // 9
};

struct Point {
  int8_t r;
  int8_t c;
};

// -------------------- GAME STATE ----------------------------
byte frameBuf[8];
Point body[64];          // body[0] = tail, body[snakeLen - 1] = head
uint8_t snakeLen = INITIAL_LEN;
int8_t appleR = 0;
int8_t appleC = 0;

int8_t currentDir = DIR_RIGHT;
int8_t dirQueue[2];      // Buffers up to 2 quick turns for crisp U-turns
uint8_t queueLen = 0;

uint8_t gameState = STATE_READY;
uint8_t gameOverStage = 0; // 0 = GG, 1 = blank gap, 2 = score
uint8_t lastScore = 0;

int joyCenterX = 512;
int joyCenterY = 512;

unsigned long lastMoveTime  = 0;
unsigned long lastBlinkTime = 0;
unsigned long stateTime     = 0;
bool blinkOn             = true;
bool requireNeutral      = false;
bool gameOverWaitNeutral = false;

// ============================================================
//                     MAX7219 LOW-LEVEL DRIVER
// ============================================================
void max7219Send(byte reg, byte data) {
  digitalWrite(PIN_CS, LOW);
  shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, reg);
  shiftOut(PIN_DIN, PIN_CLK, MSBFIRST, data);
  digitalWrite(PIN_CS, HIGH);
}

void pushFrame(const byte buf[8]) {
  for (byte row = 0; row < 8; row++) {
    max7219Send(row + 1, buf[row]);
  }
}

void clearFrame(byte buf[8]) {
  for (byte row = 0; row < 8; row++) {
    buf[row] = 0;
  }
}

void initMatrix() {
  pinMode(PIN_DIN, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  pinMode(PIN_CS,  OUTPUT);

  digitalWrite(PIN_CS,  HIGH);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_DIN, LOW);
  delay(20);

  max7219Send(REG_DISPLAY_TEST, 0x00); // Normal operation (not test mode)
  max7219Send(REG_DECODE_MODE,  0x00); // Raw pixel mode
  max7219Send(REG_SCAN_LIMIT,   0x07); // Enable all 8 rows (0-7)
  max7219Send(REG_INTENSITY,    MATRIX_BRIGHTNESS & 0x0F);

  clearFrame(frameBuf);
  pushFrame(frameBuf);

  max7219Send(REG_SHUTDOWN, 0x01);     // Wake up display
}

void setPixel(byte buf[8], int r, int c, bool on) {
  if (r < 0 || r > 7 || c < 0 || c > 7) return;

  int mr = r;
  int mc = c;

  if (MATRIX_ROTATION == 1) {          // 90 deg clockwise
    mr = c;
    mc = 7 - r;
  } else if (MATRIX_ROTATION == 2) {   // 180 deg
    mr = 7 - r;
    mc = 7 - c;
  } else if (MATRIX_ROTATION == 3) {   // 270 deg clockwise
    mr = 7 - c;
    mc = r;
  }

  if (MATRIX_MIRROR_X) {
    mc = 7 - mc;
  }

  byte mask = (byte)(0x80 >> mc);
  if (on) {
    buf[mr] |= mask;
  } else {
    buf[mr] &= (byte)(~mask);
  }
}

// ============================================================
//                     DRAWING & ANIMATIONS
// ============================================================
void renderSnakeOnly() {
  clearFrame(frameBuf);
  for (uint8_t j = 0; j < snakeLen; j++) {
    setPixel(frameBuf, body[j].r, body[j].c, true);
  }
  pushFrame(frameBuf);
}

void renderGame() {
  clearFrame(frameBuf);
  for (uint8_t j = 0; j < snakeLen; j++) {
    setPixel(frameBuf, body[j].r, body[j].c, true);
  }
  if (blinkOn && snakeLen < 64) {
    setPixel(frameBuf, appleR, appleC, true);
  }
  pushFrame(frameBuf);
}

void drawGlyph(byte buf[8], const byte glyph[6], int startRow, int startCol) {
  for (int r = 0; r < 6; r++) {
    byte rowBits = glyph[r];
    for (int c = 0; c < 3; c++) {
      if (rowBits & (1 << (2 - c))) {
        setPixel(buf, startRow + r, startCol + c, true);
      }
    }
  }
}

void drawGG() {
  clearFrame(frameBuf);
  drawGlyph(frameBuf, GLYPH_G, 1, 0); // Left 'G'  (columns 0-2)
  drawGlyph(frameBuf, GLYPH_G, 1, 4); // Right 'G' (columns 4-6)
  pushFrame(frameBuf);
}

void drawDigit(byte buf[8], uint8_t digit, int startRow, int startCol) {
  if (digit > 9) return;
  for (int r = 0; r < 5; r++) {
    byte rowBits = DIGITS[digit][r];
    for (int c = 0; c < 3; c++) {
      if (rowBits & (1 << (2 - c))) {
        setPixel(buf, startRow + r, startCol + c, true);
      }
    }
  }
}

void drawScore(uint8_t score) {
  clearFrame(frameBuf);
  if (score >= 10) {
    drawDigit(frameBuf, (score / 10) % 10, 1, 0); // Tens  (columns 0-2)
    drawDigit(frameBuf, score % 10,        1, 4); // Ones  (columns 4-6)
  } else {
    drawDigit(frameBuf, score, 1, 2);             // Centered (columns 2-4)
  }
  pushFrame(frameBuf);
}

void bootAnimation() {
  for (int ring = 3; ring >= 0; ring--) {
    clearFrame(frameBuf);
    int maxIdx = 7 - ring;
    for (int i = ring; i <= maxIdx; i++) {
      setPixel(frameBuf, ring,   i,      true);
      setPixel(frameBuf, maxIdx, i,      true);
      setPixel(frameBuf, i,      ring,   true);
      setPixel(frameBuf, i,      maxIdx, true);
    }
    pushFrame(frameBuf);
    delay(65);
  }
  clearFrame(frameBuf);
  pushFrame(frameBuf);
  delay(60);
}

void playWinAnimation() {
  for (int t = 0; t < 6; t++) {
    clearFrame(frameBuf);
    for (int r = 0; r < 8; r++) {
      for (int c = 0; c < 8; c++) {
        if (((r + c + t) & 1) == 0) {
          setPixel(frameBuf, r, c, true);
        }
      }
    }
    pushFrame(frameBuf);
    delay(130);
  }
}

// ============================================================
//                     JOYSTICK INPUT
// ============================================================
void calibrateJoystick() {
  long sumX = 0;
  long sumY = 0;
  const int samples = 16;
  for (int s = 0; s < samples; s++) {
    sumX += analogRead(PIN_JOY_X);
    sumY += analogRead(PIN_JOY_Y);
    delay(5);
  }
  // Constrain prevents a bumped stick at startup from breaking calibration
  joyCenterX = constrain((int)(sumX / samples), 412, 612);
  joyCenterY = constrain((int)(sumY / samples), 412, 612);
}

int8_t readJoystickDir() {
  int dx = analogRead(PIN_JOY_X) - joyCenterX;
  int dy = analogRead(PIN_JOY_Y) - joyCenterY;

  if (JOY_SWAP_XY) {
    int tmp = dx;
    dx = dy;
    dy = tmp;
  }
  if (JOY_INVERT_X) dx = -dx;
  if (JOY_INVERT_Y) dy = -dy;

  int adx = abs(dx);
  int ady = abs(dy);

  if (adx < JOY_THRESHOLD && ady < JOY_THRESHOLD) {
    return DIR_NONE;
  }

  // Slight margin stops rapid toggling on 45-degree diagonals
  if (adx > ady + 25) {
    return (dx > 0) ? DIR_RIGHT : DIR_LEFT;
  } else if (ady > adx + 25) {
    return (dy > 0) ? DIR_DOWN : DIR_UP;
  }

  return DIR_NONE;
}

void enqueueDir(int8_t d) {
  if (d == DIR_NONE) return;

  int8_t baseDir = (queueLen > 0) ? dirQueue[queueLen - 1] : currentDir;
  // Ignore same direction or exact 180-degree reversal
  if (d == baseDir || (d ^ 2) == baseDir) return;

  if (queueLen < 2) {
    dirQueue[queueLen++] = d;
  } else {
    int8_t firstDir = dirQueue[0];
    if (d != firstDir && (d ^ 2) != firstDir) {
      dirQueue[1] = d;
    }
  }
}

// ============================================================
//                     GAME LOGIC
// ============================================================
unsigned long getStepInterval() {
  long eaten = (long)snakeLen - (long)INITIAL_LEN;
  long interval = (long)START_INTERVAL_MS - eaten * (long)SPEED_STEP_MS;
  if (interval < (long)MIN_INTERVAL_MS) interval = (long)MIN_INTERVAL_MS;
  return (unsigned long)interval;
}

void spawnApple() {
  bool occupied[64];
  for (uint8_t k = 0; k < 64; k++) occupied[k] = false;
  for (uint8_t j = 0; j < snakeLen; j++) {
    occupied[body[j].r * 8 + body[j].c] = true;
  }

  uint8_t emptyCells[64];
  uint8_t emptyCount = 0;
  for (uint8_t k = 0; k < 64; k++) {
    if (!occupied[k]) {
      emptyCells[emptyCount++] = k;
    }
  }

  if (emptyCount == 0) return;
  uint8_t chosen = emptyCells[random(emptyCount)];
  appleR = chosen / 8;
  appleC = chosen % 8;
}

void initGame() {
  snakeLen = INITIAL_LEN;
  body[0].r = 3; body[0].c = 1; // Tail
  body[1].r = 3; body[1].c = 2; // Head
  currentDir = DIR_RIGHT;
  queueLen = 0;

  spawnApple();

  unsigned long now = millis();
  blinkOn = true;
  lastBlinkTime = now;
  lastMoveTime = now;
  stateTime = now;
  requireNeutral = false;
  gameState = STATE_READY;

  renderGame();
}

void startGameOverSequence() {
  drawGG();
  gameState = STATE_GAME_OVER;
  gameOverStage = 0;
  gameOverWaitNeutral = true;
  stateTime = millis();
}

void triggerGameOver() {
  lastScore = snakeLen - INITIAL_LEN;
  Serial.print(F("GG - Final Score: "));
  Serial.println(lastScore);
  startGameOverSequence();
}

void stepGame() {
  if (queueLen > 0) {
    currentDir = dirQueue[0];
    if (queueLen == 2) {
      dirQueue[0] = dirQueue[1];
    }
    queueLen--;
  }

  int newR = body[snakeLen - 1].r + DIR_DR[currentDir];
  int newC = body[snakeLen - 1].c + DIR_DC[currentDir];

  if (WRAP_WALLS) {
    if (newR < 0)      newR = 7;
    else if (newR > 7) newR = 0;
    if (newC < 0)      newC = 7;
    else if (newC > 7) newC = 0;
  } else {
    if (newR < 0 || newR > 7 || newC < 0 || newC > 7) {
      triggerGameOver();
      return;
    }
  }

  bool ateApple = (newR == appleR && newC == appleC);

  // Skip body[0] (tail tip) when not growing, since it vacates that cell this tick
  uint8_t startIdx = ateApple ? 0 : 1;
  for (uint8_t j = startIdx; j < snakeLen; j++) {
    if (body[j].r == newR && body[j].c == newC) {
      triggerGameOver();
      return;
    }
  }

  if (ateApple) {
    snakeLen++;
  } else {
    for (uint8_t j = 1; j < snakeLen; j++) {
      body[j - 1] = body[j];
    }
  }

  body[snakeLen - 1].r = (int8_t)newR;
  body[snakeLen - 1].c = (int8_t)newC;

  if (ateApple) {
    lastScore = snakeLen - INITIAL_LEN;
    Serial.print(F("Score: "));
    Serial.println(lastScore);

    if (snakeLen >= 64) {
      Serial.println(F("YOU WIN! Final Score: 62"));
      renderSnakeOnly();
      delay(250);
      playWinAnimation();
      startGameOverSequence();
      return;
    }

    spawnApple();
    blinkOn = true;
    lastBlinkTime = millis();
  }

  renderGame();
}

// ============================================================
//                     SETUP & MAIN LOOP
// ============================================================
void setup() {
  Serial.begin(9600);

  pinMode(PIN_JOY_X, INPUT);
  pinMode(PIN_JOY_Y, INPUT);

  initMatrix();
  calibrateJoystick();

  // Seed RNG using unused floating analog pins + timer jitter
  randomSeed(analogRead(A0) ^ (analogRead(A1) << 4) ^ (analogRead(A2) << 8) ^ micros());

  bootAnimation();
  initGame();

  Serial.println(F("Snake Ready! Move joystick to start."));
  Serial.print(F("Joystick center X="));
  Serial.print(joyCenterX);
  Serial.print(F(", Y="));
  Serial.println(joyCenterY);
}

void loop() {
  unsigned long now = millis();

  if (gameState == STATE_READY) {
    int8_t d = readJoystickDir();
    if (requireNeutral) {
      if (d == DIR_NONE) {
        requireNeutral = false;
      }
    } else if (d != DIR_NONE && (d ^ 2) != currentDir) {
      currentDir = d;
      queueLen = 0;
      gameState = STATE_PLAYING;
      blinkOn = true;
      lastBlinkTime = now;
      lastMoveTime = now;
      stepGame();
      return;
    }

    unsigned long blinkPeriod = blinkOn ? APPLE_ON_MS : APPLE_OFF_MS;
    if (now - lastBlinkTime >= blinkPeriod) {
      lastBlinkTime = now;
      blinkOn = !blinkOn;
      renderGame();
    }
    return;
  }

  if (gameState == STATE_PLAYING) {
    int8_t d = readJoystickDir();
    if (d != DIR_NONE) {
      enqueueDir(d);
    }

    if (now - lastMoveTime >= getStepInterval()) {
      lastMoveTime = now;
      stepGame();
      return;
    }

    unsigned long blinkPeriod = blinkOn ? APPLE_ON_MS : APPLE_OFF_MS;
    if (now - lastBlinkTime >= blinkPeriod) {
      lastBlinkTime = now;
      blinkOn = !blinkOn;
      renderGame();
    }
    return;
  }

  if (gameState == STATE_GAME_OVER) {
    unsigned long elapsed = now - stateTime;

    if (gameOverStage == 0 && elapsed >= GG_DISPLAY_MS) {
      clearFrame(frameBuf);
      pushFrame(frameBuf);
      gameOverStage = 1;
      stateTime = now;
      elapsed = 0;
    } else if (gameOverStage == 1 && elapsed >= GG_GAP_MS) {
      drawScore(lastScore);
      gameOverStage = 2;
      stateTime = now;
      elapsed = 0;
    }

    int8_t d = readJoystickDir();
    if (gameOverWaitNeutral) {
      if (d == DIR_NONE) {
        gameOverWaitNeutral = false;
      }
    } else if (gameOverStage == 2 && elapsed >= SCORE_MIN_MS && d != DIR_NONE) {
      initGame();
      requireNeutral = true; // Release stick once, then flick to start moving
    }
  }
}