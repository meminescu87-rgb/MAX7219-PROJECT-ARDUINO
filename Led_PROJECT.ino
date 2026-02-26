#include <MD_MAX72xx.h>
#include <SPI.h>

#define HARDWARE_TYPE MD_MAX72XX::FC16_HW
#define MAX_DEVICES 4
#define CS_PIN 10

MD_MAX72XX mx = MD_MAX72XX(HARDWARE_TYPE, CS_PIN, MAX_DEVICES);

#define WIDTH 8
#define HEIGHT 32

int joyX = A0;   // stânga/dreapta
int joyY = A1;   // drop rapid
int joyBtn = 2;  // rotire

unsigned long dropTimer = 0;
int dropInterval = 400;
int score = 0;

// arena verticală
byte arena[HEIGHT][WIDTH];

// toate piesele Tetris (4x4)
const byte PIECES[7][4][4] = {
  {{0,0,0,0},{1,1,1,1},{0,0,0,0},{0,0,0,0}}, // I
  {{0,1,1,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}, // O
  {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // T
  {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // L
  {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}, // J
  {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}}, // S
  {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}}  // Z
};

// piesa curenta
byte currentPiece[4][4];
int pieceX = 2, pieceY = 0;
int pieceType, rotation = 0;

// pentru redraw piesa veche
int lastPieceX = -1, lastPieceY = -1;

// debounce rotire
unsigned long lastRotate = 0;
const int rotateDelay = 200; // ms

void setup() {
  mx.begin();
  mx.control(MD_MAX72XX::INTENSITY, 8);
  mx.clear();
  randomSeed(analogRead(0));

  pinMode(joyX, INPUT);
  pinMode(joyY, INPUT);
  pinMode(joyBtn, INPUT_PULLUP);

  spawnPiece();
}

void loop() {
  readJoystick();

  if (millis() - dropTimer > dropInterval) {
    pieceY++;
    if (collision()) {
      pieceY--;
      mergePiece();
      clearLines();
      spawnPiece();
    }
    dropTimer = millis();
  }

  draw();
}

// functie pixel vertical
void pixel(int x, int y, bool state) {
  int yMapped = HEIGHT - 1 - y; // invers Y: sus→jos
  if (x < 0 || x >= WIDTH || yMapped < 0 || yMapped >= HEIGHT) return;
  mx.setPoint(x, yMapped, state);
}

// calculeaza latimea reala a piesei
int pieceWidth() {
  int w = 0;
  for (int x=0; x<4; x++)
    for (int y=0; y<4; y++)
      if (currentPiece[y][x]) if (x+1 > w) w = x+1;
  return w;
}

// joystick stânga/dreapta + drop + rotire cu debounce
void readJoystick() {
  static unsigned long lastMove = 0;
  if (millis() - lastMove < 120) return;

  int xVal = analogRead(joyX);
  int yVal = analogRead(joyY);
  int btn = digitalRead(joyBtn);

  // stanga/dreapta corect
  if (xVal < 300) pieceX++;   
  if (xVal > 700) pieceX--;   
  if (yVal > 700) pieceY++;   

  // debounce rotire
  if (btn == LOW && millis() - lastRotate > rotateDelay) {
      rotatePiece();
      lastRotate = millis();
  }

  // limite X dinamice
  if (pieceX < 0) pieceX = 0;
  int w = pieceWidth();
  if (pieceX > WIDTH - w) pieceX = WIDTH - w;

  lastMove = millis();
}

// spawn piesa noua
void spawnPiece() {
  pieceType = random(0,7);
  rotation = 0;
  pieceX = 2;
  pieceY = 0;

  for (int y=0;y<4;y++)
    for (int x=0;x<4;x++)
      currentPiece[y][x] = PIECES[pieceType][y][x];

  lastPieceX = -1;
  lastPieceY = -1;

  if (collision()) { // game over
    for (int y=0;y<HEIGHT;y++)
      for (int x=0;x<WIDTH;x++)
        arena[y][x] = 0;
    score = 0;
  }
}

// coliziune piesa
bool collision() {
  for (int y=0;y<4;y++)
    for (int x=0;x<4;x++)
      if (currentPiece[y][x]) {
        int ax = pieceX + x;
        int ay = pieceY + y;
        if (ax<0 || ax>=WIDTH || ay>=HEIGHT) return true;
        if (arena[ay][ax]) return true;
      }
  return false;
}

// fixeaza piesa in arena
void mergePiece() {
  for (int y=0;y<4;y++)
    for (int x=0;x<4;x++)
      if (currentPiece[y][x]) arena[pieceY+y][pieceX+x] = 1;
}

// rotire piesa 90° cu stergere piesa veche
void rotatePiece() {
  // sterge piesa veche de pe ecran
  for(int y=0;y<4;y++)
    for(int x=0;x<4;x++)
      if(currentPiece[y][x])
        pixel(pieceX + x, pieceY + y, false);

  // roteste piesa
  byte temp[4][4];
  for (int y=0;y<4;y++)
    for (int x=0;x<4;x++)
      temp[x][3-y] = currentPiece[y][x];

  byte old[4][4];
  memcpy(old, currentPiece, 16);
  memcpy(currentPiece, temp, 16);

  if (collision()) memcpy(currentPiece, old, 16); // revenire daca blocheaza
}

// stergere linii complete
void clearLines() {
  for (int y=0;y<HEIGHT;y++) {
    bool full = true;
    for (int x=0;x<WIDTH;x++) if (!arena[y][x]) full=false;
    if (full) {
      for (int yy=y;yy>0;yy--)
        for (int x=0;x<WIDTH;x++)
          arena[yy][x] = arena[yy-1][x];
      for (int x=0;x<WIDTH;x++) arena[0][x]=0;
      score++;
    }
  }
}

// desenare piesa + arena fara flicker
void draw() {
  // sterge piesa veche
  if (lastPieceX != -1 && lastPieceY != -1) {
    for(int y=0;y<4;y++)
      for(int x=0;x<4;x++)
        if(currentPiece[y][x])
          pixel(lastPieceX+x, lastPieceY+y, false);
  }

  // deseneaza piesa curenta
  for(int y=0;y<4;y++)
    for(int x=0;x<4;x++)
      if(currentPiece[y][x])
        pixel(pieceX+x, pieceY+y, true);

  lastPieceX = pieceX;
  lastPieceY = pieceY;

  // arena ramane permanenta
  for(int y=0;y<HEIGHT;y++)
    for(int x=0;x<WIDTH;x++)
      if(arena[y][x])
        pixel(x,y,true);
}