// Fault.h
// Purpose : Describes a single stuck-at fault on a line (stem or branch).
// Input   : created by FaultGenerator (Stage 3)
// Output  : plain data used by fault simulation, ATPG and reporting
#ifndef FATAG_FAULT_H
#define FATAG_FAULT_H

#include "Common.h"

enum class StuckAtValue {
    SA0,
    SA1
};

enum class LineType {
    STEM,
    BRANCH
};

struct Fault {
    FaultId id = INVALID_ID;
    LineId line_id = INVALID_ID;
    LineType line_type = LineType::STEM;
    StuckAtValue stuck_at = StuckAtValue::SA0;
};

#endif  // FATAG_FAULT_H