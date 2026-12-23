# Windows test · Yard 01

The test builds a small C++20 desktop scene on your machine. It needs
Windows x64 and Visual Studio 2022 or newer, including
the **Desktop development with C++** workload, MSVC x64 tools and a Windows
10 or 11 SDK. Visual Studio Build Tools is sufficient. Python 3.10+ is
optional for the additional regression suite after the window closes.
The movement test and window build directly with MSVC. No Python packages, game
assets, administrator prompt or separate graphics SDK are required.

The launcher uses an existing x64 developer environment when available.
Otherwise it locates the compiler and SDK directly and sets build paths
only for the test process. It does not call the Visual Studio shell setup
script or change your system PATH.

## Run

1. Use the current main branch. If using GitHub's **Code → Download ZIP**,
   extract the whole archive to a writable folder before running anything.
2. Double-click **Windows-Test.bat** beside README.md. Leave the console open.
   It detects the compiler, runs the offscreen yard test and builds the window.
   The log should start with `launcher 3` and show five numbered stages.
3. In **Yard 01**, move the gold player with **W A S D**. Hold two keys
   together and release them. Movement should accelerate and stop smoothly.
   Try to walk through a container and the yard perimeter. Both should block
   you. Try moving diagonally along a container.
4. Press **R** to reset. Walk north to **1**, then go above container C03
   through the gap to the right of C02. Head east along the top to **2**.
   Go below C07, then turn north to **3**. The active ring is turquoise.
   Look for **ROUTE COMPLETE** and three filled progress bars.
5. Switch away with **Alt+Tab** while moving, release the key and return.
   The player should not keep walking unaided. Press **Esc** to close
   the window. Wait for the replay and any additional tests to finish.
   If Python is present, the missing update at tick 3001 is an intentional
   negative test. A final `SKIP` for unavailable Python leaves the native
   yard result valid. Look for `END Windows test` on successful exit.
6. Send **Windows-Test.log** from the folder beside the batch file, even
   if the build failed. Mention any stuck movement, visual glitches, sluggish
   input or unexpected collisions. Include a screenshot for visual problems.

A full manual pass should show `best_checkpoints=3/3`, a nonzero reset count
and `PASS headless input replay`. The replay compares state at every change
of movement input and at the end. It cannot judge how the picture looked.
Closing early can pass replay without completing the route.

The log is replaced on each run. It stays on your machine and may include
local paths in compiler diagnostics. Review before sharing. The scene keeps
only game controls and state in memory for replay and discards them on exit.

## If it fails

- **Compiler missing** — In Visual Studio Installer, modify your installation
  to add Desktop development with C++ and the SDK. If detection still fails,
  open an x64 Native Tools Command Prompt, change to the project folder and
  run `Windows-Test.bat`.
- **Additional tests skipped** — If you want the full suite, check that `py -3 --version` or `python --version`
  reports at least 3.10, then reopen the launcher.
- **Console disappears early** — Open Command Prompt in the project folder
  and run `Windows-Test.bat` there. Send the last console message with the
  log. This keeps any command processor error visible.
- **Window closes or never appears** — Send the log and the last visible
  console message. If there is no log, check that the archive is extracted
  and that the project folder is writable.

After a successful build, `build\Yard.exe` starts the scene directly.
Run the batch again for a fresh build and log.
