#pragma once

// What happened after running one instruction.
enum class StepResult {
    Continue, // process is still running normally
    Blocked,  // cannot continue now (e.g. SLEEP): put it back in the queue
    Finished  // process is done OR was shut down: do NOT put it back in the queue
};