#include "vex.h"

using namespace vex;

// ---------------- DEVICE SETUP ----------------
brain Brain;
controller Controller1(primary);

// ---------------- SCREEN LAYOUT ----------------
// |  ROAD  | RIGHT HUD |
// 0      320 320     480
// Left grass: 0..(-1) — none needed, road starts at 0
// Road:  x=0..319  (320px wide, more room to dodge)
// HUD:   x=320..479 (160px wide panel on the RIGHT)

const int SCREEN_W    = 480;
const int SCREEN_H    = 240;
const int ROAD_LEFT   = 0;
const int ROAD_RIGHT  = 320;
const int HUD_X       = 320;
const int HUD_W       = 160;
const int CAR_W       = 20;
const int CAR_H       = 30;

// =========================================================
//  SCROLLING TERRAIN  (grass on right side of road only,
//  left edge of road is screen edge)
//  We add a narrow left shoulder inside the road for trees
// =========================================================

// Two columns of trees: left shoulder (narrow) and right grass
const int NUM_TREES = 5;
struct BgTree { int x, y, h; };
BgTree leftTrees[NUM_TREES];   // inside road left edge 0..20
BgTree rightTrees[NUM_TREES];  // right grass 325..470

const int NUM_POSTS = 10;
struct Post { int x, y; };
Post rightPosts[NUM_POSTS];    // right shoulder only (left has no shoulder)

const int NUM_ROCKS = 4;
struct Rock { int x, y, r; };
Rock rightRocks[NUM_ROCKS];

// Road dash
int dashOffset  = 0;

// Scroll speed (visual speed) — tied to difficulty
int scrollSpeed = 4;

// =========================================================
//  ENEMY
// =========================================================
struct EnemyCar {
  int  x, y, speed, dir;
  bool active, isFast;
};

// =========================================================
//  GAME STATE
// =========================================================
struct GameState {
  int playerX, playerY;
  EnemyCar enemies[10];
  bool gameOver;
  int  gameTime, secondsSurvived, stamps;
  int  spawnRate, maxEnemies, laneBlockTimer;
};
GameState G;

// =========================================================
//  RESET
// =========================================================
void resetGame() {
  G.playerX         = (ROAD_LEFT + ROAD_RIGHT) / 2 - CAR_W / 2;
  G.playerY         = 190;
  G.gameOver        = false;
  G.gameTime        = 0;
  G.secondsSurvived = 0;
  G.stamps          = 0;
  G.spawnRate       = 20;
  G.maxEnemies      = 5;
  G.laneBlockTimer  = 0;
  scrollSpeed       = 4;
  dashOffset        = 0;
  for (int i = 0; i < 10; i++)
    G.enemies[i] = {0, 0, 2, 0, false, false};
}

void initTerrain() {
  for (int i = 0; i < NUM_TREES; i++) {
    // Left shoulder trees (thin strip 2..18)
    leftTrees[i].x = rand() % 16 + 2;
    leftTrees[i].y = rand() % SCREEN_H;
    leftTrees[i].h = 16 + rand() % 12;
    // Right grass trees (330..465)
    rightTrees[i].x = rand() % 130 + ROAD_RIGHT + 10;
    rightTrees[i].y = rand() % SCREEN_H;
    rightTrees[i].h = 18 + rand() % 14;
  }
  for (int i = 0; i < NUM_POSTS; i++) {
    rightPosts[i].x = ROAD_RIGHT + 4;
    rightPosts[i].y = i * (SCREEN_H / NUM_POSTS);
  }
  for (int i = 0; i < NUM_ROCKS; i++) {
    rightRocks[i].x = rand() % 100 + ROAD_RIGHT + 15;
    rightRocks[i].y = rand() % SCREEN_H;
    rightRocks[i].r = 4 + rand() % 6;
  }
}

// =========================================================
//  UPDATE TERRAIN
// =========================================================
void updateTerrain() {
  int treeSpd = (scrollSpeed * 2) / 5;
  if (treeSpd < 1) treeSpd = 1;
  for (int i = 0; i < NUM_TREES; i++) {
    leftTrees[i].y += treeSpd;
    if (leftTrees[i].y > SCREEN_H + 20) {
      leftTrees[i].y = -20;
      leftTrees[i].x = rand() % 16 + 2;
      leftTrees[i].h = 16 + rand() % 12;
    }
    rightTrees[i].y += treeSpd;
    if (rightTrees[i].y > SCREEN_H + 20) {
      rightTrees[i].y = -20;
      rightTrees[i].x = rand() % 130 + ROAD_RIGHT + 10;
      rightTrees[i].h = 18 + rand() % 14;
    }
  }

  int postSpd = (scrollSpeed * 7) / 10;
  if (postSpd < 1) postSpd = 1;
  for (int i = 0; i < NUM_POSTS; i++) {
    rightPosts[i].y += postSpd;
    if (rightPosts[i].y > SCREEN_H + 10) rightPosts[i].y = -10;
  }

  dashOffset += scrollSpeed;
  if (dashOffset >= 30) dashOffset -= 30;

  int rockSpd = (scrollSpeed * 55) / 100;
  if (rockSpd < 1) rockSpd = 1;
  for (int i = 0; i < NUM_ROCKS; i++) {
    rightRocks[i].y += rockSpd;
    if (rightRocks[i].y > SCREEN_H + 10) {
      rightRocks[i].y = -10;
      rightRocks[i].x = rand() % 100 + ROAD_RIGHT + 15;
      rightRocks[i].r = 4 + rand() % 6;
    }
  }
}

// =========================================================
//  DRAW TERRAIN  — no clearScreen, draw every pixel
// =========================================================
void drawTerrain() {
  // Road surface (fills entire left area)
  Brain.Screen.setFillColor(color(70, 70, 70));
  Brain.Screen.setPenColor(color(70, 70, 70));
  Brain.Screen.drawRectangle(ROAD_LEFT, 0, ROAD_RIGHT - ROAD_LEFT, SCREEN_H);

  // Right grass strip (between road and HUD)
  Brain.Screen.setFillColor(color(34, 110, 34));
  Brain.Screen.setPenColor(color(34, 110, 34));
  Brain.Screen.drawRectangle(ROAD_RIGHT, 0, HUD_X - ROAD_RIGHT, SCREEN_H);
  // (ROAD_RIGHT == HUD_X so this is 0px — HUD covers it. Kept for clarity.)

  // Left shoulder tint — subtle darker strip
  Brain.Screen.setFillColor(color(55, 55, 55));
  Brain.Screen.setPenColor(color(55, 55, 55));
  Brain.Screen.drawRectangle(0, 0, 22, SCREEN_H);

  // Left shoulder trees
  for (int i = 0; i < NUM_TREES; i++) {
    int tx = leftTrees[i].x, ty = leftTrees[i].y, th = leftTrees[i].h;
    Brain.Screen.setFillColor(color(70, 40, 10));
    Brain.Screen.setPenColor(color(70, 40, 10));
    Brain.Screen.drawRectangle(tx - 1, ty, 3, th / 3);
    Brain.Screen.setFillColor(color(15, 70, 15));
    Brain.Screen.setPenColor(color(15, 70, 15));
    Brain.Screen.drawCircle(tx, ty - th / 2, th / 2);
  }

  // Right trees
  for (int i = 0; i < NUM_TREES; i++) {
    int tx = rightTrees[i].x, ty = rightTrees[i].y, th = rightTrees[i].h;
    Brain.Screen.setFillColor(color(90, 55, 20));
    Brain.Screen.setPenColor(color(90, 55, 20));
    Brain.Screen.drawRectangle(tx - 2, ty, 4, th / 3);
    Brain.Screen.setFillColor(color(20, 90, 20));
    Brain.Screen.setPenColor(color(20, 90, 20));
    Brain.Screen.drawCircle(tx, ty - th / 2, th / 2);
  }

  // Right rocks/bushes
  for (int i = 0; i < NUM_ROCKS; i++) {
    Brain.Screen.setFillColor(color(90, 130, 50));
    Brain.Screen.setPenColor(color(60, 90, 30));
    Brain.Screen.drawCircle(rightRocks[i].x, rightRocks[i].y, rightRocks[i].r);
  }

  // Right fence posts
  for (int i = 0; i < NUM_POSTS; i++) {
    Brain.Screen.setFillColor(color(210, 200, 170));
    Brain.Screen.setPenColor(color(160, 150, 120));
    Brain.Screen.drawRectangle(rightPosts[i].x, rightPosts[i].y, 5, 14);
  }

  // Road right edge line
  Brain.Screen.setPenColor(color::white);
  Brain.Screen.setPenWidth(3);
  Brain.Screen.drawLine(ROAD_RIGHT - 1, 0, ROAD_RIGHT - 1, SCREEN_H);
  Brain.Screen.setPenWidth(1);

  // Scrolling centre dashes (road is 320px wide, centre = 160)
  Brain.Screen.setPenColor(color(220, 220, 220));
  for (int y = dashOffset - 30; y < SCREEN_H; y += 30)
    Brain.Screen.drawLine(160, y, 160, y + 14);

  // Second lane divider at x=106 and x=213 for 3-lane feel
  Brain.Screen.setPenColor(color(180, 180, 180));
  for (int y = dashOffset - 30; y < SCREEN_H; y += 30) {
    Brain.Screen.drawLine(106, y, 106, y + 10);
    Brain.Screen.drawLine(213, y, 213, y + 10);
  }
}

// =========================================================
//  PLAYER
// =========================================================
void drawPlayer() {
  int px = G.playerX, py = G.playerY;
  // Shadow
  Brain.Screen.setFillColor(color(40, 40, 40));
  Brain.Screen.setPenColor(color(40, 40, 40));
  Brain.Screen.drawRectangle(px + 3, py + CAR_H - 3, CAR_W - 3, 4);
  // Body
  Brain.Screen.setFillColor(color(0, 110, 255));
  Brain.Screen.setPenColor(color(0, 60, 180));
  Brain.Screen.drawRectangle(px, py, CAR_W, CAR_H);
  // Windshield
  Brain.Screen.setFillColor(color(170, 215, 255));
  Brain.Screen.setPenColor(color(130, 175, 220));
  Brain.Screen.drawRectangle(px + 3, py + 4, CAR_W - 6, 9);
  // Headlights
  Brain.Screen.setFillColor(color(255, 255, 180));
  Brain.Screen.setPenColor(color(200, 200, 100));
  Brain.Screen.drawRectangle(px + 2,         py, 4, 3);
  Brain.Screen.drawRectangle(px + CAR_W - 6, py, 4, 3);
}

// =========================================================
//  ENEMIES
// =========================================================
void spawnOneAt(int x, bool fast) {
  for (int i = 0; i < 10; i++) {
    if (!G.enemies[i].active) {
      G.enemies[i].x      = x;
      G.enemies[i].y      = -CAR_H;
      G.enemies[i].isFast = fast;
      if (fast) {
        G.enemies[i].speed = 6 + (G.secondsSurvived / 6);
        G.enemies[i].dir   = (rand() % 3) - 1;
      } else {
        G.enemies[i].speed = 3 + (G.secondsSurvived / 6);
        G.enemies[i].dir   = (rand() % 10 < 7) ? ((rand() % 2 == 0) ? -1 : 1) : 0;
      }
      G.enemies[i].active = true;
      break;
    }
  }
}

void spawnEnemy() {
  int activeCount = 0;
  for (int i = 0; i < 10; i++)
    if (G.enemies[i].active) activeCount++;
  if (activeCount >= G.maxEnemies) return;

  int  x    = rand() % (ROAD_RIGHT - ROAD_LEFT - CAR_W - 24) + ROAD_LEFT + 24;
  bool fast = (rand() % 4 == 0);
  spawnOneAt(x, fast);

  G.laneBlockTimer++;
  if (G.laneBlockTimer >= 6 && activeCount + 2 <= G.maxEnemies) {
    G.laneBlockTimer = 0;
    int x2 = x + CAR_W + 4;
    if (x2 + CAR_W <= ROAD_RIGHT - 2)
      spawnOneAt(x2, false);
  }
}

void updateEnemies() {
  for (int i = 0; i < 10; i++) {
    if (!G.enemies[i].active) continue;
    G.enemies[i].y += G.enemies[i].speed;
    G.enemies[i].x += G.enemies[i].dir;
    if (G.enemies[i].x <= ROAD_LEFT + 22 || G.enemies[i].x >= ROAD_RIGHT - CAR_W - 2)
      G.enemies[i].dir *= -1;
    if (G.enemies[i].y > SCREEN_H)
      G.enemies[i].active = false;
    bool hitX = G.playerX < G.enemies[i].x + CAR_W && G.playerX + CAR_W > G.enemies[i].x;
    bool hitY = G.playerY < G.enemies[i].y + CAR_H && G.playerY + CAR_H > G.enemies[i].y;
    if (hitX && hitY) G.gameOver = true;
  }
}

void drawEnemies() {
  for (int i = 0; i < 10; i++) {
    if (!G.enemies[i].active) continue;
    int ex = G.enemies[i].x, ey = G.enemies[i].y;
    // Shadow
    Brain.Screen.setFillColor(color(40, 40, 40));
    Brain.Screen.setPenColor(color(40, 40, 40));
    Brain.Screen.drawRectangle(ex + 3, ey + CAR_H - 3, CAR_W - 3, 4);
    // Body
    if (G.enemies[i].isFast) {
      Brain.Screen.setFillColor(color(255, 140, 0));
      Brain.Screen.setPenColor(color(180, 90, 0));
    } else {
      Brain.Screen.setFillColor(color(210, 30, 30));
      Brain.Screen.setPenColor(color(140, 20, 20));
    }
    Brain.Screen.drawRectangle(ex, ey, CAR_W, CAR_H);
    // Windshield
    Brain.Screen.setFillColor(color(255, 200, 180));
    Brain.Screen.setPenColor(color(200, 150, 130));
    Brain.Screen.drawRectangle(ex + 3, ey + 4, CAR_W - 6, 9);
    // Tail-lights
    Brain.Screen.setFillColor(color(255, 60, 60));
    Brain.Screen.setPenColor(color(200, 30, 30));
    Brain.Screen.drawRectangle(ex + 2,         ey + CAR_H - 4, 4, 3);
    Brain.Screen.drawRectangle(ex + CAR_W - 6, ey + CAR_H - 4, 4, 3);
  }
}

// =========================================================
//  INPUT
// =========================================================
void handleInput() {
  int axis = Controller1.Axis4.position();
  int spd  = 7;
  if      (axis >  20) G.playerX += spd;
  else if (axis < -20) G.playerX -= spd;
  if (Controller1.ButtonLeft.pressing())  G.playerX -= spd;
  if (Controller1.ButtonRight.pressing()) G.playerX += spd;
  if (G.playerX < ROAD_LEFT + 24)        G.playerX = ROAD_LEFT + 24;
  if (G.playerX > ROAD_RIGHT - CAR_W - 2) G.playerX = ROAD_RIGHT - CAR_W - 2;
}

// =========================================================
//  BEAUTIFUL RIGHT-SIDE HUD
//  Panel at x=320..479, full height 240px
// =========================================================

// Helper: draw a filled rounded-looking label bar
void hudBar(int y, int h, int r, int g2, int b) {
  Brain.Screen.setFillColor(color(r, g2, b));
  Brain.Screen.setPenColor(color(r, g2, b));
  Brain.Screen.drawRectangle(HUD_X + 8, y, HUD_W - 16, h);
}

// Helper: draw a thin separator line
void hudSep(int y) {
  Brain.Screen.setPenColor(color(50, 60, 80));
  Brain.Screen.drawLine(HUD_X + 8, y, HUD_X + HUD_W - 8, y);
}

// Helper: draw a small icon circle
void hudDot(int cx, int cy, int r2, int ir, int ig, int ib) {
  Brain.Screen.setFillColor(color(ir, ig, ib));
  Brain.Screen.setPenColor(color(ir / 2, ig / 2, ib / 2));
  Brain.Screen.drawCircle(cx, cy, r2);
}

void drawHUD() {
  // ── Background panel ──
  Brain.Screen.setFillColor(color(12, 18, 35));
  Brain.Screen.setPenColor(color(12, 18, 35));
  Brain.Screen.drawRectangle(HUD_X, 0, HUD_W, SCREEN_H);

  // Left accent border
  Brain.Screen.setFillColor(color(0, 180, 255));
  Brain.Screen.setPenColor(color(0, 180, 255));
  Brain.Screen.drawRectangle(HUD_X, 0, 3, SCREEN_H);

  // ── Title bar ──
  hudBar(0, 22, 0, 80, 160);
  Brain.Screen.setPenColor(color::white);
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 18, 16, "ROAD DASH");

  hudSep(24);

  // ── TIME block ──
  Brain.Screen.setPenColor(color(0, 200, 255));
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 10, 42, "TIME");
  // clock icon dots
  hudDot(HUD_X + HUD_W - 18, 36, 5, 0, 160, 210);

  Brain.Screen.setPenColor(color::white);
  Brain.Screen.setFont(mono20);
  Brain.Screen.printAt(HUD_X + 10, 62, "%3d s", G.secondsSurvived);

  hudSep(70);

  // ── SPEED block ──
  Brain.Screen.setPenColor(color(255, 200, 0));
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 10, 85, "SPEED");
  // Speed bar (visual fill)
  int barW = HUD_W - 20;
  int fill  = (scrollSpeed * barW) / 14;  // max speed 14
  Brain.Screen.setFillColor(color(40, 40, 60));
  Brain.Screen.setPenColor(color(40, 40, 60));
  Brain.Screen.drawRectangle(HUD_X + 10, 88, barW, 8);
  // Colour changes red as speed increases
  int sr = 80 + (scrollSpeed * 12);
  int sg = 200 - (scrollSpeed * 10);
  if (sr > 255) sr = 255;
  if (sg < 20)  sg = 20;
  Brain.Screen.setFillColor(color(sr, sg, 20));
  Brain.Screen.setPenColor(color(sr, sg, 20));
  Brain.Screen.drawRectangle(HUD_X + 10, 88, fill, 8);

  Brain.Screen.setPenColor(color::white);
  Brain.Screen.setFont(mono20);
  Brain.Screen.printAt(HUD_X + 10, 112, "LVL %2d", scrollSpeed);

  hudSep(118);

  // ── CARS block ──
  Brain.Screen.setPenColor(color(255, 100, 100));
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 10, 132, "ENEMIES");
  // Small car icons
  for (int i = 0; i < G.maxEnemies && i < 8; i++) {
    int cx = HUD_X + 10 + i * 18;
    int cy = 143;
    Brain.Screen.setFillColor(color(200, 30, 30));
    Brain.Screen.setPenColor(color(140, 20, 20));
    Brain.Screen.drawRectangle(cx, cy, 12, 16);
    Brain.Screen.setFillColor(color(255, 180, 160));
    Brain.Screen.setPenColor(color(255, 180, 160));
    Brain.Screen.drawRectangle(cx + 2, cy + 3, 8, 5);
  }

  hudSep(163);

  // ── STAMPS block ──
  Brain.Screen.setPenColor(color(255, 215, 0));
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 10, 178, "STAMPS");

  // Gold coin row with shine dot
  for (int i = 0; i < G.stamps && i < 6; i++) {
    int cx = HUD_X + 18 + i * 22;
    int cy = 196;
    hudDot(cx,     cy, 9, 200, 160, 0);   // outer ring
    hudDot(cx,     cy, 6, 255, 215, 0);   // gold fill
    hudDot(cx - 2, cy - 2, 2, 255, 255, 180); // shine
  }
  if (G.stamps == 0) {
    Brain.Screen.setPenColor(color(60, 70, 90));
    Brain.Screen.setFont(mono15);
    Brain.Screen.printAt(HUD_X + 10, 198, "none yet");
  }

  hudSep(210);

  // ── Bottom tip ──
  Brain.Screen.setPenColor(color(60, 80, 110));
  Brain.Screen.setFont(mono15);
  Brain.Screen.printAt(HUD_X + 6, 225, "30s = 1 stamp");
}

// =========================================================
//  GAME OVER
// =========================================================
void showGameOver() {
  // Dark overlay — draw without clearScreen to avoid flicker
  Brain.Screen.setFillColor(color(10, 10, 20));
  Brain.Screen.setPenColor(color(10, 10, 20));
  Brain.Screen.drawRectangle(0, 0, SCREEN_W, SCREEN_H);

  // Red title
  Brain.Screen.setPenColor(color(230, 40, 40));
  Brain.Screen.setFont(mono30);
  Brain.Screen.printAt(60, 50, "GAME OVER");

  // Divider
  Brain.Screen.setPenColor(color(60, 60, 100));
  Brain.Screen.drawLine(40, 58, 400, 58);

  // Stats
  Brain.Screen.setPenColor(color(180, 220, 255));
  Brain.Screen.setFont(mono20);
  Brain.Screen.printAt(60, 90,  "Time:   %d seconds", G.secondsSurvived);
  Brain.Screen.printAt(60, 115, "Speed:  level %d",   scrollSpeed);
  Brain.Screen.printAt(60, 140, "Stamp(s): %d",          G.stamps);

  // Stamp coins
  for (int i = 0; i < G.stamps && i < 10; i++) {
    int cx = 65 + i * 22;
    Brain.Screen.setFillColor(color(255, 215, 0));
    Brain.Screen.setPenColor(color(180, 140, 0));
    Brain.Screen.drawCircle(cx, 168, 8);
  }

  // Green restart button look
  Brain.Screen.setFillColor(color(20, 130, 20));
  Brain.Screen.setPenColor(color(40, 200, 40));
  Brain.Screen.drawRectangle(120, 192, 220, 32);
  Brain.Screen.setPenColor(color::white);
  Brain.Screen.setFont(mono20);
  Brain.Screen.printAt(138, 214, "Press A to retry");
}

// =========================================================
//  MAIN
// =========================================================
int main() {
  srand(Brain.Timer.time());

  while (true) {

    resetGame();
    initTerrain();

    // ── GAME LOOP ──
    while (!G.gameOver) {

      // Update logic first
      G.gameTime++;
      if (G.gameTime % 20 == 0) {
        G.secondsSurvived++;
        if (G.secondsSurvived % 30 == 0) G.stamps++;
        if (G.secondsSurvived % 6  == 0) {
          if (G.spawnRate > 6)    G.spawnRate -= 3;
          if (G.maxEnemies < 10)  G.maxEnemies++;
          if (scrollSpeed  < 14)  scrollSpeed++;
        }
      }
      if (G.spawnRate <= 10 && G.gameTime % 12 == 0) spawnEnemy();
      if (rand() % G.spawnRate == 0)                  spawnEnemy();

      updateTerrain();
      handleInput();
      updateEnemies();

      // ── DRAW everything (no clearScreen — each region redrawn fully) ──
      drawTerrain();   // covers x=0..319 completely
      drawEnemies();
      drawPlayer();
      drawHUD();       // covers x=320..479 completely

      task::sleep(50);
    }

    // ── GAME OVER ──
    showGameOver();
    while (!Controller1.ButtonA.pressing()) task::sleep(50);
    while ( Controller1.ButtonA.pressing()) task::sleep(50);
  }
}