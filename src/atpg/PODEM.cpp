
#include "PODEM.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <stdexcept>
#include <utility>

namespace {

using Clock = std::chrono::steady_clock;

struct ImplicationState {
    std::vector<Logic5Value> nets;
    std::vector<Logic5Value> outputs;
};

struct Objective {
    NetId net = INVALID_ID;
    int value = -1;
};

enum class SearchResult {
    FOUND,
    EXHAUSTED,
    ABORTED
};

int toBit(Logic5Value value, bool faulty) {
    switch (value) {
        case Logic5Value::ZERO:  return 0;
        case Logic5Value::ONE:   return 1;
        case Logic5Value::X:     return -1;
        case Logic5Value::D:     return faulty ? 0 : 1;
        case Logic5Value::D_BAR: return faulty ? 1 : 0;
    }

    throw std::invalid_argument("Invalid Logic5 value.");
}

Logic5Value fromBits(int good, int faulty) {
    if (good < 0 || faulty < 0)
        return Logic5Value::X;

    if (good == 0 && faulty == 0)
        return Logic5Value::ZERO;

    if (good == 1 && faulty == 1)
        return Logic5Value::ONE;

    if (good == 1 && faulty == 0)
        return Logic5Value::D;

    return Logic5Value::D_BAR;
}

bool isX(Logic5Value value) {
    return value == Logic5Value::X;
}

bool isD(Logic5Value value) {
    return value == Logic5Value::D ||
           value == Logic5Value::D_BAR;
}

bool validNet(const Circuit& circuit, NetId id) {
    return id >= 0 &&
        static_cast<std::size_t>(id) < circuit.nets.size();
}

bool validGate(const Circuit& circuit, GateId id) {
    return id >= 0 &&
        static_cast<std::size_t>(id) < circuit.gates.size();
}

const Line& findLine(
    const std::vector<Line>& lines,
    LineId id
) {
    auto it = std::find_if(
        lines.begin(),
        lines.end(),
        [id](const Line& line) {
            return line.id == id;
        }
    );

    if (it == lines.end())
        throw std::invalid_argument("PODEM: unknown fault line.");

    return *it;
}

Logic5Value applyFault(
    Logic5Value value,
    const Fault& fault
) {
    const int good = toBit(value, false);

    const int stuck =
        fault.stuck_at == StuckAtValue::SA0 ? 0 : 1;

    return fromBits(good, stuck);
}

int evaluateBit(
    GateType type,
    const std::vector<int>& inputs
) {
    switch (type) {
        case GateType::AND:
        case GateType::NAND: {
            bool unknown = false;

            for (int value : inputs) {
                if (value == 0)
                    return type == GateType::AND ? 0 : 1;

                if (value < 0)
                    unknown = true;
            }

            if (unknown)
                return -1;

            return type == GateType::AND ? 1 : 0;
        }

        case GateType::OR:
        case GateType::NOR: {
            bool unknown = false;

            for (int value : inputs) {
                if (value == 1)
                    return type == GateType::OR ? 1 : 0;

                if (value < 0)
                    unknown = true;
            }

            if (unknown)
                return -1;

            return type == GateType::OR ? 0 : 1;
        }

        case GateType::XOR:
        case GateType::XNOR: {
            int parity = 0;

            for (int value : inputs) {
                if (value < 0)
                    return -1;

                parity ^= value;
            }

            if (type == GateType::XNOR)
                parity ^= 1;

            return parity;
        }

        case GateType::NOT:
            if (inputs.size() != 1)
                throw std::invalid_argument("NOT requires one input.");

            return inputs[0] < 0 ? -1 : !inputs[0];

        case GateType::BUFF:
            if (inputs.size() != 1)
                throw std::invalid_argument("BUFF requires one input.");

            return inputs[0];
    }

    throw std::invalid_argument("PODEM: unsupported gate type.");
}

Logic5Value evaluateFiveValued(
    GateType type,
    const std::vector<Logic5Value>& inputs
) {
    std::vector<int> good;
    std::vector<int> faulty;

    for (Logic5Value value : inputs) {
        good.push_back(toBit(value, false));
        faulty.push_back(toBit(value, true));
    }

    return fromBits(
        evaluateBit(type, good),
        evaluateBit(type, faulty)
    );
}

ImplicationState imply(
    const Circuit& circuit,
    const Fault& fault,
    const Line& line,
    const std::vector<Logic5Value>& pattern
) {
    ImplicationState state;

    state.nets.assign(circuit.nets.size(), Logic5Value::X);
    state.outputs.assign(
        circuit.primary_outputs.size(),
        Logic5Value::X
    );

    for (std::size_t i = 0; i < pattern.size(); ++i) {
        NetId id = circuit.primary_inputs[i];

        if (!validNet(circuit, id))
            throw std::invalid_argument("PODEM: invalid PI net.");

        state.nets[id] = pattern[i];
    }

    for (NetId outputNet : circuit.evaluation_order) {
        if (!validNet(circuit, outputNet))
            throw std::invalid_argument("PODEM: invalid evaluation net.");

        const GateId gateId =
            circuit.nets[outputNet].driver_gate_id;

        if (!validGate(circuit, gateId))
            throw std::invalid_argument("PODEM: invalid gate driver.");

        const Gate& gate = circuit.gates[gateId];

        std::vector<Logic5Value> inputs;
        inputs.reserve(gate.inputs.size());

        for (std::size_t pin = 0; pin < gate.inputs.size(); ++pin) {
            NetId inputNet = gate.inputs[pin];

            if (!validNet(circuit, inputNet))
                throw std::invalid_argument("PODEM: invalid gate input.");

            Logic5Value value = state.nets[inputNet];

            if (line.isStem() && line.source_net_id == inputNet) {
                value = applyFault(value, fault);
            }

            if (line.isBranch() &&
                line.destination.type == LineDestinationType::GATE_INPUT &&
                line.destination.gate_id == gateId &&
                line.destination.input_index == static_cast<int>(pin)) {
                value = applyFault(value, fault);
            }

            inputs.push_back(value);
        }

        state.nets[outputNet] =
            evaluateFiveValued(gate.type, inputs);
    }

    for (std::size_t i = 0; i < circuit.primary_outputs.size(); ++i) {
        NetId outputNet = circuit.primary_outputs[i];

        if (!validNet(circuit, outputNet))
            throw std::invalid_argument("PODEM: invalid PO net.");

        Logic5Value value = state.nets[outputNet];

        if (line.isStem() && line.source_net_id == outputNet)
            value = applyFault(value, fault);

        if (line.isBranch() &&
            line.destination.type == LineDestinationType::PRIMARY_OUTPUT &&
            line.destination.primary_output_index == static_cast<int>(i)) {
            value = applyFault(value, fault);
        }

        state.outputs[i] = value;
    }

    return state;
}

bool outputHasD(const ImplicationState& state) {
    return std::any_of(
        state.outputs.begin(),
        state.outputs.end(),
        isD
    );
}

Logic5Value faultSiteValue(
    const ImplicationState& state,
    const Fault& fault,
    const Line& line
) {
    return applyFault(
        state.nets.at(static_cast<std::size_t>(line.source_net_id)),
        fault
    );
}

bool faultActivated(
    const ImplicationState& state,
    const Fault& fault,
    const Line& line
) {
    return isD(faultSiteValue(state, fault, line));
}

std::vector<GateId> getDFrontier(
    const Circuit& circuit,
    const Fault& fault,
    const Line& line,
    const ImplicationState& state
) {
    std::vector<GateId> frontier;

    for (NetId outputNet : circuit.evaluation_order) {
        GateId gateId = circuit.nets[outputNet].driver_gate_id;
        const Gate& gate = circuit.gates[gateId];

        if (!isX(state.nets[outputNet]))
            continue;

        bool hasDInput = false;

        for (std::size_t pin = 0; pin < gate.inputs.size(); ++pin) {
            Logic5Value value = state.nets[gate.inputs[pin]];

            if (line.isStem() &&
                line.source_net_id == gate.inputs[pin]) {
                value = applyFault(value, fault);
            }

            if (line.isBranch() &&
                line.destination.type == LineDestinationType::GATE_INPUT &&
                line.destination.gate_id == gateId &&
                line.destination.input_index == static_cast<int>(pin)) {
                value = applyFault(value, fault);
            }

            if (isD(value)) {
                hasDInput = true;
                break;
            }
        }

        if (hasDInput)
            frontier.push_back(gateId);
    }

    return frontier;
}

bool isPrimaryInput(const Circuit& circuit, NetId net) {
    return std::find(
        circuit.primary_inputs.begin(),
        circuit.primary_inputs.end(),
        net
    ) != circuit.primary_inputs.end();
}

// Backtrace a binary objective through the circuit to an unassigned PI.
bool backtrace(
    const Circuit& circuit,
    const ImplicationState& state,
    NetId target,
    int desired,
    const std::vector<Logic5Value>& pattern,
    Objective& result
) {
    if (!validNet(circuit, target))
        return false;

    while (!isPrimaryInput(circuit, target)) {
        const Net& net = circuit.nets[target];
        GateId gateId = net.driver_gate_id;

        if (!validGate(circuit, gateId))
            return false;

        const Gate& gate = circuit.gates[gateId];

        int gateDesired = desired;

        if (gate.type == GateType::NAND ||
            gate.type == GateType::NOR ||
            gate.type == GateType::XNOR) {
            gateDesired = !gateDesired;
        }

        int selected = -1;
        int inputDesired = -1;

        if (gate.type == GateType::NOT) {
            selected = 0;
            inputDesired = !gateDesired;
        }
        else if (gate.type == GateType::BUFF) {
            selected = 0;
            inputDesired = gateDesired;
        }
        else if (gate.type == GateType::XOR ||
                 gate.type == GateType::XNOR) {
            int parity = 0;

            for (std::size_t i = 0; i < gate.inputs.size(); ++i) {
                int bit = toBit(
                    state.nets[gate.inputs[i]],
                    false
                );

                if (bit >= 0)
                    parity ^= bit;
                else if (selected < 0)
                    selected = static_cast<int>(i);
            }

            if (selected < 0)
                return false;

            inputDesired = gateDesired ^ parity;
        }
        else {
            const bool isAnd =
                gate.type == GateType::AND ||
                gate.type == GateType::NAND;

            const int controlling = isAnd ? 0 : 1;
            const int nonControlling = !controlling;

            if (gateDesired == nonControlling) {
                inputDesired = nonControlling;

                for (std::size_t i = 0; i < gate.inputs.size(); ++i) {
                    if (isX(state.nets[gate.inputs[i]])) {
                        selected = static_cast<int>(i);
                        break;
                    }
                }
            }
            else {
                inputDesired = controlling;

                for (std::size_t i = 0; i < gate.inputs.size(); ++i) {
                    int bit = toBit(state.nets[gate.inputs[i]], false);

                    if (bit == controlling)
                        return false;

                    if (bit < 0 && selected < 0)
                        selected = static_cast<int>(i);
                }
            }
        }

        if (selected < 0 ||
            static_cast<std::size_t>(selected) >= gate.inputs.size()) {
            return false;
        }

        target = gate.inputs[static_cast<std::size_t>(selected)];
        desired = inputDesired;
    }

    for (std::size_t i = 0; i < circuit.primary_inputs.size(); ++i) {
        if (circuit.primary_inputs[i] == target) {
            if (pattern[i] != Logic5Value::X)
                return false;

            result.net = target;
            result.value = desired;
            return true;
        }
    }

    return false;
}

bool chooseObjective(
    const Circuit& circuit,
    const Fault& fault,
    const Line& line,
    const ImplicationState& state,
    const std::vector<Logic5Value>& pattern,
    Objective& objective
) {
    if (!faultActivated(state, fault, line)) {
        const int activationValue =
            fault.stuck_at == StuckAtValue::SA0 ? 1 : 0;

        return backtrace(
            circuit,
            state,
            line.source_net_id,
            activationValue,
            pattern,
            objective
        );
    }

    const auto frontier =
        getDFrontier(circuit, fault, line, state);

    for (GateId gateId : frontier) {
        const Gate& gate = circuit.gates[gateId];

        const bool isAnd =
            gate.type == GateType::AND ||
            gate.type == GateType::NAND;

        const bool isOr =
            gate.type == GateType::OR ||
            gate.type == GateType::NOR;

        // XOR/XNOR propagate a discrepancy when the other
        // inputs are assigned. Zero is a convenient objective.
        const int nonControlling =
            isAnd ? 1 : (isOr ? 0 : 0);

        for (std::size_t pin = 0; pin < gate.inputs.size(); ++pin) {
            NetId inputNet = gate.inputs[pin];

            if (!isX(state.nets[inputNet]))
                continue;

            if (backtrace(
                    circuit,
                    state,
                    inputNet,
                    nonControlling,
                    pattern,
                    objective)) {
                return true;
            }
        }
    }

    return false;
}

// Complete-search fallback: if the PODEM objective/backtrace heuristic
// cannot find a useful objective, branch on the next unassigned PI.
// This keeps the result sound: only a fully exhausted binary search can
// establish PROVEN_UNDETECTABLE. The configured limits still bound the work.
bool chooseFallbackObjective(
    const Circuit& circuit,
    const std::vector<Logic5Value>& pattern,
    Objective& objective
) {
    for (std::size_t i = 0; i < circuit.primary_inputs.size(); ++i) {
        if (pattern[i] == Logic5Value::X) {
            objective.net = circuit.primary_inputs[i];
            objective.value = 0;
            return true;
        }
    }

    return false;
}

bool withinLimits(
    const PODEMOptions& options,
    std::size_t backtracks,
    Clock::time_point start
) {
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now() - start
        ).count();

    return backtracks < options.max_backtracks &&
           elapsed < static_cast<long long>(options.timeout_ms);
}

} // namespace

PODEM::PODEM(
    const Circuit& circuit,
    const std::vector<Line>& lines,
    PODEMOptions options
)
    : circuit_(circuit),
      lines_(lines),
      options_(options)
{
    if (circuit_.evaluation_order.size() != circuit_.gates.size())
        throw std::invalid_argument("PODEM: circuit must be finalized.");

    if (options_.max_backtracks == 0 || options_.timeout_ms == 0)
        throw std::invalid_argument("PODEM: search limits must be positive.");
}

const char* podemStatusToString(PODEMStatus status) {
    switch (status) {
        case PODEMStatus::DETECTED:
            return "Detected";

        case PODEMStatus::PROVEN_UNDETECTABLE:
            return "Proven Undetectable";

        case PODEMStatus::ABORTED:
            return "Aborted";
    }

    return "Unknown";
}

PODEMResult PODEM::generateTest(const Fault& fault) {
    PODEMResult result;

    if (fault.id == INVALID_ID || fault.line_id == INVALID_ID)
        throw std::invalid_argument("PODEM: invalid fault ID.");

    const Line& line = findLine(lines_, fault.line_id);

    if (line.type != fault.line_type)
        throw std::invalid_argument("PODEM: line type mismatch.");

    if (!validNet(circuit_, line.source_net_id))
        throw std::invalid_argument("PODEM: invalid fault source net.");

    if (line.isBranch()) {
        if (line.destination.type == LineDestinationType::GATE_INPUT) {
            if (!validGate(circuit_, line.destination.gate_id))
                throw std::invalid_argument("PODEM: invalid branch gate.");

            const Gate& gate = circuit_.gates[line.destination.gate_id];

            if (line.destination.input_index < 0 ||
                static_cast<std::size_t>(line.destination.input_index) >=
                    gate.inputs.size()) {
                throw std::invalid_argument("PODEM: invalid branch pin.");
            }
        }
        else if (line.destination.type ==
                 LineDestinationType::PRIMARY_OUTPUT) {
            if (line.destination.primary_output_index < 0 ||
                static_cast<std::size_t>(
                    line.destination.primary_output_index) >=
                    circuit_.primary_outputs.size()) {
                throw std::invalid_argument("PODEM: invalid PO branch.");
            }
        }
        else {
            throw std::invalid_argument("PODEM: invalid branch destination.");
        }
    }

    result.pattern.assign(
        circuit_.primary_inputs.size(),
        Logic5Value::X
    );

    const auto start = Clock::now();
    bool aborted = false;

    std::function<SearchResult(std::vector<Logic5Value>&)> search;

    search = [&](std::vector<Logic5Value>& pattern) -> SearchResult {
        if (!withinLimits(options_, result.backtracks, start)) {
            aborted = true;
            return SearchResult::ABORTED;
        }

        const ImplicationState state =
            imply(circuit_, fault, line, pattern);

        if (outputHasD(state))
            return SearchResult::FOUND;

        Objective objective;

        bool hasObjective = chooseObjective(
            circuit_,
            fault,
            line,
            state,
            pattern,
            objective
        );

        // A failed heuristic objective is not a proof of untestability.
        // Fall back to systematic PI assignment so the search remains
        // complete (unless a configured limit aborts it).
        if (!hasObjective &&
            !chooseFallbackObjective(circuit_, pattern, objective)) {
            return SearchResult::EXHAUSTED;
        }

        auto piIt = std::find(
            circuit_.primary_inputs.begin(),
            circuit_.primary_inputs.end(),
            objective.net
        );

        if (piIt == circuit_.primary_inputs.end() ||
            pattern[static_cast<std::size_t>(
                piIt - circuit_.primary_inputs.begin())] != Logic5Value::X) {
            // Defensive fallback if a heuristic ever returns an invalid
            // or already-assigned objective.
            if (!chooseFallbackObjective(circuit_, pattern, objective))
                return SearchResult::EXHAUSTED;

            piIt = std::find(
                circuit_.primary_inputs.begin(),
                circuit_.primary_inputs.end(),
                objective.net
            );

            if (piIt == circuit_.primary_inputs.end())
                return SearchResult::ABORTED;
        }

        const std::size_t piIndex =
            static_cast<std::size_t>(
                piIt - circuit_.primary_inputs.begin()
            );

        for (int attempt = 0; attempt < 2; ++attempt) {
            const int bit = attempt == 0
                ? objective.value
                : !objective.value;

            pattern[piIndex] =
                bit == 0 ? Logic5Value::ZERO : Logic5Value::ONE;

            SearchResult child = search(pattern);

            if (child == SearchResult::FOUND)
                return child;

            if (child == SearchResult::ABORTED)
                return child;

            pattern[piIndex] = Logic5Value::X;

            if (attempt == 0) {
                ++result.backtracks;

                if (!withinLimits(options_, result.backtracks, start)) {
                    aborted = true;
                    return SearchResult::ABORTED;
                }
            }
        }

        return SearchResult::EXHAUSTED;
    };

    SearchResult searchResult = search(result.pattern);

    if (searchResult == SearchResult::ABORTED || aborted) {
        result.status = PODEMStatus::ABORTED;
        result.message = "PODEM search reached a configured limit.";
        return result;
    }

    if (searchResult == SearchResult::EXHAUSTED) {
        result.status = PODEMStatus::PROVEN_UNDETECTABLE;
        result.message = "Search space exhausted.";
        return result;
    }

    // Complete remaining don't-care inputs and verify the final pattern.
    std::function<bool(std::size_t)> complete;

    complete = [&](std::size_t index) -> bool {
        // Completing don't-care inputs is also part of the search and
        // must obey the same time/backtrack limits.
        if (!withinLimits(options_, result.backtracks, start)) {
            aborted = true;
            return false;
        }

        if (index == result.pattern.size()) {
            return outputHasD(imply(
                circuit_,
                fault,
                line,
                result.pattern
            ));
        }

        if (result.pattern[index] != Logic5Value::X)
            return complete(index + 1);

        result.pattern[index] = Logic5Value::ZERO;

        if (complete(index + 1))
            return true;

        if (aborted) {
            result.pattern[index] = Logic5Value::X;
            return false;
        }

        // Trying the alternate binary value is a backtrack.
        ++result.backtracks;
        if (!withinLimits(options_, result.backtracks, start)) {
            aborted = true;
            result.pattern[index] = Logic5Value::X;
            return false;
        }

        result.pattern[index] = Logic5Value::ONE;

        if (complete(index + 1))
            return true;

        result.pattern[index] = Logic5Value::X;
        return false;
    };

    if (!complete(0)) {
        result.status = PODEMStatus::ABORTED;
        result.message = aborted
            ? "PODEM completion reached a configured search limit."
            : "A discrepancy was found, but no binary completion was validated.";
        return result;
    }

    result.status = PODEMStatus::DETECTED;
    result.message = "A detecting pattern was generated.";

    return result;
}
