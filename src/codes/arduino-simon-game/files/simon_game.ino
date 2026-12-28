/*
  Simon memory game for the Arduino Uno R3

  Press any button to start, then repeat the pattern. It grows by one each round.
  Hold GREEN while powering on for two-player battle mode.
  Hold YELLOW while powering on for a song.

  Based on "Simon Says" from the SparkFun Inventor's Kit, by SparkFun Electronics
  (free for any use).
*/

// Pins, in the order red, green, blue, yellow
const byte COLOUR_COUNT = 4;
const byte LED_PINS[COLOUR_COUNT] = {10, 3, 13, 5};
const byte BUTTON_PINS[COLOUR_COUNT] = {9, 2, 12, 6};
const byte BUZZER_1 = 4;
const byte BUZZER_2 = 7;

// Each colour is one bit, so several LEDs can be switched on together
const byte NONE = 0;
const byte RED = 1 << 0;
const byte GREEN = 1 << 1;
const byte BLUE = 1 << 2;
const byte YELLOW = 1 << 3;
const byte ALL = RED | GREEN | BLUE | YELLOW;

// Change these to make the game easier or harder
const byte ROUNDS_TO_WIN = 13;
const unsigned long TIME_LIMIT_MS = 3000;
const int TONE_MS = 150;
const int GAP_MS = 150;

const int DEBOUNCE_MS = 10;
const byte MAX_MOVES = 32;

// Half of each sound wave in microseconds: 440, 880, 587 and 784 Hz
const int HALF_WAVE_US[COLOUR_COUNT] = {1136, 568, 851, 638};

byte moves[MAX_MOVES];
byte moveCount = 0;
bool battleMode = false;

// ---------- Hardware ----------

void setLEDs(byte colours) {
  for (byte i = 0; i < COLOUR_COUNT; i++) {
    digitalWrite(LED_PINS[i], bitRead(colours, i));
  }
}

byte readButton() {
  for (byte i = 0; i < COLOUR_COUNT; i++) {
    if (digitalRead(BUTTON_PINS[i]) == LOW) return 1 << i;
  }
  return NONE;
}

void waitForRelease() {
  while (readButton() != NONE) {}
  delay(DEBOUNCE_MS);
}

// Returns the button pressed, or NONE if the time runs out
byte waitForPress(unsigned long timeoutMs) {
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    byte button = readButton();
    if (button != NONE) return button;
  }
  return NONE;
}

// The buzzer sits between two pins. Swapping them makes it louder.
void buzzOnce(int halfWaveUs) {
  digitalWrite(BUZZER_1, LOW);
  digitalWrite(BUZZER_2, HIGH);
  delayMicroseconds(halfWaveUs);
  digitalWrite(BUZZER_1, HIGH);
  digitalWrite(BUZZER_2, LOW);
  delayMicroseconds(halfWaveUs);
}

void buzzerOff() {
  digitalWrite(BUZZER_1, LOW);
  digitalWrite(BUZZER_2, LOW);
}

void buzz(int lengthMs, int halfWaveUs) {
  long waves = lengthMs * 1000L / (2L * halfWaveUs);
  while (waves-- > 0) buzzOnce(halfWaveUs);
  buzzerOff();
}

void playColour(byte colour) {
  setLEDs(colour);
  for (byte i = 0; i < COLOUR_COUNT; i++) {
    if (colour == 1 << i) buzz(TONE_MS, HALF_WAVE_US[i]);
  }
  setLEDs(NONE);
}

// ---------- Lights and sounds ----------

void playWinner() {
  for (byte i = 0; i < 4; i++) {
    setLEDs(i % 2 == 0 ? GREEN | BLUE : RED | YELLOW);
    for (byte halfWaveUs = 250; halfWaveUs > 70; halfWaveUs--) {
      for (byte repeat = 0; repeat < 3; repeat++) buzzOnce(halfWaveUs);
    }
  }
  buzzerOff();
  setLEDs(NONE);
}

void playLoser() {
  for (byte i = 0; i < 4; i++) {
    setLEDs(i % 2 == 0 ? RED | GREEN : BLUE | YELLOW);
    buzz(255, 1500);
  }
  setLEDs(NONE);
}

// Chases the LEDs until someone presses a button
void waitForPlayer() {
  const byte order[COLOUR_COUNT] = {RED, BLUE, GREEN, YELLOW};
  byte i = 0;
  do {
    setLEDs(order[i]);
    i = (i + 1) % COLOUR_COUNT;
  } while (waitForPress(100) == NONE);
  waitForRelease();
}

// ---------- Game ----------

// Returns the button pressed, or NONE if the player was too slow
byte getMove() {
  byte button = waitForPress(TIME_LIMIT_MS);
  if (button != NONE) {
    playColour(button);
    waitForRelease();
  }
  return button;
}

bool repeatMoves() {
  for (byte i = 0; i < moveCount; i++) {
    if (getMove() != moves[i]) return false;
  }
  return true;
}

// Returns true if the player finishes every round
bool playMemory() {
  randomSeed(micros());  // The moment the player pressed start is unpredictable
  moveCount = 0;

  while (moveCount < ROUNDS_TO_WIN) {
    moves[moveCount++] = 1 << random(COLOUR_COUNT);

    for (byte i = 0; i < moveCount; i++) {
      playColour(moves[i]);
      delay(GAP_MS);
    }

    if (!repeatMoves()) return false;
    delay(1000);
  }
  return true;
}

// Players take turns to repeat the pattern and add one move.
// Returns true if they fill the whole pattern without a mistake.
bool playBattle() {
  moveCount = 0;

  while (moveCount < MAX_MOVES) {
    byte button = getMove();
    if (button == NONE) return false;
    moves[moveCount++] = button;

    if (!repeatMoves()) return false;
    delay(100);
  }
  return true;
}

// ---------- Hidden song ----------

void playSong() {
  const int D4 = 294, E4 = 330, G4 = 392, A4 = 440, C5 = 523, REST = 0;
  const int melody[] = {
    G4, A4, REST, C5, REST, REST, G4, REST, REST, REST,
    E4, REST, D4, E4, G4, REST,
    D4, E4, REST, G4, REST, REST,
    D4, REST, E4, REST, G4, REST, A4, REST, C5, REST
  };
  const byte noteCount = sizeof(melody) / sizeof(melody[0]);
  const int noteMs = 115;
  const int stepMs = 150;  // Longer than the note, so there is a gap between notes

  byte note = 0;
  do {
    setLEDs(1 << (note % COLOUR_COUNT));
    if (melody[note] != REST) tone(BUZZER_2, melody[note], noteMs);
    note = (note + 1) % noteCount;
  } while (waitForPress(stepMs) == NONE);

  noTone(BUZZER_2);
  buzzerOff();
  setLEDs(NONE);
  waitForRelease();
}

// ---------- Arduino ----------

void setup() {
  for (byte i = 0; i < COLOUR_COUNT; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
  }
  pinMode(BUZZER_1, OUTPUT);
  pinMode(BUZZER_2, OUTPUT);

  byte held = readButton();
  if (held == GREEN || held == YELLOW) {
    playColour(held);
    setLEDs(ALL & ~held);
    waitForRelease();
    setLEDs(NONE);
  }

  if (held == GREEN) battleMode = true;
  if (held == YELLOW) {
    delay(1000);
    playSong();
  }

  playWinner();
}

void loop() {
  waitForPlayer();

  setLEDs(ALL);
  delay(1000);
  setLEDs(NONE);
  delay(250);

  bool won = battleMode ? playBattle() : playMemory();
  if (won) {
    playWinner();
  } else {
    playLoser();
  }
}
