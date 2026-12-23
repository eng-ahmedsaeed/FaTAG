// SimulationResult.h
// Purpose : Holds the outcome of simulating one input pattern: the value of
//           every net, plus access to the primary output values.
// Input   : built by LogicSimulator (Stage 2) from the net values it computed
// Output  : read-only access for fault simulation, ATPG and reporting
//
// NOTE: This is a minimal, proposed interface written so that LogicSimulator
// compiles. It belongs to Member 3: adopt or extend it, but keep the function
// names below, because LogicSimulator and its tests use them.
#ifndef FATAG_SIMULATION_RESULT_H
#define FATAG_SIMULATION_RESULT_H

#include <cstddef>
#include <string>
#include <vector>

#include "Common.h"

// '0', '1' or 'X'.
char logicValueToChar(LogicValue v);

class SimulationResult {
public:
    SimulationResult() = default;

    // `net_values` is indexed by NetId. `primary_outputs` lists the PO nets in
    // declared order. Throws std::invalid_argument if a PO id is out of range.
    SimulationResult(std::vector<LogicValue> net_values,
                     std::vector<NetId> primary_outputs);

    // ---- all nets ----
    std::size_t netCount() const;
    // Throws std::out_of_range for an invalid id.
    LogicValue netValue(NetId id) const;
    const std::vector<LogicValue> &netValues() const;

    // ---- primary outputs (declared order) ----
    std::size_t outputCount() const;
    // Throws std::out_of_range for an invalid index.
    LogicValue outputValue(std::size_t po_index) const;
    std::vector<LogicValue> outputValues() const;
    // PO values as text, e.g. "01X".
    std::string outputString() const;

private:
    std::vector<LogicValue> net_values_;
    std::vector<NetId> primary_outputs_;
};

#endif // FATAG_SIMULATION_RESULT_H