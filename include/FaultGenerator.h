// FaultGenerator.h
// Purpose : Generates the uncollapsed single stuck-at fault list: one SA0 and
//           one SA1 fault on every line (every stem and every branch).
// Input   : the line list produced by generateLines() (Line.h)
// Output  : std::vector<Fault> with 2 x lines faults
//
// Fault ids are 0 .. 2*lines-1 and follow the line order:
//     id = 2 * line_id + (stuck_at == SA1 ? 1 : 0)
// so the SA0 fault of a line always comes right before its SA1 fault, and a
// fault can be looked up from its line with faultIdOf().
#ifndef FATAG_FAULT_GENERATOR_H
#define FATAG_FAULT_GENERATOR_H

#include <cstddef>
#include <vector>

#include "Fault.h"
#include "Line.h"

// Throws std::invalid_argument if lines[i].id != i (the list must be the one
// returned by generateLines()).
std::vector<Fault> generateFaults(const std::vector<Line> &lines);

// Id of the uncollapsed fault (line, value). Only valid for the list returned
// by generateFaults().
inline FaultId faultIdOf(LineId line, StuckAtValue value)
{
    return 2 * line + (value == StuckAtValue::SA1 ? 1 : 0);
}

// Number of faults in `faults` with the given stuck-at value
// (used for the "SA0 / SA1" lines of the report).
std::size_t countFaults(const std::vector<Fault> &faults, StuckAtValue value);

#endif // FATAG_FAULT_GENERATOR_H