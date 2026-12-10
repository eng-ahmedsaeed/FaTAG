
#ifndef FATAG_LINE_H
#define FATAG_LINE_H

#include <vector>
#include "Circuit.h"
#include "Fault.h"

enum class LineDestinationType {
    NONE,
    GATE_INPUT,
    PRIMARY_OUTPUT
};

struct LineDestination {
    LineDestinationType type = LineDestinationType::NONE;
    GateId gate_id = INVALID_ID;
    int input_index = -1;
    int primary_output_index = -1;
};

struct Line {
    LineId id = INVALID_ID;
    LineType type = LineType::STEM;
    NetId source_net_id = INVALID_ID;
    LineDestination destination;

    bool isStem() const {
        return type == LineType::STEM;
    }

    bool isBranch() const {
        return type == LineType::BRANCH;
    }
};

std::vector<Line> generateLines(const Circuit& circuit);

#endif
