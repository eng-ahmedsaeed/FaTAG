
#ifndef FATAG_FAULT_SIMULATOR_H
#define FATAG_FAULT_SIMULATOR_H

#include <vector>
#include <algorithm>
#include <unordered_set>

#include "Circuit.h"
#include "Common.h"
#include "Fault.h"
#include "Line.h"
#include "FaultInjector.h"
#include "FaultResults.h"
#include "LogicSimulator.h"
#include "SimulationResult.h"

class FaultSimulator
{
public:
    FaultSimulator(
        const Circuit &circuit,
        const std::vector<Line> &lines,
        const std::vector<Fault> &faults);

    // Original serial fault simulation.
    FaultResults simulate(
        const std::vector<std::vector<LogicValue>> &patterns,
        bool fault_dropping = true) const;

    // Parallel-pattern fault simulation.
    // Up to 64 patterns are simulated together.
    FaultResults simulateParallelPattern(
        const std::vector<std::vector<LogicValue>> &patterns,
        bool fault_dropping = true) const;

    // Parallel-fault fault simulation.
    // Up to 64 faults are simulated together for each input pattern.
    FaultResults simulateParallelFault(
        const std::vector<std::vector<LogicValue>> &patterns,
        bool fault_dropping = true) const;
    // Deductive fault simulation.
    FaultResults simulateDeductive(
        const std::vector<std::vector<LogicValue>> &patterns,
        bool fault_dropping = true) const;

private:
    const Circuit &circuit_;
    const std::vector<Line> &lines_;
    const std::vector<Fault> &faults_;

    SimulationResult simulateFaulty(
        const Fault &fault,
        const std::vector<LogicValue> &pattern) const;

    bool isDetected(
        const SimulationResult &good_result,
        const SimulationResult &faulty_result) const;
};

#endif
