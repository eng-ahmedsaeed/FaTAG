// FaultCollapser.cpp
// Purpose : Implementation of structural equivalence collapsing (see FaultCollapser.h).
#include "FaultCollapser.h"

#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

// ---- union-find over fault indices (index = 2 * line_id + stuck-at value) ----
class DisjointSets {
public:
    explicit DisjointSets(std::size_t n) : parent_(n)
    {
        std::iota(parent_.begin(), parent_.end(), 0);
    }

    std::size_t find(std::size_t x)
    {
        while (parent_[x] != x)
        {
            parent_[x] = parent_[parent_[x]];  // path halving
            x = parent_[x];
        }
        return x;
    }

    void unite(std::size_t a, std::size_t b)
    {
        a = find(a);
        b = find(b);
        if (a != b)
        {
            parent_[b] = a;
        }
    }

private:
    std::vector<std::size_t> parent_;
};

std::size_t faultIndex(LineId line, int value)
{
    return 2 * static_cast<std::size_t>(line) + static_cast<std::size_t>(value);
}

// Equivalence rules of a gate as (input value, output value) pairs.
std::vector<std::pair<int, int>> rulesFor(GateType type)
{
    switch (type)
    {
    case GateType::AND:  return {{0, 0}};
    case GateType::NAND: return {{0, 1}};
    case GateType::OR:   return {{1, 1}};
    case GateType::NOR:  return {{1, 0}};
    case GateType::NOT:  return {{0, 1}, {1, 0}};
    case GateType::BUFF: return {{0, 0}, {1, 1}};
    case GateType::XOR:
    case GateType::XNOR: return {};
    }
    return {};
}

// Which line sits on each gate input pin and on each net's stem.
struct LineMap {
    std::vector<LineId> stem_line;             // index == NetId
    std::vector<std::size_t> pin_offset;       // gate g's first pin in pin_line
    std::vector<LineId> pin_line;              // flat, index == pin_offset[g] + pin

    LineId pin(GateId g, std::size_t i) const
    {
        return pin_line[pin_offset[static_cast<std::size_t>(g)] + i];
    }
};

LineMap buildLineMap(const Circuit &circuit, const std::vector<Line> &lines)
{
    LineMap map;
    map.stem_line.assign(circuit.nets.size(), INVALID_ID);
    map.pin_offset.assign(circuit.gates.size() + 1, 0);

    for (std::size_t g = 0; g < circuit.gates.size(); ++g)
    {
        map.pin_offset[g + 1] = map.pin_offset[g] + circuit.gates[g].inputs.size();
    }
    map.pin_line.assign(map.pin_offset.back(), INVALID_ID);

    for (const Line &line : lines)
    {
        if (line.source_net_id < 0 ||
            static_cast<std::size_t>(line.source_net_id) >= circuit.nets.size())
        {
            throw std::invalid_argument("collapseFaults: line has an invalid source net");
        }

        if (line.isStem())
        {
            map.stem_line[static_cast<std::size_t>(line.source_net_id)] = line.id;
        }
        else if (line.destination.type == LineDestinationType::GATE_INPUT)
        {
            const GateId g = line.destination.gate_id;
            const int pin = line.destination.input_index;

            if (g < 0 || static_cast<std::size_t>(g) >= circuit.gates.size() || pin < 0 ||
                static_cast<std::size_t>(pin) >= circuit.gates[static_cast<std::size_t>(g)].inputs.size())
            {
                throw std::invalid_argument("collapseFaults: branch has an invalid destination");
            }

            LineId &slot = map.pin_line[map.pin_offset[static_cast<std::size_t>(g)] +
                                        static_cast<std::size_t>(pin)];
            if (slot != INVALID_ID)
            {
                throw std::invalid_argument("collapseFaults: two branches reach the same gate pin");
            }
            slot = line.id;
        }
        // PRIMARY_OUTPUT branches are not on any gate pin, so they take part in no rule.
    }

    for (std::size_t n = 0; n < circuit.nets.size(); ++n)
    {
        if (map.stem_line[n] == INVALID_ID)
        {
            throw std::invalid_argument("collapseFaults: net '" + circuit.nets[n].name + "' has no stem line");
        }
    }

    // A pin with no branch is driven directly by the stem (fanout 1).
    for (std::size_t g = 0; g < circuit.gates.size(); ++g)
    {
        const Gate &gate = circuit.gates[g];
        for (std::size_t i = 0; i < gate.inputs.size(); ++i)
        {
            LineId &slot = map.pin_line[map.pin_offset[g] + i];
            if (slot != INVALID_ID)
            {
                continue;
            }
            const NetId net = gate.inputs[i];
            if (circuit.hasBranches(net))
            {
                throw std::invalid_argument("collapseFaults: branch missing for net '" +
                                            circuit.nets[static_cast<std::size_t>(net)].name + "'");
            }
            slot = map.stem_line[static_cast<std::size_t>(net)];
        }
    }

    return map;
}

} // namespace

CollapseResult collapseFaults(const Circuit &circuit,
                              const std::vector<Line> &lines,
                              const std::vector<Fault> &uncollapsed,
                              CollapseMode mode)
{
    // ---- validate the inputs ----
    if (static_cast<int>(lines.size()) != circuit.lineCount())
    {
        throw std::invalid_argument("collapseFaults: line list does not match the circuit");
    }
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        if (lines[i].id != static_cast<LineId>(i))
        {
            throw std::invalid_argument("collapseFaults: line ids must be 0..n-1 in order");
        }
    }
    if (uncollapsed.size() != 2 * lines.size())
    {
        throw std::invalid_argument("collapseFaults: fault list is not the uncollapsed list of these lines");
    }
    for (std::size_t i = 0; i < uncollapsed.size(); ++i)
    {
        const Fault &f = uncollapsed[i];
        const StuckAtValue expected = (i % 2 == 0) ? StuckAtValue::SA0 : StuckAtValue::SA1;
        if (f.id != static_cast<FaultId>(i) || f.line_id != static_cast<LineId>(i / 2) ||
            f.stuck_at != expected)
        {
            throw std::invalid_argument("collapseFaults: fault list is not the uncollapsed list of these lines");
        }
    }
    if (circuit.levels.size() != circuit.nets.size())
    {
        throw std::invalid_argument("collapseFaults: circuit is not finalized (levels missing)");
    }

    CollapseResult result;

    // ---- --collapse none ----
    if (mode == CollapseMode::NONE)
    {
        result.faults = uncollapsed;
        result.representative_of.resize(uncollapsed.size());
        std::iota(result.representative_of.begin(), result.representative_of.end(), 0);
        return result;
    }

    // ---- equivalence collapsing ----
    const LineMap map = buildLineMap(circuit, lines);
    const std::size_t fault_count = uncollapsed.size();

    DisjointSets sets(fault_count);
    // has_parent[f] is true if f is merged into a fault nearer the inputs
    // (an output fault, or a non-first input fault, of some gate rule).
    std::vector<char> has_parent(fault_count, 0);

    for (const Gate &gate : circuit.gates)
    {
        const LineId out_line = map.stem_line[static_cast<std::size_t>(gate.output)];

        for (const auto &rule : rulesFor(gate.type))
        {
            const int in_value = rule.first;
            const int out_value = rule.second;

            // The kept fault of this gate: first input, in_value.
            const std::size_t keep = faultIndex(map.pin(gate.id, 0), in_value);

            for (std::size_t i = 1; i < gate.inputs.size(); ++i)
            {
                const std::size_t other = faultIndex(map.pin(gate.id, i), in_value);
                sets.unite(keep, other);
                has_parent[other] = 1;
            }

            const std::size_t out = faultIndex(out_line, out_value);
            sets.unite(keep, out);
            has_parent[out] = 1;
        }
    }

    // ---- choose one representative per class among the faults with no parent ----
    auto sourceLevel = [&](std::size_t f)
    {
        const Line &line = lines[f / 2];
        return circuit.levels[static_cast<std::size_t>(line.source_net_id)];
    };
    auto better = [&](std::size_t a, std::size_t b)  // is a a better representative than b?
    {
        if (sourceLevel(a) != sourceLevel(b))
            return sourceLevel(a) < sourceLevel(b);
        return a < b;  // same net level: lower line id, then SA0 before SA1
    };

    std::vector<long long> best(fault_count, -1);
    for (std::size_t f = 0; f < fault_count; ++f)
    {
        if (has_parent[f])
        {
            continue;
        }
        const std::size_t root = sets.find(f);
        if (best[root] < 0 || better(f, static_cast<std::size_t>(best[root])))
        {
            best[root] = static_cast<long long>(f);
        }
    }

    // ---- number the representatives in uncollapsed-id order ----
    std::vector<FaultId> new_id(fault_count, INVALID_ID);
    for (std::size_t f = 0; f < fault_count; ++f)
    {
        const long long rep = best[sets.find(f)];
        if (rep < 0)
        {
            throw std::logic_error("collapseFaults: an equivalence class has no representative");
        }
        if (static_cast<std::size_t>(rep) == f)
        {
            Fault kept = uncollapsed[f];
            kept.id = static_cast<FaultId>(result.faults.size());
            new_id[f] = kept.id;
            result.faults.push_back(kept);
        }
    }

    result.representative_of.resize(fault_count);
    for (std::size_t f = 0; f < fault_count; ++f)
    {
        result.representative_of[f] = new_id[static_cast<std::size_t>(best[sets.find(f)])];
    }

    return result;
}