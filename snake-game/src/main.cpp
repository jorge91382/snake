// =============================================================================
//  Snake Game
//  A simple console Snake game written in C++ for a class assignment.
//
//  You control a green snake on a grid. Eat red food (●) to grow and score
//  points. Eat a yellow power-up (★) when it appears for bonus points, then
//  double points and extra speed for a few seconds. Hit a wall or your own
//  tail and the game is over. Your best score is saved to highscore.txt.
//
//  This file is organized in sections:
//    1. Includes and platform helpers (Windows vs macOS/Linux)
//    2. Game constants (grid size, colors, symbols, scoring, timing)
//    3. Game state (snake, food, score, power-up, high score)
//    4. Helper functions (drawing, input, movement, spawning items)
//    5. main() - set up, run the loop, ask to play again
// =============================================================================

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <cctype>
#include <csignal>

// -----------------------------------------------------------------------------
// 1. Platform-specific includes and helpers
//
// Windows and macOS/Linux talk to the keyboard and the console in different
// ways, so we use #ifdef _WIN32 to pick the right code at compile time.
// _WIN32 is automatically defined by MinGW and MSVC on Windows.
//
// Drawing (color, cursor movement, clear screen) uses ANSI escape codes on
// every platform. On Windows we first turn on Virtual Terminal processing
// so those codes work. If that is not supported, we fall back gracefully:
// the game still runs, just without color.
// -----------------------------------------------------------------------------
#ifdef _WIN32
    #include <windows.h>
    #include <conio.h>
    // Older MinGW headers may not define this constant, so we provide it.
    #ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
        #define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
    #endif
#else
    #include <unistd.h>
    #include <termios.h>
    #include <sys/select.h>
    #include <sys/time.h>
#endif

using namespace std;

// true once we know this terminal can handle ANSI color / cursor codes.
// Starts true (macOS, Linux, and modern Windows all can). Setup may turn
// it off if we are on a very old Windows console.
bool useAnsi = true;

#ifdef _WIN32
// Saved so we can put the Windows console back to normal on exit.
DWORD originalOutputMode = 0;
bool originalOutputModeSaved = false;
UINT originalOutputCP = 0;
#else
// On macOS/Linux we switch the terminal into "raw" mode so we can read
// keypresses immediately (without waiting for Enter). We save the original
// settings so we can put the terminal back to normal when the game ends.
termios originalTermios;
bool termiosIsSaved = false;
#endif

// Hide the blinking cursor so it does not flash in the middle of the board.
void hideCursor() {
    if (useAnsi) {
        cout << "\033[?25l" << flush;
        return;
    }
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO info;
    GetConsoleCursorInfo(out, &info);
    info.bVisible = FALSE;
    SetConsoleCursorInfo(out, &info);
#endif
}

// Show the cursor again when the program is about to exit.
void showCursor() {
    if (useAnsi) {
        cout << "\033[?25h" << flush;
        return;
    }
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO info;
    GetConsoleCursorInfo(out, &info);
    info.bVisible = TRUE;
    SetConsoleCursorInfo(out, &info);
#endif
}

// Move the console cursor to the top-left corner without clearing the screen.
// Redrawing from the same spot avoids flicker (clearing the screen every
// frame would flash).
void moveCursorHome() {
    if (useAnsi) {
        // ANSI escape code: move cursor to row 1, column 1.
        cout << "\033[H" << flush;
        return;
    }
#ifdef _WIN32
    COORD home;
    home.X = 0;
    home.Y = 0;
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), home);
#endif
}

// Clear the whole console once (used at startup and when a new round starts).
void clearScreen() {
    if (useAnsi) {
        cout << "\033[2J\033[H" << flush;
        return;
    }
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO info;
    GetConsoleScreenBufferInfo(out, &info);
    DWORD cellCount = static_cast<DWORD>(info.dwSize.X) * static_cast<DWORD>(info.dwSize.Y);
    DWORD written = 0;
    COORD home;
    home.X = 0;
    home.Y = 0;
    FillConsoleOutputCharacterA(out, ' ', cellCount, home, &written);
    FillConsoleOutputAttribute(out, info.wAttributes, cellCount, home, &written);
    SetConsoleCursorPosition(out, home);
#endif
}

// Pause the program for a short time so the snake does not move too fast.
// Sleep() on Windows uses milliseconds. usleep() on Linux/macOS uses
// microseconds, so we multiply by 1000.
void sleepMs(int milliseconds) {
#ifdef _WIN32
    Sleep(milliseconds);
#else
    usleep(milliseconds * 1000);
#endif
}

// Returns true if a key is waiting to be read (the player pressed something).
// This is "non-blocking": if nothing was pressed, we just return false and
// the game keeps moving.
bool keyWasPressed() {
#ifdef _WIN32
    return _kbhit() != 0;
#else
    // select() with a zero timeout checks stdin without waiting.
    fd_set set;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = 0;
    return select(STDIN_FILENO + 1, &set, nullptr, nullptr, &timeout) > 0;
#endif
}

// Read one character from the keyboard. Should only be called when
// keyWasPressed() is true (or when we want to wait, like on the
// play-again prompt).
int readKey() {
#ifdef _WIN32
    return _getch();
#else
    unsigned char ch = 0;
    if (read(STDIN_FILENO, &ch, 1) <= 0) {
        return -1;
    }
    return static_cast<int>(ch);
#endif
}

#ifdef _WIN32
// Windows arrow keys arrive as two bytes: first 0 or 224, then a direction
// code. These are the second-byte values.
const int WIN_ARROW_PREFIX1 = 0;
const int WIN_ARROW_PREFIX2 = 224;
const int WIN_ARROW_UP = 72;
const int WIN_ARROW_DOWN = 80;
const int WIN_ARROW_LEFT = 75;
const int WIN_ARROW_RIGHT = 77;
#endif

// Set up the console/terminal at the start of the program.
void setupConsole() {
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);

    // Switch the console to UTF-8 so symbols like ● and ★ print correctly.
    originalOutputCP = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    // Turn on Virtual Terminal processing so ANSI color codes work.
    // If this fails (a very old console), we disable ANSI colors instead
    // of printing raw escape codes that would look like garbage.
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        originalOutputMode = mode;
        originalOutputModeSaved = true;
        if (!SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
            useAnsi = false;
        }
    }
    // If GetConsoleMode failed, stdout is probably redirected (for example
    // to a file). Keep ANSI on so the redirected output still has color.
#else
    if (isatty(STDIN_FILENO)) {
        tcgetattr(STDIN_FILENO, &originalTermios);
        termiosIsSaved = true;

        termios raw = originalTermios;
        // Turn off canonical mode (wait for Enter) and echo (print the key).
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 0;   // read() can return immediately
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }
#endif
    hideCursor();
}

// Put the terminal back to normal. Always call this before exiting so the
// student's terminal is not left in a broken state (especially on macOS/Linux).
void restoreConsole() {
    showCursor();
    if (useAnsi) {
        // Reset any leftover color so the shell prompt looks normal.
        cout << "\033[0m" << flush;
    }
#ifdef _WIN32
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (originalOutputModeSaved) {
        SetConsoleMode(out, originalOutputMode);
    }
    if (originalOutputCP != 0) {
        SetConsoleOutputCP(originalOutputCP);
    }
#else
    if (termiosIsSaved) {
        tcsetattr(STDIN_FILENO, TCSANOW, &originalTermios);
        termiosIsSaved = false;
    }
#endif
}

// If the player presses Ctrl+C, restore the console before the program dies
// so the cursor is visible again and (on macOS/Linux) typing works normally.
void handleCtrlC(int) {
    restoreConsole();
    _Exit(1);
}

// -----------------------------------------------------------------------------
// 2. Game constants
//    Change these if you want a bigger board, different points, etc.
// -----------------------------------------------------------------------------

// Size of the playable grid (inside the border).
const int GRID_WIDTH = 20;
const int GRID_HEIGHT = 20;
const int START_LENGTH = 3;

// How long to wait between moves, in milliseconds.
// A smaller number means a faster snake.
const int NORMAL_SPEED_MS = 140;
const int MIN_SPEED_MS = 55;

// Each new level (every 50 points) makes the snake this many ms faster.
const int SPEED_STEP_MS = 10;

// Power-up timing, all in milliseconds (1000 ms = 1 second).
// A power-up appears after a random wait in this range.
const int POWERUP_SPAWN_MIN_MS = 8000;
const int POWERUP_SPAWN_MAX_MS = 14000;
// If the player does not eat it, it disappears after this long.
const int POWERUP_LIFETIME_MS = 7000;
// After it is eaten, the bonus lasts about 5 seconds.
const int POWERUP_EFFECT_MS = 5000;

// ---- Scoring ----
const int FOOD_POINTS = 10;          // base points for eating food
const int POWERUP_BONUS_POINTS = 50; // bonus for picking up a power-up
const int POINTS_PER_LEVEL = 50;     // a new level (and a speed-up) every 50 points
const char* HIGH_SCORE_FILE = "highscore.txt";

// ---- Colors (ANSI escape codes) ----
// These numbers are standard terminal colors. 0 resets back to default.
const string COLOR_RESET    = "\033[0m";
const string COLOR_HEAD     = "\033[92m";  // bright green (snake head)
const string COLOR_BODY     = "\033[32m";  // green (snake body)
const string COLOR_WALL     = "\033[94m";  // bright blue (border)
const string COLOR_FOOD     = "\033[91m";  // bright red (food)
const string COLOR_POWERUP  = "\033[93m";  // bright yellow (power-up and alerts)
const string COLOR_HUD      = "\033[96m";  // bright cyan (score / high / level)
const string COLOR_TITLE    = "\033[97m";  // bright white (title)

// ---- Symbols ----
// Each cell on the board is drawn 2 columns wide so the grid stays lined
// up, even when we use Unicode symbols that are only one character.
//
// If your console font shows boxes or question marks instead of ● and ★,
// change the flag below to true and rebuild. The game will use plain
// ASCII characters instead, and everything will still line up.
const bool USE_ASCII_SYMBOLS = false;

string wallGlyph() {
    return USE_ASCII_SYMBOLS ? "##" : "▒▒";
}

string headGlyph() {
    return "@ ";
}

string bodyGlyph() {
    return USE_ASCII_SYMBOLS ? "OO" : "██";
}

string foodGlyph() {
    return USE_ASCII_SYMBOLS ? "* " : "● ";
}

string powerUpGlyph() {
    return USE_ASCII_SYMBOLS ? "$ " : "★ ";
}

string emptyGlyph() {
    return "  ";
}

// Wrap text in a color code, then reset. If ANSI is not available, just
// return the text as-is so the player still sees the characters.
string colorize(const string& text, const string& color) {
    if (!useAnsi) {
        return text;
    }
    return color + text + COLOR_RESET;
}

// Direction values. We store the snake's movement as one of these.
const int DIR_UP = 0;
const int DIR_DOWN = 1;
const int DIR_LEFT = 2;
const int DIR_RIGHT = 3;

// -----------------------------------------------------------------------------
// 3. Game state
//    A "Point" is just an (x, y) location on the grid.
//    The snake is a list of points: index 0 is the head, the rest are the body.
// -----------------------------------------------------------------------------

struct Point {
    int x;
    int y;
};

vector<Point> snake;
int direction = DIR_RIGHT;
int nextDirection = DIR_RIGHT;

int foodX = 0;
int foodY = 0;
int score = 0;
int highScore = 0;
bool gotNewHighScore = false;
bool gameOver = false;
bool playerQuit = false;

// Power-up state
bool powerUpOnBoard = false;   // true while ★ is sitting on the grid
int powerUpX = 0;
int powerUpY = 0;
int powerUpLifetimeLeft = 0;   // ms left before an uneaten ★ disappears

bool powerUpActive = false;    // true while the bonus effect is running
int powerUpEffectLeft = 0;     // ms left on the bonus

int msUntilNextPowerUp = 0;    // countdown until we try to spawn a new ★

// -----------------------------------------------------------------------------
// 4. Helper functions
// -----------------------------------------------------------------------------

// Return a random integer in the range [minValue, maxValue], inclusive.
int randomInRange(int minValue, int maxValue) {
    return minValue + (rand() % (maxValue - minValue + 1));
}

// Level starts at 1 and goes up every POINTS_PER_LEVEL points.
int currentLevel() {
    return 1 + (score / POINTS_PER_LEVEL);
}

// How long to sleep this frame. Higher levels are a little faster, and a
// power-up makes the snake even faster for a short time.
int currentSpeedMs() {
    int speed = NORMAL_SPEED_MS - (currentLevel() - 1) * SPEED_STEP_MS;
    if (speed < MIN_SPEED_MS) {
        speed = MIN_SPEED_MS;
    }
    if (powerUpActive) {
        speed = speed / 2;
        if (speed < 40) {
            speed = 40;
        }
    }
    return speed;
}

// Load the saved high score from highscore.txt (0 if the file is missing).
int loadHighScore() {
    ifstream in(HIGH_SCORE_FILE);
    int value = 0;
    if (in >> value) {
        if (value < 0) {
            value = 0;
        }
        return value;
    }
    return 0;
}

// Write the high score so it is still there the next time you play.
void saveHighScore(int value) {
    ofstream out(HIGH_SCORE_FILE);
    if (out) {
        out << value << "\n";
    }
}

// If this run beat the saved high score, remember it and write the file.
void updateHighScoreIfNeeded() {
    if (score > highScore) {
        highScore = score;
        gotNewHighScore = true;
        saveHighScore(highScore);
    }
}

// Return true if (x, y) is currently part of the snake's body (or head).
bool isSnakeCell(int x, int y) {
    for (size_t i = 0; i < snake.size(); i++) {
        if (snake[i].x == x && snake[i].y == y) {
            return true;
        }
    }
    return false;
}

// Return true if this cell already has food or a power-up on it.
bool isItemCell(int x, int y) {
    if (x == foodX && y == foodY) {
        return true;
    }
    if (powerUpOnBoard && x == powerUpX && y == powerUpY) {
        return true;
    }
    return false;
}

// Place food on a random empty cell (not on the snake, and not on a power-up).
void spawnFood() {
    // Safety cap so we cannot loop forever if the board is somehow full.
    for (int attempt = 0; attempt < 1000; attempt++) {
        int x = rand() % GRID_WIDTH;
        int y = rand() % GRID_HEIGHT;
        if (!isSnakeCell(x, y) && !isItemCell(x, y)) {
            foodX = x;
            foodY = y;
            return;
        }
    }
}

// Place a power-up on a random empty cell, and start its lifetime timer.
void spawnPowerUp() {
    for (int attempt = 0; attempt < 1000; attempt++) {
        int x = rand() % GRID_WIDTH;
        int y = rand() % GRID_HEIGHT;
        if (!isSnakeCell(x, y) && !(x == foodX && y == foodY)) {
            powerUpX = x;
            powerUpY = y;
            powerUpOnBoard = true;
            powerUpLifetimeLeft = POWERUP_LIFETIME_MS;
            return;
        }
    }
}

// Start a countdown until the next power-up should try to appear.
void scheduleNextPowerUp() {
    msUntilNextPowerUp = randomInRange(POWERUP_SPAWN_MIN_MS, POWERUP_SPAWN_MAX_MS);
}

// Reset everything for a new round. The saved high score is kept.
void startNewGame() {
    snake.clear();

    // Start in the middle of the board, length 3, moving right.
    int startX = GRID_WIDTH / 2;
    int startY = GRID_HEIGHT / 2;
    snake.push_back({startX, startY});         // head
    snake.push_back({startX - 1, startY});     // body
    snake.push_back({startX - 2, startY});     // tail

    direction = DIR_RIGHT;
    nextDirection = DIR_RIGHT;
    score = 0;
    gotNewHighScore = false;
    gameOver = false;
    playerQuit = false;

    powerUpOnBoard = false;
    powerUpActive = false;
    powerUpEffectLeft = 0;
    powerUpLifetimeLeft = 0;
    // Move food off the board first so spawnFood does not treat the
    // previous game's leftover coordinates as a taken cell.
    foodX = -1;
    foodY = -1;
    scheduleNextPowerUp();

    spawnFood();
}

// Read the keyboard and update nextDirection (or quit).
// We store the new direction in nextDirection and apply it once per frame
// so two quick keypresses cannot skip past a safe turn.
void handleInput() {
    if (!keyWasPressed()) {
        return;
    }

    int key = readKey();
    if (key < 0) {
        return;
    }

    // Arrow keys send a two-byte sequence. Read the second byte if needed.
    bool isUp = false;
    bool isDown = false;
    bool isLeft = false;
    bool isRight = false;

#ifdef _WIN32
    if (key == WIN_ARROW_PREFIX1 || key == WIN_ARROW_PREFIX2) {
        if (keyWasPressed()) {
            int second = readKey();
            if (second == WIN_ARROW_UP) isUp = true;
            if (second == WIN_ARROW_DOWN) isDown = true;
            if (second == WIN_ARROW_LEFT) isLeft = true;
            if (second == WIN_ARROW_RIGHT) isRight = true;
        }
    }
#else
    // On macOS/Linux, arrow keys are: Esc, '[', then A/B/C/D.
    if (key == 27) {
        if (keyWasPressed()) {
            int second = readKey();
            if (second == '[' && keyWasPressed()) {
                int third = readKey();
                if (third == 'A') isUp = true;
                if (third == 'B') isDown = true;
                if (third == 'C') isRight = true;
                if (third == 'D') isLeft = true;
            }
        }
    }
#endif

    // WASD works the same on every platform. Letters may be upper or lower.
    int letter = tolower(key);
    if (letter == 'w' || isUp) {
        isUp = true;
    } else if (letter == 's' || isDown) {
        isDown = true;
    } else if (letter == 'a' || isLeft) {
        isLeft = true;
    } else if (letter == 'd' || isRight) {
        isRight = true;
    } else if (letter == 'q') {
        // q quits the current game (and the program after the game-over screen).
        gameOver = true;
        playerQuit = true;
        return;
    }

    // Ignore a 180-degree turn. If the snake is going right, it cannot
    // instantly go left — that would make it collide with its own body.
    if (isUp && direction != DIR_DOWN) {
        nextDirection = DIR_UP;
    } else if (isDown && direction != DIR_UP) {
        nextDirection = DIR_DOWN;
    } else if (isLeft && direction != DIR_RIGHT) {
        nextDirection = DIR_LEFT;
    } else if (isRight && direction != DIR_LEFT) {
        nextDirection = DIR_RIGHT;
    }
}

// Move the snake one step, check collisions, eat food / power-ups, and
// update the power-up timers.
void updateGame() {
    direction = nextDirection;

    // Figure out where the head will be after this move.
    Point newHead = snake[0];
    if (direction == DIR_UP) {
        newHead.y--;
    } else if (direction == DIR_DOWN) {
        newHead.y++;
    } else if (direction == DIR_LEFT) {
        newHead.x--;
    } else if (direction == DIR_RIGHT) {
        newHead.x++;
    }

    // Hit a wall? The grid goes from 0 to WIDTH-1 (and same for height).
    if (newHead.x < 0 || newHead.x >= GRID_WIDTH ||
        newHead.y < 0 || newHead.y >= GRID_HEIGHT) {
        gameOver = true;
        return;
    }

    // Hit our own body?
    if (isSnakeCell(newHead.x, newHead.y)) {
        gameOver = true;
        return;
    }

    // Add the new head to the front of the list.
    snake.insert(snake.begin(), newHead);

    // Did we eat the food?
    bool ateFood = (newHead.x == foodX && newHead.y == foodY);
    if (ateFood) {
        // Food is worth 10 points, plus 1 extra point for each segment
        // beyond the starting length. A longer snake therefore earns a
        // little more each time it eats. While a power-up is active,
        // that total is doubled.
        int lengthBonus = static_cast<int>(snake.size()) - START_LENGTH;
        if (lengthBonus < 0) {
            lengthBonus = 0;
        }
        int earned = FOOD_POINTS + lengthBonus;
        if (powerUpActive) {
            earned = earned * 2;
        }
        score += earned;
        spawnFood();
        // We do NOT remove the tail, so the snake grows by one cell.
    } else {
        // No food: remove the last cell so the snake stays the same length.
        snake.pop_back();
    }

    // Did we eat a power-up sitting on the board?
    if (powerUpOnBoard && newHead.x == powerUpX && newHead.y == powerUpY) {
        powerUpOnBoard = false;
        powerUpActive = true;
        powerUpEffectLeft = POWERUP_EFFECT_MS;
        score += POWERUP_BONUS_POINTS;  // flat 50-point bonus
        // Do not spawn another one until this effect has finished.
        msUntilNextPowerUp = 0;
    }

    // Advance power-up timers by this frame's length.
    // Using the frame delay keeps the math simple (no special clock library).
    int dt = currentSpeedMs();

    // If a ★ is on the board and the player has not eaten it, tick it down.
    if (powerUpOnBoard) {
        powerUpLifetimeLeft -= dt;
        if (powerUpLifetimeLeft <= 0) {
            powerUpOnBoard = false;
            scheduleNextPowerUp();
        }
    }

    // If the bonus is running, tick it down. When it ends, schedule a new ★.
    if (powerUpActive) {
        powerUpEffectLeft -= dt;
        if (powerUpEffectLeft <= 0) {
            powerUpActive = false;
            powerUpEffectLeft = 0;
            scheduleNextPowerUp();
        }
    }

    // If nothing is on the board and no bonus is running, count down to spawn.
    if (!powerUpOnBoard && !powerUpActive) {
        msUntilNextPowerUp -= dt;
        if (msUntilNextPowerUp <= 0) {
            spawnPowerUp();
        }
    }
}

// Build one full frame as a string. Combined with moving the cursor home
// (not clearing the screen), printing this in one go keeps the board
// flicker-free. Each grid cell is two characters wide so Unicode symbols
// and ASCII fallback symbols take up the same space.
string buildFrame() {
    string frame;

    frame += colorize("======= SNAKE =======", COLOR_TITLE);
    frame += "\n";

    // Score, high score, and level on one cyan status line.
    string status = "Score: " + to_string(score);
    status += "   High: " + to_string(highScore);
    status += "   Level: " + to_string(currentLevel());
    status += "        ";  // trailing spaces hide leftover characters
    frame += colorize(status, COLOR_HUD);
    frame += "\n";

    // Live power-up indicator (time remaining, in seconds).
    if (powerUpActive) {
        int secondsLeft = (powerUpEffectLeft + 999) / 1000;  // round up
        if (secondsLeft < 1) {
            secondsLeft = 1;
        }
        string alert = "POWER-UP ON!  " + to_string(secondsLeft) + "s left     ";
        frame += colorize(alert, COLOR_POWERUP);
    } else {
        // Same width as the active message so old text does not linger.
        frame += "                            ";
    }
    frame += "\n";

    // Top border. +2 is for the left and right wall cells.
    string wall = colorize(wallGlyph(), COLOR_WALL);
    for (int i = 0; i < GRID_WIDTH + 2; i++) {
        frame += wall;
    }
    frame += "\n";

    for (int y = 0; y < GRID_HEIGHT; y++) {
        frame += wall;
        for (int x = 0; x < GRID_WIDTH; x++) {
            if (snake[0].x == x && snake[0].y == y) {
                frame += colorize(headGlyph(), COLOR_HEAD);
            } else if (isSnakeCell(x, y)) {
                frame += colorize(bodyGlyph(), COLOR_BODY);
            } else if (powerUpOnBoard && powerUpX == x && powerUpY == y) {
                frame += colorize(powerUpGlyph(), COLOR_POWERUP);
            } else if (foodX == x && foodY == y) {
                frame += colorize(foodGlyph(), COLOR_FOOD);
            } else {
                frame += emptyGlyph();
            }
        }
        frame += wall;
        frame += "\n";
    }

    // Bottom border.
    for (int i = 0; i < GRID_WIDTH + 2; i++) {
        frame += wall;
    }
    frame += "\n";

    frame += colorize("Controls: WASD or arrows to move, Q to quit.", COLOR_HUD);
    frame += "\n";
    // Use the raw symbol (no extra padding space) so this line stays
    // about as wide as the board and still explains the scoring.
    string foodSymbol = USE_ASCII_SYMBOLS ? "*" : "●";
    string powerSymbol = USE_ASCII_SYMBOLS ? "$" : "★";
    string legend = "Eat " + foodSymbol + " (10 pts).  Eat " + powerSymbol
                  + " (50 pts, then 2x + speed).";
    frame += colorize(legend, COLOR_HUD);
    frame += "\n";

    return frame;
}

void drawGame() {
    moveCursorHome();
    cout << buildFrame() << flush;
}

// Set a fixed mid-game scene used by the --preview flag (for a screenshot).
// This uses the same buildFrame() function as the real game.
void setupPreviewState() {
    snake.clear();
    // A short winding snake, heading right, so the head and body are easy
    // to tell apart in a screenshot.
    snake.push_back({8, 9});
    snake.push_back({7, 9});
    snake.push_back({6, 9});
    snake.push_back({6, 10});
    snake.push_back({6, 11});
    snake.push_back({7, 11});
    snake.push_back({8, 11});
    snake.push_back({9, 11});
    snake.push_back({10, 11});
    snake.push_back({10, 10});

    foodX = 14;
    foodY = 5;
    powerUpOnBoard = true;
    powerUpX = 4;
    powerUpY = 15;
    powerUpActive = true;
    powerUpEffectLeft = 3800;  // shows as "4s left"
    score = 120;               // level 3 (every 50 points)
    highScore = 200;
    gameOver = false;
}

// Wait for Y or N after the game ends. Returns true if the player wants
// another round. If input is not a real terminal (for example a test
// script), we just exit instead of waiting forever.
bool askPlayAgain() {
    updateHighScoreIfNeeded();

    cout << "\n";
    cout << colorize("Game over! Final score: " + to_string(score), COLOR_TITLE) << "\n";
    if (gotNewHighScore) {
        cout << colorize("NEW HIGH SCORE!", COLOR_POWERUP) << "\n";
    }
    cout << colorize("High score: " + to_string(highScore), COLOR_HUD) << "\n";
    if (playerQuit) {
        cout << "You quit the game.\n";
    }
    cout << "Play again? (y/n): " << flush;
    showCursor();

#ifndef _WIN32
    if (!isatty(STDIN_FILENO)) {
        cout << "n\n";
        return false;
    }
#endif

    while (true) {
        if (keyWasPressed()) {
            int key = readKey();
            if (key < 0) {
                return false;
            }
            int letter = tolower(key);
            if (letter == 'y') {
                hideCursor();
                return true;
            }
            if (letter == 'n' || letter == 'q') {
                return false;
            }
        }
        sleepMs(50);
    }
}

// -----------------------------------------------------------------------------
// 5. main()
// -----------------------------------------------------------------------------

int main(int argc, char* argv[]) {
    // Seed the random number generator so food and power-ups do not
    // appear in the same spots every time you play.
    srand(static_cast<unsigned int>(time(nullptr)));

    // --preview prints one mid-game frame (with color and symbols) and
    // exits. This is used to take a screenshot of the real game output.
    bool previewMode = false;
    if (argc >= 2 && string(argv[1]) == "--preview") {
        previewMode = true;
    }

    if (previewMode) {
        useAnsi = true;
        setupPreviewState();
        cout << buildFrame() << flush;
        return 0;
    }

    highScore = loadHighScore();

    setupConsole();
    signal(SIGINT, handleCtrlC);
    clearScreen();

    bool keepPlaying = true;
    while (keepPlaying) {
        startNewGame();
        clearScreen();

        // The main game loop: draw, wait, read keys, move, repeat.
        while (!gameOver) {
            drawGame();
            sleepMs(currentSpeedMs());
            handleInput();
            if (!gameOver) {
                updateGame();
            }
        }

        // Draw one last time so the collision is visible, then prompt.
        drawGame();
        keepPlaying = askPlayAgain();
    }

    restoreConsole();
    cout << "\nThanks for playing!\n";
    return 0;
}
