#include "AtpgFlow.h"
#include <algorithm>
#include <ctime>
#include "ATPGValidator.h"
#include "FaultSimulator.h"
#include "PatternCompactor.h"
#include "PODEM.h"

RunResult runFlow(const Circuit &circuit, const std::vector<Line> &lines,
                  const std::vector<Fault> &faults, const RunOptions &options,
                  const std::vector<Pattern> &seeds)
{
    //This records the CPU clock count when the workflow starts.
    const std::clock_t start = std::clock();
    //Lambda function calculates the current elapsed CPU time.
    auto elapsed = [start] { return double(std::clock() - start) / CLOCKS_PER_SEC; };

    //std::mt19937 is a pseudo-random number generator.
    //Same seed → same random sequence.
    //Different seed → generally a different random sequence.
    std::mt19937 rng(options.seed);
    RunResult run;
    run.states.assign(faults.size(), FaultState::ABORTED);
    std::vector<Fault> remaining = faults;  // faults[i].id == i

    //Remove every fault from remaining whose state is no longer ABORTED.
    auto dropResolved = [&] {
        remaining.erase(std::remove_if(remaining.begin(), remaining.end(),
                            [&](const Fault &f) { return run.states[f.id] != FaultState::ABORTED; }),
                        remaining.end());
    };

    // Simulates a batch, keeps the useful patterns and drops detected faults.
    // Returns how many faults were newly detected.
    auto apply = [&](const std::vector<Pattern> &batch, bool keep_all) {
        const FaultSimulator simulator(circuit, lines, remaining);
        // betch size == 1 means exactly 1 pattern
        const FaultResults r = batch.size() == 1 ? simulator.simulateParallelFault(batch, true)
                                                 : simulator.simulateParallelPattern(batch, true);
        std::vector<bool> useful(batch.size(), keep_all);


        //This variable counts how many previously unresolved faults
        // were detected during this call to apply(). This value will later help
        // determine whether a random-pattern batch was productive.
        std::size_t found = 0;
        for (const FaultDetection &d : r.all())
        {
            if (!d.detected)
                continue;
            useful[d.detecting_pattern_indices.front()] = true;
            run.states[d.fault.id] = FaultState::DETECTED;
            //Every newly detected fault increments the counter.
            ++found;
        }
        for (std::size_t i = 0; i < batch.size(); ++i)
            if (useful[i])
                run.patterns.push_back(batch[i]);
        dropResolved();
        return found;
    };

    if (!seeds.empty())
    {
        std::vector<Pattern> filled;
        for (const Pattern &p : seeds)
            filled.push_back(fillPattern(p, options.fill, rng));
        apply(filled, options.faultsim_only);
    }

    if (!options.faultsim_only)
    {
        // Phase 1: random patterns until a batch finds nothing new.
        const Pattern unknown(circuit.primary_inputs.size(), LogicValue::X);
        while (!remaining.empty() && elapsed() < options.time_limit_s)
        {
            std::vector<Pattern> batch;
            for (int i = 0; i < 64; ++i)
                batch.push_back(fillPattern(unknown, FillMode::RANDOM, rng));
            if (apply(batch, false) == 0)
                break;
        }

        // Phase 2: PODEM for every fault still open.
        const ATPGValidator validator(circuit, lines);
        for (const Fault &fault : faults)
        {
            const double left = options.time_limit_s - elapsed();
            if (left <= 0)
                break;
            if (run.states[fault.id] != FaultState::ABORTED)
                continue;

            PODEMOptions limits;
            limits.max_backtracks = options.backtrack_limit;
            limits.timeout_ms = std::max<std::size_t>(1, static_cast<std::size_t>(left * 1000));
            PODEM podem(circuit, lines, limits);
            const ATPGFaultResult checked =
                validator.validateAll({{fault, podem.generateTest(fault)}}).results.front();

            if (checked.status == ATPGValidationStatus::PROVEN_UNDETECTABLE)
            {
                run.states[fault.id] = FaultState::UNDETECTABLE;
                dropResolved();
            }
            else if (checked.status == ATPGValidationStatus::DETECTED)
            {
                // [Stage 6 & 7 change]: PODEM now returns X bits; fill them here.
                apply({fillPattern(checked.pattern, options.fill, rng)}, false);
            }
        }
    }

    run.before_compaction = run.patterns.size();
    if (!options.faultsim_only)
        run.patterns = compactPatterns(circuit, lines, faults, run.patterns);

    const FaultSimulator simulator(circuit, lines, faults);
    run.detections = simulator.simulateParallelPattern(run.patterns, options.drop);
    for (const Fault &f : faults)
        if (run.detections.get(f.id).detected)
            run.states[f.id] = FaultState::DETECTED;

    run.cpu_seconds = elapsed();
    return run;
}
