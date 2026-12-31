// ================================================================
// Arduino Reaction Time Tester (5-Round Average, Drop Slowest + 3-Tier Music)
// - All Red/Green LED code removed (D5 & D6 send no power)
// - Display rotated 90 degrees anticlockwise (MATRIX_ROTATION = 3)
// - Button: D2 (INT0 hardware interrupt, INPUT_PULLUP) & D3 (LOW)
// - Passive buzzer: D4 (black wire, LOW) & D7 (white wire, tone)
// - Plays 5 valid tests in a row without showing each score
// - Drops the single slowest round, then shows the average of the other 4:
//   - 1-150 ms:   Loud victory fanfare + flashing star
//   - 151-199 ms: Smiley face -> thumbs up + encouraging music
//   - 200 ms+:    Frowning face + "dun dun dun" + sad trombone
// - Repeats your average reaction time in ms infinitely until held press
// ================================================================

// -------------------- PIN CONFIGURATION -------------------------
const byte PIN_BUTTON     = 2;  // PD2 / INT0 (INPUT_PULLUP)
const byte PIN_BUTTON_GND = 3;  // Held LOW as button return
const byte PIN_BUZZER_NEG = 4;  // Black buzzer wire (held LOW)
const byte PIN_BUZZER     = 7;  // White buzzer wire (tone signal)

const byte PIN_CLK        = 10; // PB2 — MAX7219 CLK (Grey)
const byte PIN_CS         = 11; // PB3 — MAX7219 CS / LOAD (Purple)
const byte PIN_DIN        = 12; // PB4 — MAX7219 DIN (White)

// -------------------- EASY SETTINGS -----------------------------
#define PASSIVE_BUZZER true         // Passive buzzer
const byte MATRIX_ROTATION = 3;     // 3 = 90 deg anticlockwise
const bool MATRIX_MIRROR_X = false; // Set true only if text is mirrored

const byte WAIT_BRIGHT    = 0;      // Minimum dimness while waiting (0-15)
const byte MATRIX_BRIGHT  = 6;      // Normal brightness for play/numbers/text
const byte GO_BRIGHT      = 11;     // Bright GO flash (gentle on 5V rail)
const byte VICTORY_BRIGHT = 14;     // Extra-bright star during victory tune

const unsigned long WAIT_MIN_MS  = 1500;
const unsigned long WAIT_MAX_MS  = 5000;
const unsigned long TIMEOUT_MS   = 5000;

const byte TOTAL_ROUNDS          = 5;    // Number of valid tests per session
const bool DROP_SLOWEST          = true; // Exclude the single slowest round from average
const byte RESULT_REPEATS        = 0;   // 0 = repeat infinitely until button press
const int  SCROLL_DELAY_MS       = 55;  // Lower = faster scroll
const int  REPEAT_PAUSE_MS       = 300; // Blank pause between repeats (ms)
const unsigned long SKIP_HOLD_MS = 40;  // Steady press needed to exit repeat

// -------------------- MAX7219 REGISTERS -------------------------
const byte REG_DECODE_MODE  = 0x09;
const byte REG_INTENSITY    = 0x0A;
const byte REG_SCAN_LIMIT   = 0x0B;
const byte REG_SHUTDOWN     = 0x0C;
const byte REG_DISPLAY_TEST = 0x0F;

// -------------------- 8x8 ICONS ---------------------------------
const byte ICON_PLAY[8] = {
  0b00100000, 0b00110000, 0b00111000, 0b00111100,
  0b00111100, 0b00111000, 0b00110000, 0b00100000
};
const byte ICON_WAIT[8] = {
  0b00000000, 0b00000000, 0b00000000, 0b00011000,
  0b00011000, 0b00000000, 0b00000000, 0b00000000
};
const byte ICON_X[8] = {
  0b10000001, 0b01000010, 0b00100100, 0b00011000,
  0b00011000, 0b00100100, 0b01000010, 0b10000001
};
const byte ICON_STAR[8] = {
  0b00011000, 0b00011000, 0b11111111, 0b01111110,
  0b00111100, 0b01100110, 0b11000011, 0b10000001
};
const byte ICON_SMILE[8] = {
  0b00000000, 0b00100100, 0b00100100, 0b00000000,
  0b01000010, 0b00100100, 0b00011000, 0b00000000
};
const byte ICON_THUMBS_UP[8] = {
  0b00011000, 0b00011000, 0b00011000, 0b00011110,
  0b11011111, 0b11011111, 0b11011111, 0b11011110
};
const byte ICON_SAD[8] = {
  0b00000000, 0b00100100, 0b00100100, 0b00000000,
  0b00000000, 0b00111100, 0b01000010, 0b00000000
};
const byte ICON_CHECK[8] = {
  0b00000000, 0b00000001, 0b00000010, 0b00000100,
  0b10001000, 0b01010000, 0b00100000, 0b00000000
};

// -------------------- COMPACT FONT (7 rows) ---------------------
const byte FONT_DIGITS[10][7] = {
  {0b01100000,0b10010000,0b10010000,0b10010000,0b10010000,0b10010000,0b01100000}, // 0
  {0b00100000,0b01100000,0b00100000,0b00100000,0b00100000,0b00100000,0b01110000}, // 1
  {0b01100000,0b10010000,0b00010000,0b00100000,0b01000000,0b10000000,0b11110000}, // 2
  {0b01100000,0b10010000,0b00010000,0b00100000,0b00010000,0b10010000,0b01100000}, // 3
  {0b00100000,0b01100000,0b10100000,0b10100000,0b11110000,0b00100000,0b00100000}, // 4
  {0b11110000,0b10000000,0b10000000,0b11100000,0b00010000,0b10010000,0b01100000}, // 5
  {0b01100000,0b10000000,0b10000000,0b11100000,0b10010000,0b10010000,0b01100000}, // 6
  {0b11110000,0b00010000,0b00100000,0b00100000,0b01000000,0b01000000,0b01000000}, // 7
  {0b01100000,0b10010000,0b10010000,0b01100000,0b10010000,0b10010000,0b01100000}, // 8
  {0b01100000,0b10010000,0b10010000,0b01110000,0b00010000,0b00010000,0b01100000}  // 9
};
const byte GLYPH_m[7] = {0,0,0b01010000,0b10101000,0b10101000,0b10101000,0b10101000};
const byte GLYPH_s[7] = {0,0,0b01110000,0b10000000,0b01100000,0b00010000,0b11100000};
const byte GLYPH_P[7] = {0b11100000,0b10010000,0b10010000,0b11100000,0b10000000,0b10000000,0b10000000};
const byte GLYPH_B[7] = {0b11100000,0b10010000,0b10010000,0b11100000,0b10010000,0b10010000,0b11100000};
const byte GLYPH_A[7] = {0b01100000,0b10010000,0b10010000,0b11110000,0b10010000,0b10010000,0b10010000};
const byte GLYPH_V[7] = {0b10001000,0b10001000,0b10001000,0b10001000,0b10001000,0b01010000,0b00100000};
const byte GLYPH_G[7] = {0b01100000,0b10010000,0b10000000,0b10110000,0b10010000,0b10010000,0b01100000};

// -------------------- GAME & INTERRUPT STATE --------------------
bool          hasBest   = false;
unsigned long bestAvgMs = 0;

volatile bool          buttonInterruptArmed = false;
volatile bool          buttonLatched        = false;
volatile unsigned long buttonLatchUs        = 0;

void onButtonFall() {
  if (buttonInterruptArmed && !buttonLatched) {
    buttonLatchUs = micros();
    buttonLatched = true;
  }
}

inline bool buttonIsDown() {
  return (PIND & (1 << PD2)) == 0; // Fast direct read of D2
}

// -------------------- STABLE MAX7219 HELPERS (PORTB) ------------
void maxSend(byte reg, byte data) {
  PORTB &= ~(1 << PB2); // Ensure CLK starts LOW
  PORTB &= ~(1 << PB3); // CS LOW
  delayMicroseconds(2);

  unsigned int packet = ((unsigned int)reg << 8) | data;
  for (byte i = 0; i < 16; i++) {
    if (packet & 0x8000) PORTB |=  (1 << PB4); // DIN HIGH
    else                 PORTB &= ~(1 << PB4); // DIN LOW
    delayMicroseconds(2);
    PORTB |=  (1 << PB2); // CLK HIGH
    delayMicroseconds(2);
    PORTB &= ~(1 << PB2); // CLK LOW
    packet <<= 1;
  }

  delayMicroseconds(2);
  PORTB |= (1 << PB3);    // CS HIGH (latch)
  delayMicroseconds(2);
}

void matrixEnsureAwake(byte brightness) {
  maxSend(REG_DISPLAY_TEST, 0x00);
  maxSend(REG_SCAN_LIMIT,   0x07);
  maxSend(REG_DECODE_MODE,  0x00);
  maxSend(REG_INTENSITY,    brightness & 0x0F);
  maxSend(REG_SHUTDOWN,     0x01);
}

void matrixSetBrightness(byte level) {
  maxSend(REG_INTENSITY, level & 0x0F);
}

void matrixFillAll(byte val) {
  for (byte r = 1; r <= 8; r++) maxSend(r, val);
}

void matrixClear() {
  matrixFillAll(0x00);
}

void matrixInit() {
  pinMode(PIN_DIN, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  pinMode(PIN_CLK, OUTPUT);
  digitalWrite(PIN_CLK, LOW);
  digitalWrite(PIN_CS, HIGH);

  delay(20);
  matrixEnsureAwake(MATRIX_BRIGHT);
  matrixClear();
}

void drawBuffer(const byte buf[8]) {
  byte out[8] = {0};
  for (byte r = 0; r < 8; r++) {
    for (byte c = 0; c < 8; c++) {
      if ((buf[r] >> (7 - c)) & 0x01) {
        byte dr = r, dc = c;
        if (MATRIX_ROTATION == 1)      { dr = c;     dc = 7 - r; }
        else if (MATRIX_ROTATION == 2) { dr = 7 - r; dc = 7 - c; }
        else if (MATRIX_ROTATION == 3) { dr = 7 - c; dc = r;     }
        if (MATRIX_MIRROR_X) dc = 7 - dc;
        out[dr] |= (1 << (7 - dc));
      }
    }
  }
  for (byte r = 0; r < 8; r++) maxSend(r + 1, out[r]);
}

void showCenteredDigit(byte digit) {
  if (digit > 9) return;
  byte buf[8] = {0};
  for (byte r = 0; r < 7; r++) buf[r] = FONT_DIGITS[digit][r] >> 2;
  drawBuffer(buf);
}

void getGlyph(char ch, byte rows[7], byte &width) {
  for (byte r = 0; r < 7; r++) rows[r] = 0;
  if (ch >= '0' && ch <= '9') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = FONT_DIGITS[ch - '0'][r];
  } else if (ch == 'm') {
    width = 5;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_m[r];
  } else if (ch == 's') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_s[r];
  } else if (ch == 'P') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_P[r];
  } else if (ch == 'B') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_B[r];
  } else if (ch == 'A') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_A[r];
  } else if (ch == 'V') {
    width = 5;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_V[r];
  } else if (ch == 'G') {
    width = 4;
    for (byte r = 0; r < 7; r++) rows[r] = GLYPH_G[r];
  } else {
    width = 2;
  }
}

bool smartDelay(unsigned long ms, bool allowSkip) {
  unsigned long start = millis();
  while (millis() - start < ms) {
    if (allowSkip && buttonIsDown()) {
      unsigned long downStart = millis();
      bool held = true;
      while (millis() - downStart < SKIP_HOLD_MS) {
        if (!buttonIsDown()) {
          held = false;
          break;
        }
        delay(2);
      }
      if (held) return true;
    }
    delay(2);
  }
  return false;
}

bool scrollText(const char* text, int frameDelayMs, bool allowSkip) {
  byte frame[8] = {0};
  byte glyph[7];
  byte width = 0;
  for (byte i = 0; text[i] != '\0'; i++) {
    getGlyph(text[i], glyph, width);
    for (byte col = 0; col < width; col++) {
      for (byte r = 0; r < 8; r++) frame[r] <<= 1;
      for (byte r = 0; r < 7; r++) {
        if (glyph[r] & (0x80 >> col)) frame[r] |= 0x01;
      }
      drawBuffer(frame);
      if (smartDelay(frameDelayMs, allowSkip)) return true;
    }
    for (byte r = 0; r < 8; r++) frame[r] <<= 1;
    drawBuffer(frame);
    if (smartDelay(frameDelayMs, allowSkip)) return true;
  }
  for (byte col = 0; col < 8; col++) {
    for (byte r = 0; r < 8; r++) frame[r] <<= 1;
    drawBuffer(frame);
    if (smartDelay(frameDelayMs, allowSkip)) return true;
  }
  return false;
}

// -------------------- BUZZER & MUSIC HELPERS --------------------
void playBeep(unsigned int freq, unsigned long durationMs) {
#if PASSIVE_BUZZER
  tone(PIN_BUZZER, freq, durationMs);
  delay(durationMs);
  noTone(PIN_BUZZER);
#else
  (void)freq;
  digitalWrite(PIN_BUZZER, HIGH);
  delay(durationMs);
#endif
  digitalWrite(PIN_BUZZER, LOW);
}

// 1-150 ms: Loud upbeat victory fanfare near buzzer's ~2.1-2.8 kHz resonant zone
void playVictoryMusic() {
  static const unsigned int freqs[] = { 2093, 2093, 2093, 2794, 2093, 2349, 2637, 2794 };
  static const unsigned int durs[]  = {   85,   85,   85,  210,   95,   85,   85,  420 };
  static const unsigned int gaps[]  = {   15,   15,   15,   35,   18,   15,   15,  180 };
  const byte count = sizeof(freqs) / sizeof(freqs[0]);

  matrixEnsureAwake(VICTORY_BRIGHT);
  drawBuffer(ICON_STAR);

  for (byte i = 0; i < count; i++) {
    matrixSetBrightness((i % 2 == 0) ? VICTORY_BRIGHT : MATRIX_BRIGHT);
    playBeep(freqs[i], durs[i]);
    delay(gaps[i]);
  }
  matrixEnsureAwake(MATRIX_BRIGHT);
}

// 151-199 ms: Smiley face -> thumbs up + warm encouraging melody
void playEncouragingMusic() {
  matrixEnsureAwake(MATRIX_BRIGHT);

  // Phrase 1: Smiley face + cheerful rising triad (C6 - E6 - G6)
  drawBuffer(ICON_SMILE);
  playBeep(1047, 130);
  delay(25);
  playBeep(1319, 130);
  delay(25);
  playBeep(1568, 220);
  delay(100);

  // Phrase 2: Thumbs up + encouraging lift (E6 - G6 - A6 - C7)
  drawBuffer(ICON_THUMBS_UP);
  playBeep(1319, 110);
  delay(20);
  playBeep(1568, 110);
  delay(20);
  playBeep(1760, 150);
  delay(20);
  playBeep(2093, 280);
  delay(350);
}

// 200 ms+: Frowning face + "dun, dun, DUUUN" + sad trombone
void playDisappointingMusic() {
  matrixEnsureAwake(MATRIX_BRIGHT);
  drawBuffer(ICON_SAD);

  // "Dun, dun, DUUUN!" (C5 - C5 - Ab4)
  playBeep(523, 190);
  delay(70);
  playBeep(523, 190);
  delay(70);
  playBeep(415, 520);
  delay(180);

  // Sad trombone ("wah, wah, wah, waaaaah": G4 - F#4 - F4 - E4 slide down)
  playBeep(392, 230);
  delay(40);
  playBeep(370, 230);
  delay(40);
  playBeep(349, 230);
  delay(40);

#if PASSIVE_BUZZER
  for (int f = 330; f >= 247; f -= 2) {
    tone(PIN_BUZZER, f);
    delay(15);
  }
  noTone(PIN_BUZZER);
#else
  digitalWrite(PIN_BUZZER, HIGH);
  delay(550);
#endif
  digitalWrite(PIN_BUZZER, LOW);
  delay(180);
}

// -------------------- BUTTON HELPERS ----------------------------
void waitForButtonRelease() {
  unsigned long highStart = millis();
  while (millis() - highStart < 35) {
    if (buttonIsDown()) highStart = millis();
    delay(2);
  }
}

void waitForStartPress() {
  bool bright = false;
  unsigned long lastPulse = 0;
  matrixEnsureAwake(WAIT_BRIGHT + 1);
  drawBuffer(ICON_PLAY);

  while (true) {
    if (millis() - lastPulse >= 500) {
      lastPulse = millis();
      bright = !bright;
      matrixEnsureAwake(bright ? MATRIX_BRIGHT : (WAIT_BRIGHT + 1));
      drawBuffer(ICON_PLAY);
    }
    if (buttonIsDown()) {
      delay(20);
      if (buttonIsDown()) {
        matrixEnsureAwake(MATRIX_BRIGHT);
        waitForButtonRelease();
        return;
      }
    }
    delay(2);
  }
}

// -------------------- GAME ROUNDS -------------------------------
void showFalseStart() {
  Serial.println(F("TOO EARLY! Wait for the full flash."));
  matrixEnsureAwake(MATRIX_BRIGHT);
  for (byte i = 0; i < 2; i++) {
    drawBuffer(ICON_X);
    playBeep(450, 220);
    matrixClear();
    delay(120);
  }
  waitForButtonRelease();
}

bool playSingleTest(unsigned long &outElapsedUs) {
  matrixEnsureAwake(MATRIX_BRIGHT);

  // 3 - 2 - 1 countdown
  for (int n = 3; n >= 1; n--) {
    showCenteredDigit(n);
    playBeep(1600, 100);
    smartDelay(400, false);
  }

  // Random wait: minimum-brightness center dot (hold off until full flash!)
  matrixEnsureAwake(WAIT_BRIGHT);
  drawBuffer(ICON_WAIT);
  unsigned long waitDuration = random(WAIT_MIN_MS, WAIT_MAX_MS + 1);
  unsigned long waitStart = millis();
  while (millis() - waitStart < waitDuration) {
    if (buttonIsDown()) {
      delay(5);
      if (buttonIsDown()) {
        showFalseStart();
        return false;
      }
    }
  }

  // GO! Fast full-matrix flash + ensure awake
  matrixFillAll(0xFF);
  matrixSetBrightness(GO_BRIGHT);
  maxSend(REG_SHUTDOWN, 0x01);

#if PASSIVE_BUZZER
  tone(PIN_BUZZER, 2700, 200);
#endif

  // Clear stale edge flag, arm hardware interrupt, and snapshot startUs
  noInterrupts();
  EIFR = (1 << INTF0);
  buttonLatched = false;
  buttonLatchUs = 0;
  buttonInterruptArmed = true;
  unsigned long startUs = micros();
  bool downAtGo = buttonIsDown();
  interrupts();

  if (downAtGo) {
    noInterrupts();
    buttonInterruptArmed = false;
    interrupts();
#if PASSIVE_BUZZER
    noTone(PIN_BUZZER);
#endif
    digitalWrite(PIN_BUZZER, LOW);
    showFalseStart();
    return false;
  }

  bool pressed = false;
  unsigned long elapsedUs = 0;

  while (true) {
    if (buttonLatched) {
      unsigned long candidateUs;
      noInterrupts();
      candidateUs = buttonLatchUs;
      interrupts();

      // Verify after switch bounce settles (~1.5 ms), keeping first-contact time
      delayMicroseconds(1500);
      if (buttonIsDown()) {
        elapsedUs = (candidateUs >= startUs) ? (candidateUs - startUs) : 0;
        pressed = true;
        break;
      } else {
        noInterrupts();
        buttonLatched = false;
        EIFR = (1 << INTF0);
        interrupts();
      }
    }
    if (micros() - startUs >= TIMEOUT_MS * 1000UL) break;
  }

  noInterrupts();
  buttonInterruptArmed = false;
  interrupts();

#if PASSIVE_BUZZER
  noTone(PIN_BUZZER);
#endif
  digitalWrite(PIN_BUZZER, LOW);
  matrixEnsureAwake(MATRIX_BRIGHT);

  if (!pressed) {
    Serial.println(F("Timed out! Retrying test."));
    drawBuffer(ICON_X);
    playBeep(450, 220);
    delay(600);
    matrixClear();
    return false;
  }

  outElapsedUs = elapsedUs;
  return true;
}

void playRound() {
  unsigned long timesUs[TOTAL_ROUNDS];
  byte completed = 0;

  while (completed < TOTAL_ROUNDS) {
    Serial.print(F("Test "));
    Serial.print(completed + 1);
    Serial.print(F("/"));
    Serial.println(TOTAL_ROUNDS);

    unsigned long elapsedUs = 0;
    if (!playSingleTest(elapsedUs)) {
      // False start or timeout — do not count this test; retry it
      delay(300);
      continue;
    }

    timesUs[completed] = elapsedUs;
    completed++;

    if (completed < TOTAL_ROUNDS) {
      // Confirm press registered without revealing the score
      Serial.println(F("  Recorded! Next test starting..."));
      matrixEnsureAwake(MATRIX_BRIGHT);
      drawBuffer(ICON_CHECK);
      playBeep(2000, 90);
      waitForButtonRelease();
      delay(350);
      matrixClear();
      delay(150);
    }
  }

  // Find the single slowest round so it can be excluded from the average
  byte slowestIdx = 0;
  for (byte i = 1; i < TOTAL_ROUNDS; i++) {
    if (timesUs[i] > timesUs[slowestIdx]) slowestIdx = i;
  }

  // All tests complete: compute average in microseconds for accuracy
  const bool dropSlowest = (DROP_SLOWEST && TOTAL_ROUNDS > 1);
  unsigned long sumUs = 0;
  byte counted = 0;
  for (byte i = 0; i < TOTAL_ROUNDS; i++) {
    if (dropSlowest && i == slowestIdx) continue;
    sumUs += timesUs[i];
    counted++;
  }
  unsigned long avgUs = (sumUs + (counted / 2)) / counted;
  unsigned long avgMs = (avgUs + 500UL) / 1000UL;

  bool isNewBest = (!hasBest || avgMs < bestAvgMs);
  if (isNewBest) {
    hasBest = true;
    bestAvgMs = avgMs;
  }

  Serial.println(F("--------------------------------"));
  for (byte i = 0; i < TOTAL_ROUNDS; i++) {
    Serial.print(F("Test "));
    Serial.print(i + 1);
    Serial.print(F(": "));
    Serial.print(timesUs[i] / 1000.0, 2);
    Serial.print(F(" ms"));
    if (dropSlowest && i == slowestIdx) Serial.print(F(" [DROPPED - slowest]"));
    Serial.println();
  }
  Serial.print(F("Average (best "));
  Serial.print(counted);
  Serial.print(F(" of "));
  Serial.print(TOTAL_ROUNDS);
  Serial.print(F(" tests): "));
  Serial.print(avgUs / 1000.0, 2);
  Serial.print(F(" ms"));
  if (avgMs <= 150)     Serial.print(F(" [VICTORY! 1-150ms]"));
  else if (avgMs < 200) Serial.print(F(" [ENCOURAGING! 151-199ms]"));
  else                  Serial.print(F(" [DUN DUN DUN! 200ms+]"));
  if (isNewBest)        Serial.print(F(" [NEW BEST]"));
  Serial.print(F("  (Best avg: "));
  Serial.print(bestAvgMs);
  Serial.println(F(" ms)"));
  Serial.println(F("--------------------------------"));

  // Score-based sound & icon for the average
  if (avgMs <= 150) {
    playVictoryMusic();
  } else if (avgMs < 200) {
    playEncouragingMusic();
  } else {
    playDisappointingMusic();
  }

  waitForButtonRelease();

  char msg[18];
  if (isNewBest) snprintf(msg, sizeof(msg), "PB %lums", avgMs);
  else           snprintf(msg, sizeof(msg), "AVG %lums", avgMs);

  // Repeat average infinitely until button is held briefly (from repeat #2 onward)
  byte repeatsDone = 0;
  while (RESULT_REPEATS == 0 || repeatsDone < RESULT_REPEATS) {
    matrixEnsureAwake(MATRIX_BRIGHT);
    bool allowSkip = (repeatsDone >= 1);
    if (scrollText(msg, SCROLL_DELAY_MS, allowSkip)) {
      waitForButtonRelease();
      break;
    }
    if (smartDelay(REPEAT_PAUSE_MS, allowSkip)) {
      waitForButtonRelease();
      break;
    }
    if (repeatsDone < 255) repeatsDone++;
  }
  matrixClear();
}

// -------------------- SETUP & LOOP ------------------------------
void setup() {
  Serial.begin(9600);

  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_BUTTON_GND, OUTPUT);
  digitalWrite(PIN_BUTTON_GND, LOW);

  pinMode(PIN_BUZZER_NEG, OUTPUT);
  digitalWrite(PIN_BUZZER_NEG, LOW);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onButtonFall, FALLING);

  matrixInit();
  randomSeed(analogRead(A0));

  // Startup self-test: full-matrix flash + two-tone chime
  matrixFillAll(0xFF);
  playBeep(2000, 120);
  delay(40);
  playBeep(2600, 140);
  delay(250);
  matrixClear();

  Serial.println(F("Reaction Time Tester Ready! (5 tests, slowest dropped -> average | <=150 Victory, 151-199 Smile+ThumbsUp, 200+ Dun Dun Dun)"));
}

void loop() {
  waitForStartPress();
  playRound();
}
