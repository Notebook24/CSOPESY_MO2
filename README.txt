-- How to build:
g++ -std=c++17 -Wall -Wextra -Isrc -pthread src/main.cpp src/console/*.cpp src/config/*.cpp src/memory/*.cpp src/process/*.cpp src/scheduler/*.cpp src/util/*.cpp -o csopesy
cmake -S . -B build
cmake --build build
build\csopesy.exe        (or build\Debug\csopesy.exe with Visual Studio)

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