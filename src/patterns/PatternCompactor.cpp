#include "PatternCompactor.h"
#include "FaultSimulator.h"

std::vector<Pattern> compactPatterns(const Circuit &circuit, const std::vector<Line> &lines,
                                     const std::vector<Fault> &faults,
                                     const std::vector<Pattern> &patterns)
{
    //rbegin() points to the last element.
    //- rend() represents the position before the first element in reverse traversal.
    const std::vector<Pattern> reversed(patterns.rbegin(), patterns.rend());
    const FaultSimulator simulator(circuit, lines, faults);
    const FaultResults results = simulator.simulateParallelPattern(reversed, true);

    std::vector<bool> useful(reversed.size(), false);
    for (const FaultDetection &d : results.all())
        if (d.detected)
            useful[d.detecting_pattern_indices.front()] = true;

    std::vector<Pattern> kept;
    for (std::size_t i = reversed.size(); i-- > 0;)
        if (useful[i])
            kept.push_back(reversed[i]);
    return kept;
}
