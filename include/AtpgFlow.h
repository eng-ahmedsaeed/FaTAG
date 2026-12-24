// Purpose: runs seed vectors, random patterns, PODEM, fault dropping and compaction.
#ifndef FATAG_ATPG_FLOW_H
#define FATAG_ATPG_FLOW_H
#include <cstdint>
#include "FaultResults.h"
#include "PatternFiller.h"

//This structure contains the configuration of one program run.
struct RunOptions {
    //If true, perform fault simulation without running ATPG.
    bool faultsim_only = false;

    //Enable fault dropping during the final simulation.
    bool drop = true;

    //How to replace X values with binary values.
    FillMode fill = FillMode::RANDOM;

    //Initial seed for the random-number generator.
    std::uint32_t seed = 1;

    //Maximum backtracking attempts allowed by PODEM.
    std::size_t backtrack_limit = 1000;

    //Overall time budget in seconds.
    double time_limit_s = 60.0;
};

enum class FaultState { DETECTED, UNDETECTABLE, ABORTED };

struct RunResult {
    std::vector<Pattern> patterns;
    std::size_t before_compaction = 0;
    std::vector<FaultState> states;  // same order as the fault list
    FaultResults detections;         // against the final patterns
    double cpu_seconds = 0.0;
};

RunResult runFlow(const Circuit &circuit, const std::vector<Line> &lines,
                  const std::vector<Fault> &faults, const RunOptions &options,
                  const std::vector<Pattern> &seeds);
#endif
