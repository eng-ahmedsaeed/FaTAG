// LogicSimulator.h
// Purpose : Three-valued (0/1/X) simulation of a combinational circuit.
// Input   : a finalized Circuit and an input pattern (one value per PI, in
//           declared INPUT order), either as LogicValues or as text like "01x10"
// Output  : a SimulationResult with the value of every net and of the POs
//
// The circuit must have been finalized (Circuit::finalize succeeded) so that
// evaluation_order is filled. Gates are evaluated once each, in that order, by
// calling evaluateGate() from GateOperations. The Circuit is held by
// reference and must outlive the simulator.
#ifndef FATAG_LOGIC_SIMULATOR_H
#define FATAG_LOGIC_SIMULATOR_H

#include <string>
#include <vector>

#include "Circuit.h"
#include "Common.h"
#include "SimulationResult.h"

class LogicSimulator {
public:
    // Throws std::invalid_argument if the circuit is not finalized.
    explicit LogicSimulator(const Circuit &circuit);

    // Simulates one pattern. Throws std::invalid_argument if the pattern does
    // not have exactly one value per primary input.
    SimulationResult simulate(const std::vector<LogicValue> &pattern);

    // Same, with the pattern given as text (see parsePattern).
    SimulationResult simulate(const std::string &pattern);

    // Converts "0", "1", "x" or "X" characters to LogicValues. Whitespace is
    // ignored. Throws std::invalid_argument on any other character.
    static std::vector<LogicValue> parsePattern(const std::string &text);

private:
    const Circuit &circuit_;
    std::vector<LogicValue> gate_inputs_;  // reused for every gate, avoids allocations
};

#endif // FATAG_LOGIC_SIMULATOR_H