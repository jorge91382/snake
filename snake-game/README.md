# Snake Game

A simple console Snake game written in C++. This project was made for a class assignment that asked students to create a game with C++ and an LLM (a large language model, meaning an AI assistant).

You steer a green snake around a bordered 20x20 grid, eat red food to grow and score points, and try not to hit a wall or your own tail. The game uses color and a few special symbols, and it keeps a high score on disk.

## Controls

| Key | Action |
| --- | --- |
| **W** or Up arrow | Move up |
| **A** or Left arrow | Move left |
| **S** or Down arrow | Move down |
| **D** or Right arrow | Move right |
| **Q** | Quit the current game |

After a game over, press **Y** to play again or **N** to exit.

## What you will see

| Symbol | Color | Meaning |
| --- | --- | --- |
| `@` (bright green) | Bright green | Snake head |
| `██` (green) | Green | Snake body |
| `●` | Red | Food — eat this to grow |
| `★` | Yellow | Power-up — grab it before it disappears |
| `▒▒` | Blue | Walls around the board |
| Score / High / Level | Cyan or white | The status line above the board |

If a power-up is active, a yellow **POWER-UP ON!** line also shows how many seconds are left.

## Scoring

| How you score | Points |
| --- | --- |
| Eating food (`●`) | **10** points |
| Length bonus | **+1** extra point for each body segment beyond the starting length of 3 (a longer snake earns a little more) |
| Double points | While a power-up is active, the food points and the length bonus are **doubled** |
| Eating a power-up (`★`) | **50** bonus points |
| Level up | Every **50** points the level goes up and the snake moves a little faster |
| High score | Your best score is saved in `highscore.txt` and shown in the HUD. Beat it and the game over screen says **NEW HIGH SCORE!** |

Example: if your snake is already length 6 (3 extra segments) and you eat food with no power-up, you get 10 + 3 = 13 points. With a power-up active, that same bite is worth 26 points.

## Fonts and an ASCII fallback

The game is drawn in UTF-8. A modern terminal font such as **Cascadia Mono**, **Consolas**, **DejaVu Sans Mono**, or the default font in **Windows Terminal** will show `●` and `★` correctly.

If those symbols show up as boxes, question marks, or oddly spaced characters:

1. Try running the game in Windows Terminal, or change the CLion / console font to one of the fonts above.
2. Or open `src/main.cpp`, find the line `const bool USE_ASCII_SYMBOLS = false;`, change it to `true`, and rebuild. The game will then use plain characters like `*` and `$`, and the grid will still line up.

## How to open, build, and run in CLion (Windows)

This project is set up for CLion. On Windows, CLion’s default toolchain is usually **MinGW**, and that is enough — you do not need extra libraries.

1. Install [CLion](https://www.jetbrains.com/clion/) if you do not have it yet. Students can get it free with a JetBrains student account.
2. In CLion, choose **File → Open…** and select this `snake-game` folder (the folder that contains `CMakeLists.txt`).
3. Trust the project if CLion asks, and wait for CMake to finish loading. You should see a run configuration named **snake**.
4. **Important:** CLion’s built-in Run window does not always handle live keypresses well (the game needs to read keys without you pressing Enter). Do one of the following:
   - **Recommended:** go to **Run → Edit Configurations…**, select **snake**, and enable **Emulate terminal in the output console**. Then click **Run**.
   - Or run the program in a real terminal after building it: open **Windows Terminal**, **cmd**, or **PowerShell**, go to the build folder (often `cmake-build-debug`), and run `snake.exe`.
5. Click the green Run button (or press Shift+F10).

Windows 10 and 11 can show the colors and symbols once the program turns on Virtual Terminal processing (the code does this for you). **Windows Terminal** is the most reliable place to play.

If CMake did not load, open **File → Settings → Build, Execution, Deployment → Toolchains** and make sure a MinGW or Visual Studio toolchain is selected and working.

The high score file (`highscore.txt`) is created in the folder you run the program from. In CLion that is often the build folder, such as `cmake-build-debug`.

### Building from a terminal (optional)

You can also build without clicking Run, from a terminal in this folder:

```bash
cmake -S . -B build
cmake --build build
```

On Windows with MinGW the program will be `build\snake.exe`. On macOS or Linux it will be `build/snake`.

Then run it in that same terminal (not by double-clicking, if you can help it — a double-clicked console window also works, but a terminal you already have open is easiest):

```bash
# Windows (PowerShell or cmd)
build\snake.exe

# macOS / Linux
./build/snake
```

## Platform notes

The code is cross-platform (`#ifdef _WIN32` chooses Windows or macOS/Linux code), but it was written with **Windows as the main target**:

- Colors are drawn with **ANSI escape codes** on every platform. On Windows the program first turns on `ENABLE_VIRTUAL_TERMINAL_PROCESSING`. If that is not available (a very old console), it falls back to a playable game without color instead of printing messy codes.
- Symbols are printed as UTF-8. On Windows the program also calls `SetConsoleOutputCP(CP_UTF8)`.
- On Windows it uses `<conio.h>` (`_kbhit` / `_getch`) for keyboard input and `Sleep` for timing. The board is redrawn by moving the cursor home (not by clearing the screen every frame), which avoids flicker.
- On macOS and Linux it uses `termios` for immediate keypresses, `usleep` for timing, and the same ANSI codes to move the cursor.

The game should be run in a **real terminal**. CLion’s default output console is not a full terminal unless you turn on **Emulate terminal in the output console**.

## How an LLM was used

The code and project files in this repository were developed with help from an AI assistant (an LLM). The assistant helped plan the game, write the C++ source and CMake setup, add color, symbols, the power-up, and the point system, and write these instructions so the project would open in CLion.

**Student notes (add your own comments here):**

- ...
- ...

When you submit or upload this project to GitHub, you can use the lines above to describe what you asked the AI to do, what you changed yourself, and what you learned.
