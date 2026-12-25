// Circuit.h
// Purpose : The complete gate-level circuit model shared by all modules.
// Input   : built by the Parser (Stage 1) through the construction methods below
// Output  : read-only view for simulation, fault generation, ATPG, reporting
//
// The data members are the Stage 0 agreement. Stage 1 added the name map, the
// per-net level table and the construction methods. Stage 3 adds only the
// connectivity helpers at the end (fanoutCount, hasBranches, branchCount,
// totalBranches, lineCount, validateConnectivity); they read the circuit and
// change nothing, so the Parser and the Stage 1 code are unaffected.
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
    std::vector<int> levels;                            // level of each net, index == NetId
    std::unordered_map<std::string, NetId> name_to_id;  // net name -> id

    // Removes everything (used by the Parser on failure).
    void clear();

    // Returns the id of the net called `name`, or INVALID_ID if it does not exist.
    NetId findNet(const std::string &name) const;

    // Returns the id of the net called `name`, creating it if needed.
    NetId getOrCreateNet(const std::string &name);

    // Adds a gate after validating its input count (E03) and that its output
    // net has no other driver (E04). Records the driver of the output net and
    // one FanoutConnection per input pin. `line` is the source line number
    // used in the returned Status.
    Status addGate(
        GateType type,
        const std::vector<NetId> &inputs,
        NetId output,
        GateId &createdGateId,
        LineId line);

    // Marks a net as a primary input/output.
    // Returns E08 if the declaration is duplicated.
    Status markPrimaryInput(NetId id, LineId line);
    Status markPrimaryOutput(NetId id, LineId line);

    // Computes evaluation_order, levels and depth (Kahn's algorithm).
    // Returns true on success. If the circuit has a combinational loop it
    // returns false and `cycle_gates` receives the gates that form one loop.
    bool finalize(std::vector<GateId> &cycle_gates);

    // ---- Stage 3 additions: connectivity support for line generation ----
    // Net::fanouts keeps meaning "gate input pins only". PO taps are added by
    // the functions below and are never stored in Net::fanouts.

    // Number of destinations of a net (spec section 4.1): gate input pins it
    // drives, plus 1 if it is also a primary output.
    // Throws std::out_of_range for an invalid id.
    int fanoutCount(NetId id) const;

    // True if the net has more than one destination. Then every destination
    // (each gate pin and the PO tap, if any) is a distinct branch line.
    bool hasBranches(NetId id) const;

    // Number of branch lines of a net: fanoutCount(id) if hasBranches(id), else 0.
    int branchCount(NetId id) const;

    // Total number of branch lines in the circuit.
    int totalBranches() const;

    // Total number of lines = nets + total branches (spec section 4.1).
    // The number of uncollapsed faults is 2 * lineCount().
    int lineCount() const;

    // Checks that the circuit is internally consistent: ids match positions,
    // name map is correct, every gate pin appears exactly once in the fanout
    // list of its net, drivers match gate outputs, and the PI/PO lists match
    // the net flags. Returns true if consistent; otherwise returns false and
    // describes the first problem in `error`.
    bool validateConnectivity(std::string &error) const;
};

#endif // FATAG_CIRCUIT_H