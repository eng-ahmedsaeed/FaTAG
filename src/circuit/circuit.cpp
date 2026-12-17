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