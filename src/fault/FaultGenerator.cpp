// FaultGenerator.cpp
// Purpose : Implementation of the uncollapsed fault list (see FaultGenerator.h).
#include "FaultGenerator.h"

#include <stdexcept>
#include <string>

std::vector<Fault> generateFaults(const std::vector<Line> &lines)
{
    std::vector<Fault> faults;
    faults.reserve(lines.size() * 2);

    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        const Line &line = lines[i];

        if (line.id != static_cast<LineId>(i))
        {
            throw std::invalid_argument(
                "generateFaults: line at position " + std::to_string(i) +
                " has id " + std::to_string(line.id));
        }

        for (StuckAtValue value : {StuckAtValue::SA0, StuckAtValue::SA1})
        {
            Fault fault;
            fault.id = static_cast<FaultId>(faults.size());
            fault.line_id = line.id;
            fault.line_type = line.type;
            fault.stuck_at = value;
            faults.push_back(fault);
        }
    }

    return faults;
}

std::size_t countFaults(const std::vector<Fault> &faults, StuckAtValue value)
{
    std::size_t count = 0;
    for (const Fault &f : faults)
    {
        if (f.stuck_at == value)
        {
            ++count;
        }
    }
    return count;
}