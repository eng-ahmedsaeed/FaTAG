
#ifndef FATAG_GATE_OPERATIONS_H
#define FATAG_GATE_OPERATIONS_H

#include <vector>
#include "Common.h"

// Evaluates a logic gate using three-valued logic (ZERO, ONE, X).
// Throws std::invalid_argument if the gate receives an invalid input count.
LogicValue evaluateGate(
    GateType type,
    const std::vector<LogicValue>& inputs
);

#endif // FATAG_GATE_OPERATIONS_H
