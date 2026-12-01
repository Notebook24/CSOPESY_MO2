CSOPESY MCO2 - Multitasking OS Emulator
Group members: Alain, Ryan, Trisha, Karl

Entry file: src/main.cpp (creates a Console and calls run(); the console
logic is in src/console/console.cpp)

== Build ==

macOS / Linux (CMake):
  mkdir build && cd build
  cmake ..
  make
  ./csopesy

Windows (CMake):
  cmake -S . -B build
  cmake --build build
  build\csopesy.exe        (or build\Debug\csopesy.exe with Visual Studio)

Without CMake (run from the project root):
  g++ -std=c++17 -Wall -Wextra -Isrc -pthread src/main.cpp src/console/*.cpp src/config/*.cpp src/memory/*.cpp src/process/*.cpp src/scheduler/*.cpp src/util/*.cpp -o csopesy
  (config.txt must be in the folder you run csopesy from)

== Configuration ==

Run from the build/ folder. CMake copies config.txt there; to change
parameters, edit config.txt and re-run "cmake .." (or edit build/config.txt
directly). No recompiling is needed. The first command must be "initialize".

== Commands ==

initialize                              load config.txt and start the emulator
screen -s <name> <mem>                  create a process with random instructions
                                        (mem = power of 2, 64 to 65536 bytes)
screen -c <name> <mem> "<instr>"        create a process with 1 to 50 instructions
                                        separated by ';'
screen -r <name>                        open a running process's screen
screen -ls                              list running, waiting and finished processes
scheduler-start / scheduler-stop        start / stop automatic process generation
report-util                             save the screen -ls report to csopesy-log.txt
process-smi                             summary of memory and processes
vmstat                                  detailed memory, paging and CPU tick counts
clear, exit

Inside a process screen (after screen -s, -c or -r): "process-smi" shows the
process's logs and progress, "exit" returns to the main menu.

== Example ==

csopesy
root:\> initialize
root:\> screen -s p1 256
p1:\> exit
root:\> screen -c p2 256 "WRITE 0x100 5; READ a 0x100; PRINT(\"a=\" + a)"
p2:\> exit
root:\> scheduler-start
root:\> process-smi
root:\> vmstat
root:\> scheduler-stop

Evicted pages are written to csopesy-backing-store.txt (in the folder you run
from) and can be opened at any time.