// Gate.h
// Purpose : Describes one logic gate in the circuit.
// Input   : filled in by the Parser / Circuit construction (Stage 1)
// Output  : plain data used by simulator, fault engine and ATPG
#ifndef FATAG_GATE_H
#define FATAG_GATE_H

#include <vector>

#include "Common.h"

struct Gate {
    GateId id = INVALID_ID;
    GateType type = GateType::BUFF;
    std::vector<NetId> inputs;  // in netlist order (matters for collapsing ties)
    NetId output = INVALID_ID;
};

#endif  // FATAG_GATE_H
