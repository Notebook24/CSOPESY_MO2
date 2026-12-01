CSOPESY MCO2 - Multitasking OS Emulator
Group members: Alain, Ryan, Trisha, Karl

Entry file: src/main.cpp
-- How to build:
g++ -std=c++17 -Wall -Wextra -Isrc -pthread src/main.cpp src/console/*.cpp src/config/*.cpp src/memory/*.cpp src/process/*.cpp src/scheduler/*.cpp src/util/*.cpp -o csopesy
cmake -S . -B build
cmake --build build
build\csopesy.exe        (or build\Debug\csopesy.exe with Visual Studio)

Build (macOS / Linux):
  mkdir build && cd build
  cmake ..
  make
  ./csopesy

Run from the build/ folder (config.txt is copied there). First command must be
"initialize". Edit config.txt parameters only; no recompiling needed.


Commands: initialize, screen -s <name> <mem>, screen -c <name> <mem> "<instr>",
screen -r <name>, screen -ls, scheduler-start, scheduler-stop, report-util,
process-smi, vmstat, clear, exit
-- How to run:
csopesy
root:\> initialize
root:\> screen -s p1 256
root:\> screen -c p2 256 "WRITE 0x100 5; READ a 0x100; PRINT(\"a=\" + a)"
root:\> process-smi
root:\> vmstat

-- Merge order that avoids pain (To be Deleted before Submission):
Merge Dev1 first, since everyone else depends on Config, HexUtil and TimeUtil.
Then Dev3 and Dev2.
Dev4 last, since the console touches everything. Their first full build is where mismatched function names show up, so expect to fix a few signatures between Process, CpuWorker and MemoryManager::read/write