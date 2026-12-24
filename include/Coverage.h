// Purpose: D/U/A counts, FC/TC/AE and per-category coverage.
#ifndef FATAG_COVERAGE_H
#define FATAG_COVERAGE_H

//Used to store coverage statistics grouped by gate type and circuit level.
#include <map>
#include <string>

//Provides FaultState, which Coverage needs to classify each fault.
//Coverage module needs to know the final state of each fault.
#include "AtpgFlow.h"

struct Tally { std::size_t detected = 0, total = 0; };

struct CoverageSummary {
    //Overall fault statistics
    std::size_t detected = 0, undetectable = 0, aborted = 0;

    //Statistics by stuck-at value
    Tally sa0, sa1;

    //Statistics by gate type
    std::map<std::string, Tally> by_type;

    //Statistics by circuit level
    std::map<int, Tally> by_level;
    std::size_t total() const { return detected + undetectable + aborted; }
};

// Two decimals, rounded half-up, or "N/A" when the denominator is 0.

//This function converts a fraction into a percentage string --> 80 / 100 → "80.00%"
std::string formatPercent(std::size_t numerator, std::size_t denominator);

//This function converts a GateType enum into a readable string --> GateType::AND → "AND"
const char *gateTypeName(GateType type);

//It processes the faults, calculates all statistics, and returns a CoverageSummary.
CoverageSummary computeCoverage(const Circuit &circuit, const std::vector<Line> &lines,
                                const std::vector<Fault> &faults,
                                const std::vector<FaultState> &states);
#endif
