// LogicSimulator.cpp
// Purpose : Implementation of the three-valued logic simulator (see LogicSimulator.h).
#include "LogicSimulator.h"

#include <cctype>
#include <stdexcept>
#include <utility>

#include "GateOperations.h"

LogicSimulator::LogicSimulator(const Circuit &circuit) : circuit_(circuit)
{
    // finalize() fills evaluation_order with one entry per gate. A mismatch
    // means it was never called, or it failed because of a combinational loop.
    if (circuit_.evaluation_order.size() != circuit_.gates.size())
    {
        throw std::invalid_argument(
            "LogicSimulator: circuit is not finalized (call Circuit::finalize first)");
    }
}

SimulationResult LogicSimulator::simulate(const std::vector<LogicValue> &pattern)
{
    const std::vector<NetId> &pis = circuit_.primary_inputs;

    if (pattern.size() != pis.size())
    {
        throw std::invalid_argument(
            "LogicSimulator: pattern has " + std::to_string(pattern.size()) +
            " value(s) but the circuit has " + std::to_string(pis.size()) +
            " primary input(s)");
    }

    // Every net starts unknown; PIs get the pattern, gates overwrite their output.
    std::vector<LogicValue> values(circuit_.nets.size(), LogicValue::X);

    for (std::size_t i = 0; i < pis.size(); ++i)
    {
        values[static_cast<std::size_t>(pis[i])] = pattern[i];
    }

    for (NetId out : circuit_.evaluation_order)
    {
        const Net &net = circuit_.nets[static_cast<std::size_t>(out)];
        const Gate &gate = circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

        gate_inputs_.clear();
        for (NetId in : gate.inputs)
        {
            gate_inputs_.push_back(values[static_cast<std::size_t>(in)]);
        }

        values[static_cast<std::size_t>(out)] = evaluateGate(gate.type, gate_inputs_);
    }

    return SimulationResult(std::move(values), circuit_.primary_outputs);
}

SimulationResult LogicSimulator::simulate(const std::string &pattern)
{
    return simulate(parsePattern(pattern));
}

std::vector<LogicValue> LogicSimulator::parsePattern(const std::string &text)
{
    std::vector<LogicValue> out;
    out.reserve(text.size());

    for (char ch : text)
    {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isspace(c) != 0)
        {
            continue;
        }
        if (ch == '0')
        {
            out.push_back(LogicValue::ZERO);
        }
        else if (ch == '1')
        {
            out.push_back(LogicValue::ONE);
        }
        else if (ch == 'x' || ch == 'X')
        {
            out.push_back(LogicValue::X);
        }
        else
        {
            throw std::invalid_argument(
                std::string("LogicSimulator: invalid pattern character '") + ch + "'");
        }
    }
    return out;
}