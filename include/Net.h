// Net.h
// Purpose : Describes one named signal (a PI or a gate output) and where it fans out.
// Input   : filled in by the Parser / Circuit construction (Stage 1)
// Output  : plain data used by every later module
#ifndef FATAG_NET_H
#define FATAG_NET_H

#include <string>
#include <vector>

#include "Common.h"

// One gate input pin driven by a net.
struct FanoutConnection {
    GateId gate_id = INVALID_ID;
    int input_index = 0;  // position in Gate::inputs
};

struct Net {
    NetId id = INVALID_ID;
    std::string name;
    bool is_primary_input = false;
    bool is_primary_output = false;
    int driver_gate_id = -1;  // -1 for primary inputs
    std::vector<FanoutConnection> fanouts;
};

#endif  // FATAG_NET_H