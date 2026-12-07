// Circuit.h
// Purpose : The complete gate-level circuit model shared by all modules.
// Input   : built by the Parser (Stage 1)
// Output  : read-only view for simulation, fault generation, ATPG, reporting
#ifndef FATAG_CIRCUIT_H
#define FATAG_CIRCUIT_H

#include <vector>

#include "Common.h"
#include "Gate.h"
#include "Net.h"

struct Circuit {
    std::vector<Net> nets;
    std::vector<Gate> gates;
    std::vector<NetId> primary_inputs;   // declared INPUT order
    std::vector<NetId> primary_outputs;  // declared OUTPUT order
    // Gate output nets in topological order (PIs excluded). Filled in Stage 1.
    std::vector<NetId> evaluation_order;
    int depth = 0;  // maximum level; PIs are level 0
};

#endif  // FATAG_CIRCUIT_H
