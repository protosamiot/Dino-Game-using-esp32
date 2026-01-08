#include <Arduino.h>
#include <U8g2lib.h>

/* ---------- OLED ---------- */
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

/* ---------- JOYSTICK ---------- */
#define JOY_X 34
#define JOY_Y 35
#define JOY_SW 32

/* ---------- BUZZER ---------- */
#define BUZZER 25

/* ---------- GAME STATES ---------- */
#define GAME_START 0
#define GAME_PLAY  1
#define GAME_OVER  2

int gameState = GAME_START;

/* ---------- GAME VARS ---------- */
int dinoY = 0;              // Dino vertical position
int jumping = 0;            // 0 = not jumping, 1 = up, 2 = down
int cloudX = 128;
int obstacles[2] = {1, 4};
int obstX[2] = {128, 200};
bool scored[2] = {false, false}; // track if dino has passed cactus
int speed = 3;              // slower speed
int jumpSpeed = 4;          // slower jump
int score = 0;              // updated scoring variable
unsigned long startTime, curTime;
int lastBeep = 0;

/* ---------- BITMAPS ---------- */
static const unsigned char dinoJump[] PROGMEM = {
  0x00,0xFC,0x07,0x00,0xFE,0x07,0x00,0xEE,0x0F,0x00,0xFE,0x0F,
  0x00,0xFE,0x0F,0x00,0xFE,0x0F,0x00,0xFE,0x07,0x06,0xFF,0x03,
  0xC3,0xFF,0x00,0xE7,0xFF,0x00,0xFF,0xFF,0x00,0xFF,0xFF,0x00,
  0xFF,0x3F,0x00,0xFE,0x3F,0x00,0xFC,0x1F,0x00,0xF8,0x1F,0x00,
  0xF0,0x1F,0x00,0xF0,0x0E,0x00,0x60,0x0E,0x00,0xE0,0x0E,0x00,
  0xE0,0x1E,0x00,
};

static const unsigned char dinoRight[] PROGMEM = {
  0x00,0xFC,0x07,0x00,0xEE,0x07,0x00,0xE6,0x0F,0x00,0xFE,0x0F,
  0x00,0xFE,0x0F,0x00,0xFE,0x0F,0x00,0x7C,0x00,0x06,0xFF,0x03,
  0xC3,0xFF,0x00,0xE7,0xFF,0x00,0xFF,0xFF,0x00,0xFF,0xFF,0x00,
  0xFF,0x3F,0x00,0xFE,0x3F,0x00,0xFC,0x1F,0x00,0xF8,0x1F,0x00,
  0xF0,0x1F,0x00,0xF0,0x0F,0x00,0xE0,0x0E,0x00,0x00,0x0E,0x00,
  0x00,0x1E,0x00,
};

static const unsigned char dinoBlah[] PROGMEM = {
  0x00,0xFC,0x07,0x00,0xFE,0x07,0x00,0xC6,0x0F,0x00,0xC6,0x0F,
  0x00,0xCE,0x0F,0x00,0xFE,0x0F,0x06,0xFF,0x03,
  0x87,0x7F,0x00,0xE7,0xFF,0x00,0xFF,0xFF,0x00,0xFF,0xFF,0x00,
  0xFF,0x3F,0x00,0xFE,0x3F,0x00,0xFC,0x1F,0x00,0xF8,0x1F,0x00,
  0xF0,0x1F,0x00,0xF0,0x0E,0x00,0x60,0x0E,0x00,0x60,0x0E,0x00,
  0xE0,0x1E,0x00,
};

static const unsigned char cloud[] PROGMEM = {
  0x00,0x00,0xC0,0x00,0x00,0x00,0x00,0xBE,0x03,0x00,0x00,0x00,
  0x03,0x06,0x00,0x00,0x80,0x01,0x04,0x00,0x00,0x40,0x00,0x1C,
  0x00,0x00,0x40,0x00,0xE4,0x03,0x00,0x18,0x00,0x00,0x02,0xE0,
  0x0F,0x00,0x00,0x0E,0x30,0x00,0x00,0x00,0x10,0x10,0x00,0x00,
  0x00,0x20,0x12,0x00,0x00,0x00,0x40,0x03,0xFF,0xFF,0xFF,0x7F,
};

static const unsigned char oneCactus[] PROGMEM = {
  0x30,0x00,0x78,0x00,0x78,0x00,0x78,0x00,0x78,0x01,0xFB,0x03,
  0xFF,0x03,0xFF,0x03,0xFF,0x03,0xFF,0x03,0xFF,0x03,0xFF,0x01,
  0xFE,0x00,0x78,0x00,0x78,0x00,0x78,0x00,0x78,0x00,0x78,0x00,
  0x78,0x00,0x00,0x00,
};

/* ---------- SETUP ---------- */
void setup() {
  pinMode(JOY_SW, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);

  oled.begin();
  oled.setFont(u8g2_font_6x10_tf);

  startTime = millis();
  randomSeed(analogRead(0));
}

/* ---------- LOOP ---------- */
void loop() {
  curTime = millis();

  int joyY = analogRead(JOY_Y);
  bool btn = digitalRead(JOY_SW) == LOW;

  if (gameState == GAME_START) {
    drawStart();
    if (btn) resetGame();
  } else if (gameState == GAME_PLAY) {
    // Jump only on joystick up
    if (joyY < 1200 && jumping == 0) {
      jumping = 1;
      tone(BUZZER, 700, 100);
    }
    moveDino();
    moveCloud();
    moveObstacles();
    checkCollision();
    drawGame();
  } else if (gameState == GAME_OVER) {
    drawGameOver();
    if (btn) resetGame();
  }

  delay(30); // frame control
}

/* ---------- GAME FUNCTIONS ---------- */
void moveDino() {
  if (jumping == 1) {
    dinoY += jumpSpeed;
    if (dinoY > 28) jumping = 2;
  } else if (jumping == 2) {
    dinoY -= jumpSpeed;
    if (dinoY <= 0) {
      jumping = 0;
      dinoY = 0;
    }
  }
}

void moveCloud() {
  cloudX--;
  if (cloudX < -39) cloudX = 128;
}

void moveObstacles() {
  for (int i = 0; i < 2; i++) {
    obstX[i] -= speed;

    // Reset the scored flag when the cactus reappears
    if (obstX[i] < -20) {
      obstX[i] = 128 + random(30, 100); // random spacing
      obstacles[i] = 1; // placeholder cactus type
      scored[i] = false; // ready to score again
    }

    // Increase score only when dino jumps over cactus
    if (!scored[i] && obstX[i] < 6 && dinoY >= 12) {
      scored[i] = true;
      score++; // increment score
      tone(BUZZER, 1000, 50); // optional beep for scoring
    }
  }
}

void checkCollision() {
  for (int i = 0; i < 2; i++) {
    if (obstX[i] < 18 && obstX[i] > 6 && dinoY < 12) {
      gameState = GAME_OVER;
      tone(BUZZER, 125, 100);
      delay(150);
      tone(BUZZER, 125, 100);
    }
  }
}

/* ---------- DRAW ---------- */
void drawGame() {
  oled.clearBuffer();

  // Dino
  if (gameState == GAME_OVER) oled.drawXBMP(0, 43 - dinoY, 20, 21, dinoBlah);
  else if (jumping) oled.drawXBMP(0, 43 - dinoY, 20, 21, dinoJump);
  else oled.drawXBMP(0, 43, 20, 21, dinoRight);

  // Cloud
  oled.drawXBMP(cloudX, 5, 39, 12, cloud);

  // Obstacles
  for (int i = 0; i < 2; i++) {
    oled.drawXBMP(obstX[i], 52, 6, 12, oneCactus);
  }

  // Score
  oled.setCursor(90, 10);
  oled.print("S:");
  oled.print(score);

  oled.sendBuffer();
}

void drawStart() {
  oled.clearBuffer();
  oled.drawStr(0, 10, "Welcome to");
  oled.drawStr(10, 30, "Dino!!");
  oled.drawStr(0, 50, "Push joystick up to start");
  oled.sendBuffer();
}

void drawGameOver() {
  oled.clearBuffer();
  oled.drawStr(14, 12, "GAME OVER");
  oled.drawXBMP(0, 43 - dinoY, 20, 21, dinoBlah);
  oled.sendBuffer();
}

void resetGame() {
  gameState = GAME_PLAY;
  dinoY = 0;
  jumping = 0;
  cloudX = 128;
  obstX[0] = 128;
  obstX[1] = 200;
  obstacles[0] = 1;
  obstacles[1] = 4;
  scored[0] = false;
  scored[1] = false;
  score = 0; // reset score
  startTime = millis();
  lastBeep = 0;
}