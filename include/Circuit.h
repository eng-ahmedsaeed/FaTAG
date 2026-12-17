// Circuit.h
// Purpose : The complete gate-level circuit model shared by all modules.
// Input   : built by the Parser (Stage 1) through the construction methods below
// Output  : read-only view for simulation, fault generation, ATPG, reporting
//
// The data members are the Stage 0 agreement. Stage 1 only ADDS the name map,
// the per-net level table and the construction methods.
#ifndef FATAG_CIRCUIT_H
#define FATAG_CIRCUIT_H

#include <string>
#include <unordered_map>
#include <vector>

#include "Common.h"
#include "Gate.h"
#include "Net.h"

struct Circuit {
    // ---- Stage 0 data (shared agreement) ----
    std::vector<Net> nets;               // index == NetId
    std::vector<Gate> gates;             // index == GateId
    std::vector<NetId> primary_inputs;   // declared INPUT order
    std::vector<NetId> primary_outputs;  // declared OUTPUT order
    // Gate output nets in topological order (PIs excluded). Filled by finalize().
    std::vector<NetId> evaluation_order;
    int depth = 0;  // maximum level; PIs are level 0

    // ---- Stage 1 additions ----
    std::vector<int> levels;                          // level of each net, index == NetId
    std::unordered_map<std::string, NetId> name_to_id;  // net name -> id

    // Removes everything (used by the Parser on failure).
    void clear();

    // Returns the id of the net called `name`, or INVALID_ID if it does not exist.
    NetId findNet(const std::string& name) const;

    // Returns the id of the net called `name`, creating it if needed.
    NetId getOrCreateNet(const std::string& name);

    // Adds a gate driving `output` from `inputs` (in netlist order).
    // Records the driver of the output net and one FanoutConnection per input pin.
    // Adds a gate after validating its input count and output driver.
Status addGate(
    GateType type,
    const std::vector<NetId>& inputs,
    NetId output,
    GateId& createdGateId,
    LineId line
);


// Marks a net as a primary input/output.
// Returns E08 if the declaration is duplicated.
Status markPrimaryInput(NetId id, LineId line);
Status markPrimaryOutput(NetId id, LineId line);

    // Computes evaluation_order, levels and depth (Kahn's algorithm).
    // Returns true on success. If the circuit has a combinational loop it
    // returns false and `cycle_gates` receives the gates that form one loop.
    bool finalize(std::vector<GateId>& cycle_gates);
};

#endif  // FATAG_CIRCUIT_H