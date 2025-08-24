#include <Arduino.h>
#include <TFT_eSPI.h>
#include <XboxSeriesXControllerESP32_asukiaaa.hpp>
#include <FS.h>
#include <SD.h>
#include <SPI.h>

// SD卡设置
#define DATA_FILE "/Tetris_record/record.txt"
#define SD_CS 5

// 全局对象声明
TFT_eSPI tft = TFT_eSPI();
XboxSeriesXControllerESP32_asukiaaa::Core xboxController("f4:6a:d7:47:dc:e7"); // 替换为你的手柄MAC

// 游戏配置（240x320屏幕）
#define BLOCK_SIZE 16
#define GRID_WIDTH 10
#define GRID_HEIGHT 18
#define SIDE_PANEL_WIDTH 80
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 320

// 颜色定义
#define BLACK 0x0000
#define WHITE 0xFFFF
#define RED 0xF800
#define GREEN 0x07E0
#define BLUE 0x001F
#define YELLOW 0xFFE0
#define CYAN 0x07FF
#define MAGENTA 0xF81F
#define ORANGE 0xFC00
#define GRAY 0x8410  // 用于边框的灰色

// 全局变量声明
uint8_t grid[GRID_HEIGHT][GRID_WIDTH] = {0};
int currentX, currentY;
int currentShape;
int currentRotation;
int nextShape;
unsigned long lastFallTime;
int fallSpeed = 1000;
int score = 0;
int topScore = 0; // 记录最高分
bool gameOver = false;
bool isfirst = 1; // 用于控制游戏开始时的首次绘制
bool isfirstStart = 1; // 用于控制游戏开始时的首次启动
bool gameStarted = false;  // 游戏是否已启动
bool gamePaused = false;   // 游戏是否已暂停
bool prevLeft = false, prevRight = false, prevUp = false, prevDown = false;
bool prevA = false, prevB = false;
bool prevStart = false;  // 记录Start键的上一状态
bool prevSelect = false; // 记录Select键的上一状态
unsigned long lastDrawTime = 0;
const int drawInterval = 50; // 限制最大帧率，减少闪烁


// 方块形状定义
const uint8_t shapes[7][4][4][4] = {
  // I
  {{{0,0,0,0}, {1,1,1,1}, {0,0,0,0}, {0,0,0,0}},
   {{0,0,1,0}, {0,0,1,0}, {0,0,1,0}, {0,0,1,0}},
   {{0,0,0,0}, {1,1,1,1}, {0,0,0,0}, {0,0,0,0}},
   {{0,0,1,0}, {0,0,1,0}, {0,0,1,0}, {0,0,1,0}}},
  // O
  {{{1,1,0,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}},
   {{1,1,0,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}},
   {{1,1,0,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}},
   {{1,1,0,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}}},
  // T
  {{{0,1,0,0}, {1,1,1,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,1,0,0}, {1,1,0,0}, {0,1,0,0}, {0,0,0,0}},
   {{0,0,0,0}, {1,1,1,0}, {0,1,0,0}, {0,0,0,0}},
   {{0,1,0,0}, {0,1,1,0}, {0,1,0,0}, {0,0,0,0}}},
  // S
  {{{0,1,1,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,1,0,0}, {0,1,1,0}, {0,0,1,0}, {0,0,0,0}},
   {{0,1,1,0}, {1,1,0,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,1,0,0}, {0,1,1,0}, {0,0,1,0}, {0,0,0,0}}},
  // Z
  {{{1,1,0,0}, {0,1,1,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,0,1,0}, {0,1,1,0}, {0,1,0,0}, {0,0,0,0}},
   {{1,1,0,0}, {0,1,1,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,0,1,0}, {0,1,1,0}, {0,1,0,0}, {0,0,0,0}}},
  // J
  {{{1,0,0,0}, {1,1,1,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,1,1,0}, {0,1,0,0}, {0,1,0,0}, {0,0,0,0}},
   {{0,0,0,0}, {1,1,1,0}, {0,0,1,0}, {0,0,0,0}},
   {{0,1,0,0}, {0,1,0,0}, {1,1,0,0}, {0,0,0,0}}},
  // L
  {{{0,0,1,0}, {1,1,1,0}, {0,0,0,0}, {0,0,0,0}},
   {{0,1,0,0}, {0,1,0,0}, {0,1,1,0}, {0,0,0,0}},
   {{0,0,0,0}, {1,1,1,0}, {1,0,0,0}, {0,0,0,0}},
   {{1,1,0,0}, {0,1,0,0}, {0,1,0,0}, {0,0,0,0}}}};

const uint16_t colors[8] = {BLACK, CYAN, BLUE, ORANGE, YELLOW, GREEN, MAGENTA, RED};

// 函数声明
void handleXboxInput();
void newGame();
void spawnBlock();
bool checkCollision(int x, int y, int shape, int rotation);
bool moveBlock(int dx, int dy);
void rotateBlock();
void lockBlock();
void clearLines();
void drawBlock(int x, int y, uint16_t color, bool forceRedraw = false);
void drawSidePanel(bool forceRedraw = false);
void drawGame(bool forceRedraw = false);
void drawGameOverScreen();
void drawGridLines(bool forceRedraw = false);
void drawStartScreen();
void togglePause();
void drawPauseScreen();
void returnToStartScreen(); // 新增：返回开始界面函数
int readNumberFromSD();
void writeNumberToSD(int);
void clearLines_shake();
void gameOver_shake();
void vibrate(int motor, int power, int duration);


// 主函数实现
void setup() {
  Serial.begin(115200);
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(BLACK);
  tft.setTextWrap(false); // 禁止文本自动换行
  if (SD.begin(SD_CS)) {
    Serial.println("SD卡挂载成功");
    topScore = readNumberFromSD(); // 读取最高分
  }
  Serial.println("Starting Xbox controller...");
  xboxController.begin();
  // 开机不自动启动游戏，仅显示启动画面
  drawStartScreen();
}

void loop() {
  xboxController.onLoop();
  
  // 处理手柄连接状态
  if (!xboxController.isConnected()) {
    static unsigned long lastConnMsgTime = 0;
    if (millis() - lastConnMsgTime > 1000) {
      tft.fillScreen(BLACK);
      tft.setTextColor(RED, BLACK);
      tft.setTextSize(1);
      tft.setCursor(10, SCREEN_HEIGHT/2 - 10);
      tft.print("Connecting Xbox...");
      tft.setTextSize(1);
      tft.setCursor(10, SCREEN_HEIGHT/2 + 10);
      tft.print("Please connect controller");
      lastConnMsgTime = millis();
    }
    return;
  }
  
  // 处理游戏启动逻辑：检测到Start键输入则启动游戏
  if (!gameStarted) {
    // 检测Start键输入（边沿触发，只响应按下动作）
    if (xboxController.xboxNotif.btnStart && !prevStart) {
      newGame();  // 按下Start键时启动游戏
      gameStarted = true;
      gamePaused = false; // 确保游戏开始时不是暂停状态
      prevStart = true;
    } else if (!xboxController.xboxNotif.btnStart) {
      prevStart = false;  // 更新Start键状态
    }
    // 未检测到有效输入，保持显示启动画面
    if (isfirstStart) {
      isfirstStart = 0; // 确保只绘制一次启动画面
      drawStartScreen();
    }
    return;
  }
  
  // 游戏已启动，处理正常游戏逻辑
  handleXboxInput();
  
  if (!gameOver && !gamePaused) {
    isfirst = 1;
    // 自动下落逻辑
    if (millis() - lastFallTime > fallSpeed) {
      if (!moveBlock(0, 1)) {
        lockBlock();
        clearLines();
        spawnBlock();
      }
      lastFallTime = millis();
    }
    
    // 控制绘制频率，减少闪烁
    if (millis() - lastDrawTime > drawInterval) {
      drawGame();
      lastDrawTime = millis();
    }
  } else if (gameOver) {
    if (isfirst){
      drawGameOverScreen();
    }
    isfirst = 0;
  } else if (gamePaused) {
    // 游戏暂停时，只绘制暂停画面
    if (isfirst) {
      drawPauseScreen();
      isfirst = 0;
    }
  }
  
  delay(10);
}

// 新增：返回开始界面函数
void returnToStartScreen() {
  gameStarted = false;
  gameOver = false;
  gamePaused = false;
  isfirstStart = 1; // 重新启用开始画面绘制
  tft.fillScreen(TFT_BLACK);// 清空屏幕
}

// 切换暂停状态
void togglePause() {
  gamePaused = !gamePaused;
  if (gamePaused) {
    isfirst = 1; // 需要绘制暂停画面
  } else {
    lastFallTime = millis(); // 恢复计时器
    isfirst = 1; // 需要重绘游戏画面
    drawGame(true); // 强制重绘游戏画面
  }
}

// 绘制暂停画面
void drawPauseScreen() {
  // 绘制半透明覆盖层
  tft.fillRect(0, SCREEN_HEIGHT/2 - 40, 240, 80, BLACK);
  tft.drawRect(0, SCREEN_HEIGHT/2 - 40, 240, 80, BLUE);
  
  // 绘制暂停文字
  tft.setTextColor(BLUE, BLACK);
  tft.setTextSize(2);
  int pauseX = (240 - strlen("PAUSED") * 12) / 2;
  tft.setCursor(pauseX, SCREEN_HEIGHT / 2 - 20);
  tft.print("PAUSED");
  
  tft.setTextColor(WHITE, BLACK);
  tft.setTextSize(1);
  int resumeX = (240 - strlen("Press START to resume") * 6) / 2;
  tft.setCursor(resumeX, SCREEN_HEIGHT / 2 + 10);
  tft.setTextColor(YELLOW, BLACK);
  tft.print("Press START to resume");
  
  // 新增：显示Select键返回开始界面提示
  //int selectX = (240 - strlen("Press SELECT to quit") * 6) / 2;
  //tft.setCursor(selectX, SCREEN_HEIGHT / 2 + 30);
  //tft.print("Press SELECT to quit");
}

// 绘制启动等待画面
void drawStartScreen() {
  static unsigned long lastDraw = 0;
  // 限制重绘频率，减少闪烁
  if (millis() - lastDraw < 500) return;
  
  tft.fillScreen(BLACK);
  tft.setTextColor(GREEN, BLACK);
  tft.setTextSize(2);
  int titleX = (SCREEN_WIDTH - strlen("TETRIS") * 12) / 2;
  tft.setCursor(titleX, SCREEN_HEIGHT/2 - 20);
  tft.print("TETRIS");
  
  tft.setTextColor(YELLOW, BLACK);
  tft.setTextSize(1);
  int promptX = (SCREEN_WIDTH - strlen("Press START to begin") * 6) / 2;
  tft.setCursor(promptX, SCREEN_HEIGHT/2 + 20);
  tft.print("Press START to begin");
  tft.setCursor(5, SCREEN_HEIGHT-15);
  tft.print("by npuWang666");
  lastDraw = millis();
}

// 手柄输入处理
void handleXboxInput() {
  // 处理Start键（暂停/继续）
  if (xboxController.xboxNotif.btnStart && !prevStart) {
    if (gameStarted && !gameOver) {
      togglePause(); // 切换暂停状态
    }
    prevStart = true;
  } else if (!xboxController.xboxNotif.btnStart) {
    prevStart = false;
  }

  // 新增：处理Select键（返回开始界面）
  if (xboxController.xboxNotif.btnSelect && !prevSelect) {
    if (gameStarted) {
      returnToStartScreen(); // 返回开始界面
    }
    prevSelect = true;
  } else if (!xboxController.xboxNotif.btnSelect) {
    prevSelect = false;
  }

  // 如果游戏暂停，只处理Start键和Select键
  if (gamePaused) {
    return;
  }

  // 游戏结束时只处理B键（重启）和Select键（返回开始界面）
  if (gameOver) {
    if (topScore > readNumberFromSD()){
      writeNumberToSD(topScore); // 将新最高分写入SD卡
    }
    if (xboxController.xboxNotif.btnB && !prevB) {
      newGame();
      gamePaused = false; // 确保重新开始后不是暂停状态
      prevB = true;
    } else if (!xboxController.xboxNotif.btnB) {
      prevB = false;
    }
    return;
  }

  // 正常游戏时的输入处理
  // 方向键左
  if (xboxController.xboxNotif.btnDirLeft && !prevLeft) {
    moveBlock(-1, 0);
    prevLeft = true;
  } else if (!xboxController.xboxNotif.btnDirLeft) {
    prevLeft = false;
  }

  // 方向键右
  if (xboxController.xboxNotif.btnDirRight && !prevRight) {
    moveBlock(1, 0);
    prevRight = true;
  } else if (!xboxController.xboxNotif.btnDirRight) {
    prevRight = false;
  }

  // 方向键上（旋转）
  if (xboxController.xboxNotif.btnDirUp && !prevUp) {
    rotateBlock();
    prevUp = true;
  } else if (!xboxController.xboxNotif.btnDirUp) {
    prevUp = false;
  }

  // 方向键下（加速下落）
  if (xboxController.xboxNotif.btnDirDown && !prevDown) {
    if (moveBlock(0, 1)) {
      score += 1;
    }
    prevDown = true;
  } else if (!xboxController.xboxNotif.btnDirDown) {
    prevDown = false;
  }

  // A键（直接落到底）
  if (xboxController.xboxNotif.btnA && !prevA) {
    while (moveBlock(0, 1)) {}
    lockBlock();
    clearLines();
    spawnBlock();
    if (!gameOver) {
    score += 5;
    }
    prevA = true;
  } else if (!xboxController.xboxNotif.btnA) {
    prevA = false;
  }

  // B键（重新开始）
  if (xboxController.xboxNotif.btnB && !prevB) {
    newGame();
    gamePaused = false; // 确保重新开始后不是暂停状态
    prevB = true;
  } else if (!xboxController.xboxNotif.btnB) {
    prevB = false;
  }
}

void newGame() {
  memset(grid, 0, sizeof(grid));
  score = 0;
  gameOver = false;
  gamePaused = false; // 重置暂停状态
  fallSpeed = 1000;
  
  // 重置所有按钮状态
  prevLeft = prevRight = prevUp = prevDown = false;
  prevA = prevB = prevStart = prevSelect = false; // 包含Select键
  
  currentShape = random(7);
  currentRotation = 0;
  currentX = GRID_WIDTH / 2 - 2;
  currentY = 0;
  
  nextShape = random(7);
  lastFallTime = millis();
  lastDrawTime = 0;
  
  // 强制重绘整个屏幕
  drawGame(true);
}

void spawnBlock() {
  currentShape = nextShape;
  currentRotation = 0;
  currentX = GRID_WIDTH / 2 - 2;
  currentY = 0;
  nextShape = random(7);
  
  if (checkCollision(currentX, currentY, currentShape, currentRotation)) {
    gameOver = true;
  }
}

bool checkCollision(int x, int y, int shape, int rotation) {
  for (int dy = 0; dy < 4; dy++) {
    for (int dx = 0; dx < 4; dx++) {
      int gridX = x + dx;
      int gridY = y + dy;
      
      if (gridX < 0 || gridX >= GRID_WIDTH || gridY >= GRID_HEIGHT) {
        if (shapes[shape][rotation][dy][dx] == 1) return true;
      }
      
      if (gridY >= 0 && shapes[shape][rotation][dy][dx] == 1 && grid[gridY][gridX] != 0) {
        return true;
      }
    }
  }
  return false;
}

bool moveBlock(int dx, int dy) {
  if (checkCollision(currentX + dx, currentY + dy, currentShape, currentRotation)) {
    return false;
  }
  currentX += dx;
  currentY += dy;
  return true;
}

void rotateBlock() {
  int newRotation = (currentRotation + 1) % 4;
  if (!checkCollision(currentX, currentY, currentShape, newRotation)) {
    currentRotation = newRotation;
  } else if (!checkCollision(currentX - 1, currentY, currentShape, newRotation)) {
    currentX--;
    currentRotation = newRotation;
  } else if (!checkCollision(currentX + 1, currentY, currentShape, newRotation)) {
    currentX++;
    currentRotation = newRotation;
  }
}

void lockBlock() {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (shapes[currentShape][currentRotation][y][x] == 1) {
        int gridX = currentX + x;
        int gridY = currentY + y;
        if (gridX >= 0 && gridX < GRID_WIDTH && gridY >= 0 && gridY < GRID_HEIGHT) {
          grid[gridY][gridX] = currentShape + 1;
        }
      }
    }
  }
}

void clearLines() {
  int linesCleared = 0;
  for (int y = GRID_HEIGHT - 1; y >= 0; y--) {
    bool complete = true;
    for (int x = 0; x < GRID_WIDTH; x++) {
      if (grid[y][x] == 0) {
        complete = false;
        break;
      }
    }
    
    if (complete) {
      for (int yy = y; yy > 0; yy--) {
        memcpy(grid[yy], grid[yy - 1], GRID_WIDTH);
      }
      memset(grid[0], 0, GRID_WIDTH);
      y++; // 重新检查当前行
      linesCleared++;
    }
  }
  if(linesCleared > 0){
    clearLines_shake();
  }
  switch (linesCleared) {
    case 1: score += 100; break;
    case 2: score += 300; break;
    case 3: score += 500; break;
    case 4: score += 800; break;
  }
  
  if (score % 1000 == 0 && fallSpeed > 100) {
    fallSpeed -= 100;
  }
}

void drawBlock(int x, int y, uint16_t color, bool forceRedraw) {
  static uint16_t lastColors[GRID_HEIGHT][GRID_WIDTH];
  int gridX = x / BLOCK_SIZE;
  int gridY = y / BLOCK_SIZE;
  
  // 只在颜色变化或强制重绘时才更新
  if (!forceRedraw && gridX >= 0 && gridX < GRID_WIDTH && 
      gridY >= 0 && gridY < GRID_HEIGHT && lastColors[gridY][gridX] == color) {
    return;
  }
  
  // 绘制方块背景
  tft.fillRect(x, y, BLOCK_SIZE, BLOCK_SIZE, color);
  // 绘制方块边框
  tft.drawRect(x, y, BLOCK_SIZE, BLOCK_SIZE, GRAY);
  
  // 更新记录的颜色
  if (gridX >= 0 && gridX < GRID_WIDTH && gridY >= 0 && gridY < GRID_HEIGHT) {
    lastColors[gridY][gridX] = color;
  }
}

void drawGridLines(bool forceRedraw) {
  static bool linesDrawn = false;
  
  // 只在需要时绘制网格线
  if (!forceRedraw && linesDrawn) return;
  
  // 绘制游戏区域内部的网格线（横向）
  for (int y = 0; y <= GRID_HEIGHT; y++) {
    tft.drawLine(
      0, y * BLOCK_SIZE, 
      GRID_WIDTH * BLOCK_SIZE, y * BLOCK_SIZE, 
      GRAY
    );
  }
  
  // 绘制游戏区域内部的网格线（纵向）
  for (int x = 0; x <= GRID_WIDTH; x++) {
    tft.drawLine(
      x * BLOCK_SIZE, 0, 
      x * BLOCK_SIZE, GRID_HEIGHT * BLOCK_SIZE, 
      GRAY
    );
  }
  
  // 绘制左右区域的分割线（加粗显示）
  int dividerX = GRID_WIDTH * BLOCK_SIZE;
  tft.drawLine(dividerX, 0, dividerX, SCREEN_HEIGHT, WHITE);
  // 分割线加粗效果
  tft.drawLine(dividerX + 1, 0, dividerX + 1, SCREEN_HEIGHT, WHITE);
  
  linesDrawn = true;
}

void drawSidePanel(bool forceRedraw) {
  static int lastScore = -1;
  static int lastTopScore = -1;  // 记录上次的最高分
  static int lastNextShape = -1;
  static bool lastConnectedState = false;
  
  int panelX = GRID_WIDTH * BLOCK_SIZE;
  
  // 只在分数变化或强制重绘时更新分数显示
  // 更新最高分
topScore = max(topScore, score);

// 检查是否需要重绘分数区域
if (forceRedraw || score != lastScore || topScore != lastTopScore) {
  // 一次性清除整个分数显示区域
  //tft.fillRect(panelX + 2, 0, SIDE_PANEL_WIDTH - 2, 60, BLACK);
  
  // 设置文本样式
  tft.setTextColor(YELLOW, BLACK);
  tft.setTextSize(1);
  
  // 显示当前分数
  tft.setCursor(panelX + 5, 20);
  tft.print("Score: ");
  tft.print(score);
  
  // 显示最高分
  tft.setCursor(panelX + 5, 40);
  tft.print("Top: ");
  tft.print(topScore);
  
  // 更新记录值
  lastScore = score;
  lastTopScore = topScore;
}
  
  // 只在下一个方块变化或强制重绘时更新
  if (forceRedraw || nextShape != lastNextShape) {
    tft.fillRect(panelX + 2, 60, SIDE_PANEL_WIDTH - 2, 80, BLACK);
    tft.setTextColor(CYAN, BLACK);
    tft.setCursor(panelX + 5, 80);
    tft.print("Next");
    
    int nextX = panelX + SIDE_PANEL_WIDTH / 2 - 16;
    int nextY = 100;
    for (int y = 0; y < 4; y++) {
      for (int x = 0; x < 4; x++) {
        if (shapes[nextShape][0][y][x] == 1) {
          tft.fillRect(nextX + x*8, nextY + y*8, 8, 8, colors[nextShape + 1]);
          tft.drawRect(nextX + x*8, nextY + y*8, 8, 8, GRAY);
        }
      }
    }
    lastNextShape = nextShape;
  }
  
  // 只在连接状态变化或强制重绘时更新
  bool currentConnected = xboxController.isConnected();
  if (forceRedraw || currentConnected != lastConnectedState) {
    tft.fillRect(panelX + 2, 140, SIDE_PANEL_WIDTH - 2, 40, BLACK);
    tft.setTextColor(currentConnected ? GREEN : RED, BLACK);
    tft.setCursor(panelX + 5, 180);
    tft.print(currentConnected ? "Connected" : "Disconnected");
    lastConnectedState = currentConnected;
  }
  
  // 操作说明只在强制重绘时更新
  if (forceRedraw) {
    tft.fillRect(panelX + 2, 180, SIDE_PANEL_WIDTH - 2, 140, BLACK);
    tft.setTextColor(WHITE, BLACK);
    tft.setTextSize(1);
    tft.setCursor(panelX + 5, 200);
    tft.print("Up: Rotate");
    tft.setCursor(panelX + 5, 220);
    tft.print("Down: Speed");
    tft.setCursor(panelX + 5, 240);
    tft.print("A: Drop");
    tft.setCursor(panelX + 5, 260);
    tft.print("B: Restart");
    tft.setCursor(panelX + 5, 280);
    tft.print("Start: Pause");
    tft.setCursor(panelX + 5, 300); // 新增：显示Select键功能
    tft.print("Select: Quit");
    tft.setCursor(10, 300);
    tft.setTextColor(YELLOW, BLACK);
    tft.print("Powered by esp32");
  }
}

void drawGame(bool forceRedraw) {
  // 绘制游戏区域背景
  if (forceRedraw) {
    tft.fillRect(0, 0, GRID_WIDTH * BLOCK_SIZE, TFT_HEIGHT, BLACK);
    tft.fillRect(GRID_WIDTH * BLOCK_SIZE, 0, SIDE_PANEL_WIDTH, SCREEN_HEIGHT, BLACK);
  }
  
  // 绘制网格线和分割线
  drawGridLines(forceRedraw);
  
  // 绘制网格中的方块（跳过当前方块占据的位置）
  for (int y = 0; y < GRID_HEIGHT; y++) {
    for (int x = 0; x < GRID_WIDTH; x++) {
      // 检查该位置是否被当前方块占据
      bool isCurrentBlockPos = false;
      for (int blockY = 0; blockY < 4; blockY++) {
        for (int blockX = 0; blockX < 4; blockX++) {
          if (shapes[currentShape][currentRotation][blockY][blockX] == 1 &&
              currentX + blockX == x && 
              currentY + blockY == y &&
              y >= 0) { // 确保在屏幕内
            isCurrentBlockPos = true;
            break;
          }
        }
        if (isCurrentBlockPos) break;
      }
      
      // 如果不是当前方块的位置，才绘制网格中的方块
      if (!isCurrentBlockPos) {
        drawBlock(x * BLOCK_SIZE, y * BLOCK_SIZE, colors[grid[y][x]], forceRedraw);
      }
    }
  }
  
  // 绘制当前方块
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (shapes[currentShape][currentRotation][y][x] == 1) {
        int drawX = (currentX + x) * BLOCK_SIZE;
        int drawY = (currentY + y) * BLOCK_SIZE;
        if (drawY >= 0) { // 只绘制在屏幕内的部分
          drawBlock(drawX, drawY, colors[currentShape + 1], forceRedraw);
        }
      }
    }
  }
  
  // 绘制侧边栏
  drawSidePanel(forceRedraw);
}

void drawGameOverScreen() {
  // 绘制半透明覆盖层
  tft.fillRect(0, SCREEN_HEIGHT/2 - 40, 240, 80, BLACK);
  tft.drawRect(0, SCREEN_HEIGHT/2 - 40, 240, 80, RED);
  
  // 绘制游戏结束文字
  tft.setTextColor(RED, BLACK);
  tft.setTextSize(2);
  int gameOverX = (SCREEN_WIDTH - strlen("GAME OVER") * 12) / 2;
  tft.setCursor(gameOverX, SCREEN_HEIGHT / 2 - 20);
  tft.print("GAME OVER");
  
  tft.setTextColor(YELLOW, BLACK);
  tft.setTextSize(1);
  int restartX = (SCREEN_WIDTH - strlen("Press B to restart") * 6) / 2;
  tft.setCursor(restartX, SCREEN_HEIGHT / 2 + 10);
  tft.print("Press B to restart");
  gameOver_shake();
  // 新增：显示Select键返回开始界面提示
  //int selectX = (SCREEN_WIDTH - strlen("Press SELECT to quit") * 6) / 2;
  //tft.setCursor(selectX, SCREEN_HEIGHT / 2 + 30);
  //tft.print("Press SELECT to quit");
}

void writeNumberToSD(int number) {
  // 打开文件用于写入（会覆盖原有内容）
  File file = SD.open(DATA_FILE, FILE_WRITE);
  
  if (file) {
    // 写入数字
    file.println(number);
    file.close();
    
    Serial.print("数字 ");
    Serial.print(number);
    Serial.println(" 已成功写入SD卡");
    
    // 验证写入的内容
    readNumberFromSD();
  } else {
    Serial.println("打开文件失败");
  }
}

// 从SD卡读取内容以验证写入
int readNumberFromSD() {
  File file = SD.open(DATA_FILE);
  int value = -1; // 默认错误值
  
  if (file) {
    // 读取第一行（假设文件只包含一个数字）
    if (file.available()) {
      String line = file.readStringUntil('\n');
      value = line.toInt();
      
      //Serial.print("从SD卡读取的数字: ");
      //Serial.println(value);
    }
    
    file.close();
  } else {
    Serial.println("读取文件失败");
  }
  
  return value;
}

void vibrate(int motor, int power, int duration) {
  if (!xboxController.isConnected()) return;
  
  XboxSeriesXHIDReportBuilder_asukiaaa::ReportBase repo;
  
  switch(motor) {
    case 0: // 左下右下
      repo.v.select.center = true;
      repo.v.select.left = false;
      repo.v.select.right = false;
      repo.v.select.shake = true;
      repo.v.power.center = power;
      repo.v.power.shake = power;
      break;
    case 1: // 左上右上
      repo.v.select.center = false;
      repo.v.select.left = true;
      repo.v.select.right = true;
      repo.v.select.shake = false;
      repo.v.power.left = power;
      repo.v.power.right = power;
      break;
  }
  repo.v.timeActive = duration / 10; // 转换为10ms单位
  xboxController.writeHIDReport(repo);
}


void clearLines_shake(){
  vibrate(0, 40, 500); //duration单位为ms
}
void gameOver_shake(){
  vibrate(1, 60, 1000); //duration单位为ms
}