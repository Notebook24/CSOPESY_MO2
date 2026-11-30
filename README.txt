CSOPESY MCO2 - Multitasking OS Emulator
Group members: Alain, Ryan, Trisha, Karl

Entry file: src/main.cpp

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