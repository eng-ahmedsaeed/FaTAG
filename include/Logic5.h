
#ifndef FATAG_LOGIC5_H
#define FATAG_LOGIC5_H

#include <vector>
#include "Common.h"

// Five-valued logic used exclusively by ATPG.
enum class Logic5Value {
    ZERO,
    ONE,
    X,
    D,
    D_BAR
};

// Basic five-valued operations.
Logic5Value logic5Not(Logic5Value value);

Logic5Value evaluateGate5(
    GateType type,
    const std::vector<Logic5Value>& inputs
);

// Convert a five-valued value to a readable string.
const char* logic5ToString(Logic5Value value);

#endif // FATAG_LOGIC5_H
