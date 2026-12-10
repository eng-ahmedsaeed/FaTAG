
#include "Line.h"

#include <stdexcept>
#include <vector>

namespace {

Line makeStem(NetId net_id, LineId line_id) {
    Line line;

    line.id = line_id;
    line.type = LineType::STEM;
    line.source_net_id = net_id;

    return line;
}

Line makeGateBranch(
    NetId net_id,
    LineId line_id,
    GateId gate_id,
    int input_index
) {
    Line line;

    line.id = line_id;
    line.type = LineType::BRANCH;
    line.source_net_id = net_id;

    line.destination.type = LineDestinationType::GATE_INPUT;
    line.destination.gate_id = gate_id;
    line.destination.input_index = input_index;

    return line;
}

Line makePrimaryOutputBranch(
    NetId net_id,
    LineId line_id,
    int output_index
) {
    Line line;

    line.id = line_id;
    line.type = LineType::BRANCH;
    line.source_net_id = net_id;

    line.destination.type = LineDestinationType::PRIMARY_OUTPUT;
    line.destination.primary_output_index = output_index;

    return line;
}

} // namespace

std::vector<Line> generateLines(const Circuit& circuit) {
    std::vector<Line> lines;

    std::vector<int> output_indices(circuit.nets.size(), -1);

    // Record the position of every primary output.
    for (std::size_t i = 0; i < circuit.primary_outputs.size(); ++i) {
        NetId net_id = circuit.primary_outputs[i];

        if (net_id < 0 ||
            static_cast<std::size_t>(net_id) >= circuit.nets.size()) {
            throw std::invalid_argument(
                "Invalid primary output NetId."
            );
        }

        if (output_indices[net_id] != -1) {
            throw std::invalid_argument(
                "Duplicate primary output."
            );
        }

        output_indices[net_id] = static_cast<int>(i);
    }

    LineId next_line_id = 0;

    // Generate one stem for every net.
    for (std::size_t i = 0; i < circuit.nets.size(); ++i) {
        const Net& net = circuit.nets[i];

        if (net.id != static_cast<NetId>(i)) {
            throw std::invalid_argument(
                "Net ID does not match its position."
            );
        }

        const bool is_primary_output =
            output_indices[i] != -1;

        if (net.is_primary_output != is_primary_output) {
            throw std::invalid_argument(
                "Primary output information is inconsistent."
            );
        }

        lines.push_back(
            makeStem(net.id, next_line_id++)
        );

        const std::size_t total_fanouts =
            net.fanouts.size() + (is_primary_output ? 1 : 0);

        // Validate all fanout connections.
        for (const FanoutConnection& fanout : net.fanouts) {
            if (fanout.gate_id < 0 ||
                static_cast<std::size_t>(fanout.gate_id) >= circuit.gates.size()) {
                throw std::invalid_argument(
                    "Invalid gate ID in fanout connection."
                );
            }

            const Gate& gate = circuit.gates[fanout.gate_id];

            if (fanout.input_index < 0 ||
                static_cast<std::size_t>(fanout.input_index) >= gate.inputs.size()) {
                throw std::invalid_argument(
                    "Invalid gate input index."
                );
            }

            if (gate.inputs[fanout.input_index] != net.id) {
                throw std::invalid_argument(
                    "Fanout connection does not match gate input."
                );
            }
        }

        // A branch is needed when the net has multiple destinations.
        if (total_fanouts <= 1) {
            continue;
        }

        // Generate a branch for every gate input connection.
        for (const FanoutConnection& fanout : net.fanouts) {
            lines.push_back(
                makeGateBranch(
                    net.id,
                    next_line_id++,
                    fanout.gate_id,
                    fanout.input_index
                )
            );
        }

        // A primary output tap is also a branch.
        if (is_primary_output) {
            lines.push_back(
                makePrimaryOutputBranch(
                    net.id,
                    next_line_id++,
                    output_indices[i]
                )
            );
        }
    }

    return lines;
}
