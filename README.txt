CSOPESY MCO2 - Multitasking OS Emulator
=======================================

Section S01, Group 4 (check these against your actual section/group)

Members:
  Trisha Mae Bendol
  Karl Kristoffer Camato
  Ryan James Malapitan
  Alain Zuriel Marcos

Entry file: src/main.cpp (creates a Console and calls run(); the console
logic is in src/console/console.cpp)


== Build ==

macOS / Linux (CMake):
  mkdir -p build && cd build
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

config.txt (one "<parameter> <value>" per line, all are required):
  num-cpu 4               cores, 1 to 128
  scheduler "rr"          fcfs or rr
  quantum-cycles 5        time slice for rr
  batch-process-freq 1    a new process every N ticks (scheduler-start)
  min-ins 100             fewest instructions per generated process
  max-ins 200             most instructions per generated process
  delays-per-exec 0       busy-wait ticks after each instruction
  max-overall-mem 4096    total memory in bytes (power of 2, 64 to 65536)
  mem-per-frame 64        frame/page size in bytes (power of 2)
  min-mem-per-proc 64     smallest generated process memory (power of 2)
  max-mem-per-proc 512    largest generated process memory (power of 2)
  replacement-policy lru  optional: fifo (default) or lru


== Commands ==

initialize                              load config.txt and start the emulator
screen -s <name> <mem>                  create a process with random instructions
                                        and open its screen
                                        (mem = power of 2, 64 to 65536 bytes)
screen -c <name> <mem> "<instr>"        create a process with 1 to 50 instructions
                                        separated by ';' (stays in the main menu)
screen -r <name>                        open a running process's screen. Prints
                                        "Process <name> not found." if finished, or
                                        the memory access violation message if it
                                        was shut down.
screen -ls                              list running, waiting and finished processes
scheduler-start / scheduler-stop        start / stop automatic process generation
                                        (scheduler-test is an alias of scheduler-start)
report-util                             save the screen -ls report to csopesy-log.txt
process-smi                             summary of memory usage and processes
vmstat [-f]                             detailed memory, paging and CPU tick counts
                                        (-f also prints the frame table)
help, clear, exit

Inside a process screen: "process-smi" shows the process's logs and
progress, "exit" returns to the main menu.


== Example ==

csopesy
root:\> initialize
root:\> screen -s p1 256
p1:\> exit
root:\> screen -c p2 256 "WRITE 0x80 5; READ a 0x80; PRINT(\"a=\" + a)"
root:\> screen -r p2
p2:\> exit
root:\> scheduler-start
root:\> process-smi
root:\> vmstat
root:\> scheduler-stop

Addresses must be inside the process's memory. A 256-byte process can use
0x0 to 0xFE; anything else shuts the process down with an access violation.
The first 64 bytes (0x0 to 0x3F) hold the process's variables.

Evicted pages are written to csopesy-backing-store.txt (in the folder you run
from) and can be opened at any time.
