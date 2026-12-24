#include "PatternFiller.h"
#include "FaultSimulator.h"


//this function is concerned with preserving the detection
// of one specific target fault.
Pattern relaxPattern(const Circuit &circuit, const std::vector<Line> &lines,
                     const Fault &fault, Pattern pattern)
{
    //Step 1: Create a vector containing only the target fault
    const std::vector<Fault> one = {fault};
    const FaultSimulator simulator(circuit, lines, one);
    for (LogicValue &value : pattern)
    {
        const LogicValue saved = value;
        value = LogicValue::X;
        //Simulate the modified pattern
        // we used greedy algorithm, it tries each input once, in order.
        if (!simulator.simulate({pattern}, true).get(fault.id).detected)
            value = saved;
    }
    return pattern;
}

Pattern fillPattern(Pattern pattern, FillMode mode, std::mt19937 &rng)
{
    for (LogicValue &value : pattern)
    {
        if (value != LogicValue::X)
            continue;
        //Generates a random unsigned integer using the random-number generator.    
        const bool one = mode == FillMode::RANDOM && (rng() & 1u);
        value = one ? LogicValue::ONE : LogicValue::ZERO;
    }
    return pattern;
}
