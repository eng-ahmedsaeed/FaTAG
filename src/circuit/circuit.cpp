// Circuit.cpp
// Purpose : Circuit construction, topological ordering, levelization and
//           combinational-loop detection (see Circuit.h).
#include "Circuit.h"

#include <algorithm>
namespace
{
    bool validInputCount(GateType type, std::size_t count)
    {
        switch (type)
        {
        case GateType::AND:
        case GateType::OR:
        case GateType::NAND:
        case GateType::NOR:
        case GateType::XOR:
        case GateType::XNOR:
            return count >= 2;

        case GateType::NOT:
        case GateType::BUFF:
            return count == 1;
        }

        return false;
    }
}

void Circuit::clear()
{
    *this = Circuit();
}

NetId Circuit::findNet(const std::string &name) const
{
    const auto it = name_to_id.find(name);
    return it == name_to_id.end() ? INVALID_ID : it->second;
}

NetId Circuit::getOrCreateNet(const std::string &name)
{
    const auto it = name_to_id.find(name);
    if (it != name_to_id.end())
        return it->second;

    Net net;
    net.id = static_cast<NetId>(nets.size());
    net.name = name;
    nets.push_back(net);
    name_to_id.emplace(name, net.id);
    return net.id;
}

Status Circuit::addGate(
    GateType type,
    const std::vector<NetId> &inputs,
    NetId output,
    GateId &createdGateId,
    LineId line)
{
    createdGateId = INVALID_ID;

    // E03: Wrong number of gate inputs
    if (!validInputCount(type, inputs.size()))
    {
        return {
            ErrorCode::E03,
            line,
            "Wrong number of inputs for gate"};
    }

    // E04: Duplicate driver
    const Net &outputNet = nets[static_cast<std::size_t>(output)];

    if (outputNet.driver_gate_id != INVALID_ID ||
        outputNet.is_primary_input)
    {
        return {
            ErrorCode::E04,
            line,
            "Duplicate driver: " + outputNet.name};
    }

    // Create gate
    Gate gate;

    gate.id = static_cast<GateId>(gates.size());
    gate.type = type;
    gate.inputs = inputs;
    gate.output = output;

    gates.push_back(gate);

    // Assign driver
    nets[static_cast<std::size_t>(output)].driver_gate_id = gate.id;

    // Register fanout connections
    for (std::size_t i = 0; i < inputs.size(); ++i)
    {
        FanoutConnection fc;

        fc.gate_id = gate.id;
        fc.input_index = static_cast<int>(i);

        nets[static_cast<std::size_t>(inputs[i])].fanouts.push_back(fc);
    }

    createdGateId = gate.id;

    return Status{};
}

Status Circuit::markPrimaryInput(NetId id, LineId line)
{
    Net &net = nets[static_cast<std::size_t>(id)];

    // E08: Duplicate INPUT declaration
    if (net.is_primary_input)
    {
        return {
            ErrorCode::E08,
            line,
            "Duplicate INPUT declaration: " + net.name};
    }

    net.is_primary_input = true;

    primary_inputs.push_back(id);

    return Status{};
}
Status Circuit::markPrimaryOutput(NetId id, LineId line)
{
    Net &net = nets[static_cast<std::size_t>(id)];

    // E08: Duplicate OUTPUT declaration
    if (net.is_primary_output)
    {
        return {
            ErrorCode::E08,
            line,
            "Duplicate OUTPUT declaration: " + net.name};
    }

    net.is_primary_output = true;

    primary_outputs.push_back(id);

    return Status{};
}

bool Circuit::finalize(std::vector<GateId> &cycle_gates)
{
    cycle_gates.clear();
    evaluation_order.clear();
    depth = 0;
    levels.assign(nets.size(), 0);

    const std::size_t gate_count = gates.size();

    // indegree[g] = number of input pins of g that are driven by another gate.
    std::vector<int> indegree(gate_count, 0);
    for (const Gate &g : gates)
    {
        for (NetId in : g.inputs)
        {
            if (nets[static_cast<std::size_t>(in)].driver_gate_id >= 0)
            {
                ++indegree[static_cast<std::size_t>(g.id)];
            }
        }
    }

    // Kahn's algorithm. `order` doubles as the FIFO queue.
    std::vector<GateId> order;
    order.reserve(gate_count);
    for (const Gate &g : gates)
    {
        if (indegree[static_cast<std::size_t>(g.id)] == 0)
            order.push_back(g.id);
    }

    for (std::size_t head = 0; head < order.size(); ++head)
    {
        const Gate &g = gates[static_cast<std::size_t>(order[head])];

        int max_in = 0;
        for (NetId in : g.inputs)
        {
            max_in = std::max(max_in, levels[static_cast<std::size_t>(in)]);
        }
        const int level = max_in + 1;
        levels[static_cast<std::size_t>(g.output)] = level;
        depth = std::max(depth, level);

        for (const FanoutConnection &fc : nets[static_cast<std::size_t>(g.output)].fanouts)
        {
            if (--indegree[static_cast<std::size_t>(fc.gate_id)] == 0)
            {
                order.push_back(fc.gate_id);
            }
        }
    }

    if (order.size() == gate_count)
    {
        evaluation_order.reserve(gate_count);
        for (GateId gid : order)
        {
            evaluation_order.push_back(gates[static_cast<std::size_t>(gid)].output);
        }
        return true;
    }

    // ---- Combinational loop: extract one cycle ----
    // Gates never processed are on a loop or downstream of one. Every such gate
    // has at least one unprocessed predecessor, so walking backwards from any
    // of them must eventually revisit a gate; that revisit closes a cycle.
    std::vector<char> processed(gate_count, 0);
    for (GateId gid : order)
        processed[static_cast<std::size_t>(gid)] = 1;

    GateId cur = INVALID_ID;
    for (const Gate &g : gates)
    {
        if (!processed[static_cast<std::size_t>(g.id)])
        {
            cur = g.id;
            break;
        }
    }

    std::vector<int> position(gate_count, -1);
    std::vector<GateId> path;
    while (cur != INVALID_ID && position[static_cast<std::size_t>(cur)] < 0)
    {
        position[static_cast<std::size_t>(cur)] = static_cast<int>(path.size());
        path.push_back(cur);

        GateId next = INVALID_ID;
        for (NetId in : gates[static_cast<std::size_t>(cur)].inputs)
        {
            const GateId d = nets[static_cast<std::size_t>(in)].driver_gate_id;
            if (d >= 0 && !processed[static_cast<std::size_t>(d)])
            {
                next = d;
                break;
            }
        }
        cur = next;
    }

    if (cur != INVALID_ID)
    {
        cycle_gates.assign(path.begin() + position[static_cast<std::size_t>(cur)], path.end());
    }
    return false;
}
// ---------------------------------------------------------------------------
// Stage 3 additions: connectivity support for line generation
// ---------------------------------------------------------------------------

int Circuit::fanoutCount(NetId id) const
{
    const Net &net = nets.at(static_cast<std::size_t>(id));

    // Gate input pins driven by the net, plus 1 for a primary output tap.
    return static_cast<int>(net.fanouts.size()) + (net.is_primary_output ? 1 : 0);
}

bool Circuit::hasBranches(NetId id) const
{
    return fanoutCount(id) > 1;
}

int Circuit::branchCount(NetId id) const
{
    return hasBranches(id) ? fanoutCount(id) : 0;
}

int Circuit::totalBranches() const
{
    int total = 0;

    for (std::size_t i = 0; i < nets.size(); ++i)
    {
        total += branchCount(static_cast<NetId>(i));
    }

    return total;
}

int Circuit::lineCount() const
{
    return static_cast<int>(nets.size()) + totalBranches();
}

bool Circuit::validateConnectivity(std::string &error) const
{
    error.clear();

    auto fail = [&error](const std::string &message)
    {
        error = message;
        return false;
    };

    const std::size_t net_count = nets.size();
    const std::size_t gate_count = gates.size();

    // ---- nets: id matches position, name map is correct ----
    for (std::size_t i = 0; i < net_count; ++i)
    {
        const Net &net = nets[i];

        if (net.id != static_cast<NetId>(i))
        {
            return fail("net at position " + std::to_string(i) +
                        " has id " + std::to_string(net.id));
        }

        const auto it = name_to_id.find(net.name);
        if (it == name_to_id.end() || it->second != net.id)
        {
            return fail("name map does not match net '" + net.name + "'");
        }
    }

    if (name_to_id.size() != net_count)
    {
        return fail("name map has " + std::to_string(name_to_id.size()) +
                    " entries but the circuit has " + std::to_string(net_count) + " nets");
    }

    // ---- gates: id, input count, output driver, input net ids ----
    // pin_offset[g] = index of gate g's first input pin in a flat pin array.
    std::vector<std::size_t> pin_offset(gate_count + 1, 0);

    for (std::size_t g = 0; g < gate_count; ++g)
    {
        const Gate &gate = gates[g];

        if (gate.id != static_cast<GateId>(g))
        {
            return fail("gate at position " + std::to_string(g) +
                        " has id " + std::to_string(gate.id));
        }

        if (!validInputCount(gate.type, gate.inputs.size()))
        {
            return fail("gate " + std::to_string(g) + " has an invalid number of inputs");
        }

        if (gate.output < 0 || static_cast<std::size_t>(gate.output) >= net_count)
        {
            return fail("gate " + std::to_string(g) + " has an invalid output net");
        }

        if (nets[static_cast<std::size_t>(gate.output)].driver_gate_id != gate.id)
        {
            return fail("net '" + nets[static_cast<std::size_t>(gate.output)].name +
                        "' does not record gate " + std::to_string(g) + " as its driver");
        }

        for (NetId in : gate.inputs)
        {
            if (in < 0 || static_cast<std::size_t>(in) >= net_count)
            {
                return fail("gate " + std::to_string(g) + " has an invalid input net");
            }
        }

        pin_offset[g + 1] = pin_offset[g] + gate.inputs.size();
    }

    // ---- nets: drivers ----
    for (std::size_t i = 0; i < net_count; ++i)
    {
        const Net &net = nets[i];

        if (net.driver_gate_id != INVALID_ID)
        {
            if (net.driver_gate_id < 0 ||
                static_cast<std::size_t>(net.driver_gate_id) >= gate_count ||
                gates[static_cast<std::size_t>(net.driver_gate_id)].output != net.id)
            {
                return fail("net '" + net.name + "' has an invalid driver gate");
            }

            if (net.is_primary_input)
            {
                return fail("primary input '" + net.name + "' is also driven by a gate");
            }
        }
        else if (!net.is_primary_input)
        {
            return fail("net '" + net.name + "' is neither a primary input nor driven by a gate");
        }
    }

    // ---- PI / PO lists match the net flags ----
    {
        std::vector<char> seen(net_count, 0);
        std::size_t flagged = 0;

        for (const Net &net : nets)
        {
            if (net.is_primary_input)
            {
                ++flagged;
            }
        }

        for (NetId id : primary_inputs)
        {
            if (id < 0 || static_cast<std::size_t>(id) >= net_count)
            {
                return fail("primary input list contains an invalid net id");
            }
            if (!nets[static_cast<std::size_t>(id)].is_primary_input)
            {
                return fail("net '" + nets[static_cast<std::size_t>(id)].name +
                            "' is in the primary input list but not flagged");
            }
            if (seen[static_cast<std::size_t>(id)])
            {
                return fail("net '" + nets[static_cast<std::size_t>(id)].name +
                            "' appears twice in the primary input list");
            }
            seen[static_cast<std::size_t>(id)] = 1;
        }

        if (flagged != primary_inputs.size())
        {
            return fail("some nets are flagged as primary inputs but missing from the list");
        }
    }

    {
        std::vector<char> seen(net_count, 0);
        std::size_t flagged = 0;

        for (const Net &net : nets)
        {
            if (net.is_primary_output)
            {
                ++flagged;
            }
        }

        for (NetId id : primary_outputs)
        {
            if (id < 0 || static_cast<std::size_t>(id) >= net_count)
            {
                return fail("primary output list contains an invalid net id");
            }
            if (!nets[static_cast<std::size_t>(id)].is_primary_output)
            {
                return fail("net '" + nets[static_cast<std::size_t>(id)].name +
                            "' is in the primary output list but not flagged");
            }
            if (seen[static_cast<std::size_t>(id)])
            {
                return fail("net '" + nets[static_cast<std::size_t>(id)].name +
                            "' appears twice in the primary output list");
            }
            seen[static_cast<std::size_t>(id)] = 1;
        }

        if (flagged != primary_outputs.size())
        {
            return fail("some nets are flagged as primary outputs but missing from the list");
        }
    }

    // ---- fanouts: every gate input pin appears exactly once ----
    std::vector<char> pin_seen(pin_offset[gate_count], 0);
    std::size_t fanout_total = 0;

    for (std::size_t i = 0; i < net_count; ++i)
    {
        const Net &net = nets[i];

        for (const FanoutConnection &fc : net.fanouts)
        {
            if (fc.gate_id < 0 || static_cast<std::size_t>(fc.gate_id) >= gate_count)
            {
                return fail("net '" + net.name + "' has a fanout with an invalid gate id");
            }

            const Gate &gate = gates[static_cast<std::size_t>(fc.gate_id)];

            if (fc.input_index < 0 ||
                static_cast<std::size_t>(fc.input_index) >= gate.inputs.size())
            {
                return fail("net '" + net.name + "' has a fanout with an invalid input index");
            }

            if (gate.inputs[static_cast<std::size_t>(fc.input_index)] != net.id)
            {
                return fail("fanout of net '" + net.name + "' does not match the input of gate " +
                            std::to_string(fc.gate_id));
            }

            const std::size_t pin = pin_offset[static_cast<std::size_t>(fc.gate_id)] +
                                    static_cast<std::size_t>(fc.input_index);

            if (pin_seen[pin])
            {
                return fail("net '" + net.name + "' lists input pin " +
                            std::to_string(fc.input_index) + " of gate " +
                            std::to_string(fc.gate_id) + " more than once");
            }

            pin_seen[pin] = 1;
            ++fanout_total;
        }
    }

    if (fanout_total != pin_offset[gate_count])
    {
        return fail("some gate input pins are missing from the fanout lists");
    }

    return true;
}