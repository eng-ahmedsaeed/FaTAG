#include "Coverage.h"
#include <cstdio>

std::string formatPercent(std::size_t numerator, std::size_t denominator)
{
    if (denominator == 0) // because We cannot divide by zero.
        return "N/A"; // This means not applicable.
    // Integer arithmetic gives exact half-up rounding.
    const unsigned long long n = numerator, d = denominator;
    const unsigned long long hundredths = (n * 20000 + d) / (2 * d);
    char text[32];
    std::snprintf(text, sizeof text, "%llu.%02llu%%", hundredths / 100, hundredths % 100);
    return text;
}

const char *gateTypeName(GateType type)
{
    switch (type)
    {
    case GateType::AND: return "AND";
    case GateType::OR: return "OR";
    case GateType::NAND: return "NAND";
    case GateType::NOR: return "NOR";
    case GateType::XOR: return "XOR";
    case GateType::XNOR: return "XNOR";
    case GateType::NOT: return "NOT";
    case GateType::BUFF: return "BUFF";
    }
    return "?";
}

CoverageSummary computeCoverage(const Circuit &circuit, const std::vector<Line> &lines,
                                const std::vector<Fault> &faults,
                                const std::vector<FaultState> &states)
{
    CoverageSummary s;
    for (std::size_t i = 0; i < faults.size(); ++i)
    {
        const Fault &f = faults[i];
        const Line &line = lines[f.line_id];
        const bool hit = states[i] == FaultState::DETECTED;
        if (hit) ++s.detected;
        else if (states[i] == FaultState::UNDETECTABLE) ++s.undetectable;
        else ++s.aborted;

        GateId gate = circuit.nets[line.source_net_id].driver_gate_id;
        if (line.isBranch() && line.destination.type == LineDestinationType::GATE_INPUT)
            gate = line.destination.gate_id;
        const std::string type = gate < 0 ? "INPUT" : gateTypeName(circuit.gates[gate].type);

        for (Tally *t : {f.stuck_at == StuckAtValue::SA0 ? &s.sa0 : &s.sa1,
                         &s.by_type[type], &s.by_level[circuit.levels[line.source_net_id]]})
        {
            ++t->total;
            if (hit) ++t->detected;
        }
    }
    return s;
}
