// SimulationResult.cpp
// Purpose : Implementation of SimulationResult (see SimulationResult.h).
#include "SimulationResult.h"

#include <stdexcept>
#include <utility>

char logicValueToChar(LogicValue v)
{
    switch (v)
    {
    case LogicValue::ZERO:
        return '0';
    case LogicValue::ONE:
        return '1';
    case LogicValue::X:
        return 'X';
    }
    return '?';
}

SimulationResult::SimulationResult(std::vector<LogicValue> net_values,
                                   std::vector<NetId> primary_outputs)
    : net_values_(std::move(net_values)),
      primary_outputs_(std::move(primary_outputs))
{
    for (NetId id : primary_outputs_)
    {
        if (id < 0 || static_cast<std::size_t>(id) >= net_values_.size())
        {
            throw std::invalid_argument("SimulationResult: primary output id out of range");
        }
    }
}

std::size_t SimulationResult::netCount() const
{
    return net_values_.size();
}

LogicValue SimulationResult::netValue(NetId id) const
{
    return net_values_.at(static_cast<std::size_t>(id));
}

const std::vector<LogicValue> &SimulationResult::netValues() const
{
    return net_values_;
}

std::size_t SimulationResult::outputCount() const
{
    return primary_outputs_.size();
}

LogicValue SimulationResult::outputValue(std::size_t po_index) const
{
    return net_values_[static_cast<std::size_t>(primary_outputs_.at(po_index))];
}

std::vector<LogicValue> SimulationResult::outputValues() const
{
    std::vector<LogicValue> out;
    out.reserve(primary_outputs_.size());
    for (NetId id : primary_outputs_)
    {
        out.push_back(net_values_[static_cast<std::size_t>(id)]);
    }
    return out;
}

std::string SimulationResult::outputString() const
{
    std::string out;
    out.reserve(primary_outputs_.size());
    for (NetId id : primary_outputs_)
    {
        out.push_back(logicValueToChar(net_values_[static_cast<std::size_t>(id)]));
    }
    return out;
}