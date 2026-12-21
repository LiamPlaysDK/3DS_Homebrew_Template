#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BOARD_W 8
#define BOARD_H 16
#define CELL 13
#define OFFSET_X 148
#define OFFSET_Y 16
#define PIECE_COUNT 7

typedef struct {
    int count;
    int cells[5][2];
    u32 color;
} PieceDef;

static const PieceDef PIECES[PIECE_COUNT] = {
    // 1-tile Wild Prism (clears the row it locks onto)
    { 1, { {0, 0} }, C2D_Color32(255, 255, 255, 255) },
    // 3-tile bar
    { 3, { {-1, 0}, {0, 0}, {1, 0} }, C2D_Color32(72, 219, 251, 255) },
    // 3-tile corner
    { 3, { {0, 0}, {1, 0}, {0, 1} }, C2D_Color32(254, 202, 87, 255) },
    // 5-tile plus
    { 5, { {0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1} }, C2D_Color32(255, 107, 129, 255) },
    // 5-tile U-cup
    { 5, { {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1} }, C2D_Color32(29, 209, 161, 255) },
    // 5-tile bridge
    { 5, { {-1, 0}, {0, 0}, {1, 0}, {-1, 1}, {1, 1} }, C2D_Color32(162, 155, 254, 255) },
    // 5-tile long step
    { 5, { {-1, -1}, {-1, 0}, {0, 0}, {1, 0}, {1, 1} }, C2D_Color32(255, 159, 67, 255) }
};

static u32 board[BOARD_H][BOARD_W];
static int curType = 1, nextType = 2;
static int curX = 3, curY = 1;
static int curCells[5][2];
static int curCount = 3;
static u32 curColor = 0;

static int score = 0;
static int rowsCleared = 0;
static int shiftsLeft = 3;
static int gameOver = 0;
static int tickCounter = 0;

static void loadPiece(int type) {
    curType = type;
    curCount = PIECES[type].count;
    curColor = PIECES[type].color;
    for (int i = 0; i < curCount; i++) {
        curCells[i][0] = PIECES[type].cells[i][0];
        curCells[i][1] = PIECES[type].cells[i][1];
    }
    curX = BOARD_W / 2 - 1;
    curY = 1;
}

static int collides(int testX, int testY, int cells[5][2], int count) {
    for (int i = 0; i < count; i++) {
        int gx = testX + cells[i][0];
        int gy = testY + cells[i][1];
        if (gx < 0 || gx >= BOARD_W || gy >= BOARD_H) return 1;
        if (gy >= 0 && board[gy][gx] != 0) return 1;
    }
    return 0;
}

static void rotatePiece(void) {
    if (curType == 0 || curType == 3) return;
    int rot[5][2];
    for (int i = 0; i < curCount; i++) {
        rot[i][0] = -curCells[i][1];
        rot[i][1] =  curCells[i][0];
    }
    if (!collides(curX, curY, rot, curCount)) {
        memcpy(curCells, rot, sizeof(rot));
    } else if (!collides(curX - 1, curY, rot, curCount)) {
        curX -= 1;
        memcpy(curCells, rot, sizeof(rot));
    } else if (!collides(curX + 1, curY, rot, curCount)) {
        curX += 1;
        memcpy(curCells, rot, sizeof(rot));
    }
}

static void shiftStack(int dir) {
    if (shiftsLeft <= 0) return;
    u32 temp[BOARD_H][BOARD_W];
    memset(temp, 0, sizeof(temp));
    for (int y = 0; y < BOARD_H; y++) {
        for (int x = 0; x < BOARD_W; x++) {
            int nx = (x + dir + BOARD_W) % BOARD_W;
            temp[y][nx] = board[y][x];
        }
    }
    memcpy(board, temp, sizeof(board));
    shiftsLeft--;
}

static void clearFullRows(int wildRow) {
    int clearedNow = 0;
    for (int y = BOARD_H - 1; y >= 0; y--) {
        int full = (y == wildRow);
        if (!full) {
            full = 1;
            for (int x = 0; x < BOARD_W; x++) {
                if (board[y][x] == 0) {
                    full = 0;
                    break;
                }
            }
        }
        if (full) {
            for (int pull = y; pull > 0; pull--) {
                memcpy(board[pull], board[pull - 1], sizeof(board[0]));
            }
            memset(board[0], 0, sizeof(board[0]));
            clearedNow++;
            if (y == wildRow) wildRow = -1;
            y++;
        }
    }
    if (clearedNow > 0) {
        rowsCleared += clearedNow;
        score += clearedNow * clearedNow * 150;
        if (shiftsLeft < 5) shiftsLeft++;
    }
}

static void spawnNext(void) {
    loadPiece(nextType);
    nextType = rand() % PIECE_COUNT;
    if (collides(curX, curY, curCells, curCount)) {
        gameOver = 1;
    }
}

static void lockPiece(void) {
    int wildRow = -1;
    for (int i = 0; i < curCount; i++) {
        int gx = curX + curCells[i][0];
        int gy = curY + curCells[i][1];
        if (gy >= 0 && gy < BOARD_H && gx >= 0 && gx < BOARD_W) {
            board[gy][gx] = curColor;
            if (curType == 0) wildRow = gy;
        }
    }
    clearFullRows(wildRow);
    spawnNext();
}

static void resetGame(void) {
    memset(board, 0, sizeof(board));
    score = 0;
    rowsCleared = 0;
    shiftsLeft = 3;
    gameOver = 0;
    tickCounter = 0;
    nextType = rand() % PIECE_COUNT;
    spawnNext();
}

static void drawHud(void) {
    consoleClear();
    printf("\x1b[2;2H=== PRISM STACK ===");
    printf("\x1b[4;2HScore:  %d", score);
    printf("\x1b[5;2HRows:   %d", rowsCleared);
    printf("\x1b[6;2HLevel:  %d", 1 + rowsCleared / 6);
    printf("\x1b[7;2HShifts: %d", shiftsLeft);
    printf("\x1b[9;2HNext:   %s", nextType == 0 ? "WILD PRISM" : "POLY-BLOCK");
    printf("\x1b[12;2HD-Pad L/R : Move");
    printf("\x1b[13;2HA / Up    : Rotate");
    printf("\x1b[14;2HDown      : Soft drop");
    printf("\x1b[15;2HB         : Hard drop");
    printf("\x1b[16;2HL / R     : Wrap stack");
    printf("\x1b[17;2HSTART     : Exit");
    if (gameOver) {
        printf("\x1b[20;2H** STACK FULL! Press A **");
    }
}

int main(void) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    consoleInit(GFX_BOTTOM, NULL);

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    srand((unsigned int)time(NULL));
    resetGame();
    drawHud();

    u32 bg = C2D_Color32(18, 22, 34, 255);
    u32 wellBg = C2D_Color32(30, 36, 54, 255);
    u32 gridLine = C2D_Color32(44, 52, 76, 255);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        if (kDown & KEY_START) break;

        if (gameOver) {
            if (kDown & KEY_A) {
                resetGame();
                drawHud();
            }
        } else {
            int dirtyHud = 0;
            if ((kDown & KEY_LEFT) && !collides(curX - 1, curY, curCells, curCount)) curX--;
            if ((kDown & KEY_RIGHT) && !collides(curX + 1, curY, curCells, curCount)) curX++;
            if (kDown & (KEY_A | KEY_UP)) rotatePiece();
            if (kDown & KEY_L) { shiftStack(-1); dirtyHud = 1; }
            if (kDown & KEY_R) { shiftStack(1); dirtyHud = 1; }

            if (kDown & KEY_B) {
                while (!collides(curX, curY + 1, curCells, curCount)) curY++;
                lockPiece();
                dirtyHud = 1;
            } else {
                int level = 1 + rowsCleared / 6;
                int dropFrames = 34 - level * 3;
                if (dropFrames < 7) dropFrames = 7;
                if (kHeld & KEY_DOWN) dropFrames = 3;

                tickCounter++;
                if (tickCounter >= dropFrames) {
                    tickCounter = 0;
                    if (!collides(curX, curY + 1, curCells, curCount)) {
                        curY++;
                    } else {
                        lockPiece();
                        dirtyHud = 1;
                    }
                }
            }
            if (dirtyHud) drawHud();
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TargetClear(top, bg);
        C2D_SceneBegin(top);

        C2D_DrawRectSolid(OFFSET_X - 3, OFFSET_Y - 3, 0.0f,
                          BOARD_W * CELL + 6, BOARD_H * CELL + 6, gridLine);
        C2D_DrawRectSolid(OFFSET_X, OFFSET_Y, 0.0f,
                          BOARD_W * CELL, BOARD_H * CELL, wellBg);

        for (int y = 0; y < BOARD_H; y++) {
            for (int x = 0; x < BOARD_W; x++) {
                float px = OFFSET_X + x * CELL;
                float py = OFFSET_Y + y * CELL;
                if (board[y][x] != 0) {
                    C2D_DrawRectSolid(px + 1, py + 1, 0.1f, CELL - 2, CELL - 2, board[y][x]);
                }
            }
        }

        if (!gameOver) {
            for (int i = 0; i < curCount; i++) {
                int gx = curX + curCells[i][0];
                int gy = curY + curCells[i][1];
                if (gy >= 0) {
                    float px = OFFSET_X + gx * CELL;
                    float py = OFFSET_Y + gy * CELL;
                    C2D_DrawRectSolid(px + 1, py + 1, 0.2f, CELL - 2, CELL - 2, curColor);
                }
            }
        }

        C3D_FrameEnd(0);
    }

    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
