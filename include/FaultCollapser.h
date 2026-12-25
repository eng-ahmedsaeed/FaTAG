// FaultCollapser.h
// Purpose : Structural equivalence fault collapsing (spec section 4.3).
// Input   : the Circuit, its line list, and the uncollapsed fault list
// Output  : the evaluated fault list plus a map from every uncollapsed fault
//           to the fault that represents it
//
// Equivalence rules (v = value on the inputs, w = value on the output):
//   AND  : every input SA0 ~ output SA0        NAND : every input SA0 ~ output SA1
//   OR   : every input SA1 ~ output SA1        NOR  : every input SA1 ~ output SA0
//   NOT  : input SAv ~ output SA(1-v)          BUFF : input SAv ~ output SAv
//   XOR / XNOR : no equivalences
//
// Equivalent faults form classes (a fault on a line shared by two gates joins
// the classes of both, so a class can span several gates). Each class keeps
// ONE fault, on the input side:
//   * Inside a gate, the kept fault is the one on its FIRST input (netlist
//     order). The other inputs' faults and the output fault are dropped.
//   * Across gates this is applied transitively, so the kept fault of a chain
//     is the one nearest the primary inputs.
//   * If a class still has several candidates (two separate gates feed it),
//     the one on the net with the lowest level wins, then the lowest line id.
//
// The evaluated list is sorted by the id of the uncollapsed fault and numbered
// 0, 1, 2, ... so it can be used directly by fault simulation and ATPG.
#ifndef FATAG_FAULT_COLLAPSER_H
#define FATAG_FAULT_COLLAPSER_H

#include <vector>

#include "Circuit.h"
#include "Fault.h"
#include "Line.h"

enum class CollapseMode {
    NONE,        // --collapse none : keep every fault
    EQUIVALENCE  // --collapse equiv: structural equivalence collapsing
};

struct CollapseResult {
    // The evaluated list; faults[i].id == i.
    std::vector<Fault> faults;

    // representative_of[u] = id (in `faults`) of the fault that represents the
    // uncollapsed fault with id u. For CollapseMode::NONE it is the identity.
    std::vector<FaultId> representative_of;
};

// `uncollapsed` must be the list returned by generateFaults(lines), `lines`
// the list returned by generateLines(circuit), and the circuit must be
// finalized (levels filled). Throws std::invalid_argument otherwise.
CollapseResult collapseFaults(const Circuit &circuit,
                              const std::vector<Line> &lines,
                              const std::vector<Fault> &uncollapsed,
                              CollapseMode mode);

#endif // FATAG_FAULT_COLLAPSER_H