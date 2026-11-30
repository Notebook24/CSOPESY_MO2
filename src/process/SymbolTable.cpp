#include "process/SymbolTable.h"

// Find an existing variable and return its assigned slot
// Returns -1 if the variable does not exist
int SymbolTable::find(const std::string& name) const {
    auto it = slots_.find(name);

    if (it != slots_.end()) {
        return it->second;
    }

    return -1;
}

// Declare a new variable and assign it a slot
int SymbolTable::declare(const std::string& name) {

    // Check if the variable was already declared
    int existingSlot = find(name);

    if (existingSlot != -1) {
        return existingSlot;
    }

    // Check if all 32 slots are already occupied
    if (isFull()) {
        return -1;
    }

    // Assign the next available slot
    int newSlot = size();

    slots_[name] = newSlot;

    return newSlot;
}
