
#include <iostream>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include "Circuit.h"
#include "Line.h"
#include "Fault.h"
#include "FaultSimulator.h"
#include <string>
#include <random>
#include <sstream>
using namespace std;

void check(bool condition, const string &message)
{
    if (!condition)
    {
        throw runtime_error("FAILED: " + message);
    }

    cout << "PASSED: " << message << '\n';
}

int main()
{
    try
    {
        // --------------------------------
        // 1. Build a simple AND circuit
        // --------------------------------

        Circuit circuit;

        NetId A = circuit.getOrCreateNet("A");
        NetId B = circuit.getOrCreateNet("B");
        NetId Y = circuit.getOrCreateNet("Y");

        check(circuit.markPrimaryInput(A, 1).ok(), "Declare input A");
        check(circuit.markPrimaryInput(B, 2).ok(), "Declare input B");

        GateId gate_id = INVALID_ID;

        check(
            circuit.addGate(
                       GateType::AND,
                       {A, B},
                       Y,
                       gate_id,
                       3)
                .ok(),
            "Add AND gate");

        check(circuit.markPrimaryOutput(Y, 4).ok(), "Declare output Y");

        vector<GateId> cycle_gates;

        check(circuit.finalize(cycle_gates), "Finalize circuit");

        // --------------------------------
        // 2. Generate lines
        // --------------------------------

        vector<Line> lines = generateLines(circuit);

        check(!lines.empty(), "Generate circuit lines");

        // Find the stem line belonging to output Y.
        LineId output_stem_id = INVALID_ID;

        for (const Line &line : lines)
        {
            if (line.source_net_id == Y && line.isStem())
            {
                output_stem_id = line.id;
                break;
            }
        }

        check(output_stem_id != INVALID_ID, "Find output stem");

        // --------------------------------
        // 3. Create an SA0 fault on Y
        // --------------------------------

        Fault fault;

        fault.id = 0;
        fault.line_id = output_stem_id;
        fault.line_type = LineType::STEM;
        fault.stuck_at = StuckAtValue::SA0;

        vector<Fault> faults = {fault};

        FaultSimulator simulator(circuit, lines, faults);

        // --------------------------------
        // 4. Test fault detection
        // --------------------------------

        vector<vector<LogicValue>> patterns = {
            {LogicValue::ONE, LogicValue::ONE},
            {LogicValue::ZERO, LogicValue::ZERO},
            {LogicValue::ONE, LogicValue::ONE}};

        FaultResults results = simulator.simulate(patterns, false);

        check(results.totalFaults() == 1, "One fault registered");
        check(results.get(0).detected, "SA0 fault detected");
        check(
            results.get(0).detecting_pattern_indices.size() == 2,
            "Two detecting patterns recorded with no-drop");

        check(
            results.get(0).detecting_pattern_indices[0] == 0 &&
                results.get(0).detecting_pattern_indices[1] == 2,
            "Correct detecting pattern indices");

        // --------------------------------
        // 5. Test fault dropping
        // --------------------------------

        FaultResults dropped_results =
            simulator.simulate(patterns, true);

        check(
            dropped_results.get(0).detecting_pattern_indices.size() == 1,
            "Fault dropping stops after first detection");

        check(
            dropped_results.get(0).detecting_pattern_indices[0] == 0,
            "Fault dropping preserves first detection pattern");

        // --------------------------------
        // 6. Test an undetected fault
        // --------------------------------

        vector<vector<LogicValue>> non_detecting_patterns = {
            {LogicValue::ZERO, LogicValue::ZERO}};

        FaultResults undetected_results =
            simulator.simulate(non_detecting_patterns, false);

        check(
            !undetected_results.get(0).detected,
            "Undetected fault remains undetected");

        check(
            undetected_results.undetectedFaultCount() == 1,
            "Undetected fault statistics");

        cout << "\nAll FaultSimulator tests passed!\n";
        // Compare Serial and Parallel-Pattern simulation.

        FaultResults serial_results =
            simulator.simulate(patterns, false);

        FaultResults parallel_results =
            simulator.simulateParallelPattern(patterns, false);

        check(
            serial_results.totalFaults() ==
                parallel_results.totalFaults(),
            "Serial and Parallel have same fault count");

        for (const Fault &fault : faults)
        {

            const auto &serial = serial_results.get(fault.id);
            const auto &parallel = parallel_results.get(fault.id);

            check(
                serial.detected == parallel.detected,
                "Detection status matches for fault " +
                    to_string(fault.id));

            check(
                serial.detecting_pattern_indices ==
                    parallel.detecting_pattern_indices,
                "Detection patterns match for fault " +
                    to_string(fault.id));
        }

        cout << "\nAll Serial vs Parallel-Pattern comparisons passed!\n";
        FaultResults serial_drop =
            simulator.simulate(patterns, true);

        FaultResults parallel_drop =
            simulator.simulateParallelPattern(patterns, true);

        for (const Fault &fault : faults)
        {

            check(
                serial_drop.get(fault.id).detecting_pattern_indices ==
                    parallel_drop.get(fault.id).detecting_pattern_indices,
                "Fault dropping matches for fault " +
                    to_string(fault.id));
        }
        // =============================================
        // Stress Test: 130 Patterns (64-bit batches)
        // =============================================

        vector<vector<LogicValue>> large_patterns;

        for (int i = 0; i < 130; ++i)
        {

            if (i % 2 == 0)
            {
                // AND output = 1
                large_patterns.push_back({LogicValue::ONE,
                                          LogicValue::ONE});
            }
            else
            {
                // AND output = 0
                large_patterns.push_back({LogicValue::ZERO,
                                          LogicValue::ZERO});
            }
        }

        // Run Serial simulation without fault dropping.
        FaultResults large_serial =
            simulator.simulate(large_patterns, false);

        // Run Parallel-Pattern without fault dropping.
        FaultResults large_parallel =
            simulator.simulateParallelPattern(large_patterns, false);

        // Both should detect the same patterns.
        check(
            large_serial.get(0).detected ==
                large_parallel.get(0).detected,
            "130 patterns: Detection status matches");

        check(
            large_serial.get(0).detecting_pattern_indices ==
                large_parallel.get(0).detecting_pattern_indices,
            "130 patterns: Detecting indices match");

        check(
            large_parallel.get(0).detecting_pattern_indices.size() == 65,
            "130 patterns: All 65 detecting patterns recorded");

        // Check fault dropping.
        FaultResults large_serial_drop =
            simulator.simulate(large_patterns, true);

        FaultResults large_parallel_drop =
            simulator.simulateParallelPattern(large_patterns, true);

        check(
            large_serial_drop.get(0).detecting_pattern_indices ==
                large_parallel_drop.get(0).detecting_pattern_indices,
            "130 patterns: Fault dropping matches");

        check(
            large_parallel_drop.get(0).detecting_pattern_indices.size() == 1 &&
                large_parallel_drop.get(0).detecting_pattern_indices[0] == 0,
            "130 patterns: First detection preserved with fault dropping");

        cout << "\nAll 130-pattern stress tests passed!\n";

        // Test: X values in input patterns
        vector<vector<LogicValue>> x_patterns = {
            {LogicValue::X, LogicValue::ONE},
            {LogicValue::ONE, LogicValue::X},
            {LogicValue::ZERO, LogicValue::X},
            {LogicValue::X, LogicValue::X},
            {LogicValue::ONE, LogicValue::ONE},
            {LogicValue::ZERO, LogicValue::ONE}};

        FaultResults x_serial =
            simulator.simulate(x_patterns, false);

        FaultResults x_parallel =
            simulator.simulateParallelPattern(x_patterns, false);

        check(
            x_serial.get(0).detected == x_parallel.get(0).detected,
            "X values: Detection status matches");

        check(
            x_serial.get(0).detecting_pattern_indices ==
                x_parallel.get(0).detecting_pattern_indices,
            "X values: Detecting pattern indices match");

        check(
            x_parallel.get(0).detecting_pattern_indices ==
                vector<size_t>{4},
            "X values: Only pattern 4 detects the fault");
        // =============================================
        // Branch Fault Test
        // =============================================

        Circuit branch_circuit;

        NetId BA = branch_circuit.getOrCreateNet("A");
        NetId BB = branch_circuit.getOrCreateNet("B");
        NetId BC = branch_circuit.getOrCreateNet("C");

        NetId BN = branch_circuit.getOrCreateNet("N");
        NetId BY1 = branch_circuit.getOrCreateNet("Y1");
        NetId BY2 = branch_circuit.getOrCreateNet("Y2");

        // Primary inputs
        check(branch_circuit.markPrimaryInput(BA, 1).ok(),
              "Branch test: Declare A");

        check(branch_circuit.markPrimaryInput(BB, 2).ok(),
              "Branch test: Declare B");

        check(branch_circuit.markPrimaryInput(BC, 3).ok(),
              "Branch test: Declare C");

        // G0: N = A AND B
        GateId g0 = INVALID_ID;

        check(
            branch_circuit.addGate(
                              GateType::AND, {BA, BB}, BN, g0, 4)
                .ok(),
            "Branch test: Add G0");

        // G1: Y1 = N AND C
        GateId g1 = INVALID_ID;

        check(
            branch_circuit.addGate(
                              GateType::AND, {BN, BC}, BY1, g1, 5)
                .ok(),
            "Branch test: Add G1");

        // G2: Y2 = N AND C
        GateId g2 = INVALID_ID;

        check(
            branch_circuit.addGate(
                              GateType::AND, {BN, BC}, BY2, g2, 6)
                .ok(),
            "Branch test: Add G2");

        // Primary outputs
        check(branch_circuit.markPrimaryOutput(BY1, 7).ok(),
              "Branch test: Declare Y1");

        check(branch_circuit.markPrimaryOutput(BY2, 8).ok(),
              "Branch test: Declare Y2");

        vector<GateId> branch_cycles;

        check(branch_circuit.finalize(branch_cycles),
              "Branch test: Finalize circuit");

        // Generate lines
        vector<Line> branch_lines = generateLines(branch_circuit);

        // Find branch N -> G1 input 0
        LineId branch_line_id = INVALID_ID;

        for (const Line &line : branch_lines)
        {

            if (
                line.source_net_id == BN &&
                line.isBranch() &&
                line.destination.type == LineDestinationType::GATE_INPUT &&
                line.destination.gate_id == g1 &&
                line.destination.input_index == 0)
            {
                branch_line_id = line.id;
                break;
            }
        }

        check(
            branch_line_id != INVALID_ID,
            "Branch test: Find N-to-G1 branch");

        // Create SA0 branch fault
        Fault branch_fault;

        branch_fault.id = 100;
        branch_fault.line_id = branch_line_id;
        branch_fault.line_type = LineType::BRANCH;
        branch_fault.stuck_at = StuckAtValue::SA0;

        vector<Fault> branch_faults = {branch_fault};

        // Test FaultInjector directly
        FaultInjector injector(
            branch_circuit,
            branch_lines,
            branch_fault);

        check(
            injector.applyToGateInput(g1, 0, LogicValue::ONE) == LogicValue::ZERO,
            "Branch test: G1 input is affected");

        check(
            injector.applyToGateInput(g2, 0, LogicValue::ONE) == LogicValue::ONE,
            "Branch test: G2 input is not affected");

        check(
            injector.applyToNet(BN, LogicValue::ONE) == LogicValue::ONE,
            "Branch test: Original net is not affected");

        // Run fault simulation
        FaultSimulator branch_simulator(
            branch_circuit,
            branch_lines,
            branch_faults);

        vector<vector<LogicValue>> branch_patterns = {
            {LogicValue::ONE, LogicValue::ONE, LogicValue::ONE}};

        FaultResults branch_serial =
            branch_simulator.simulate(branch_patterns, false);

        FaultResults branch_parallel =
            branch_simulator.simulateParallelPattern(
                branch_patterns, false);

        check(
            branch_serial.get(100).detected,
            "Branch test: Serial detects branch fault");

        check(
            branch_parallel.get(100).detected,
            "Branch test: Parallel detects branch fault");

        check(
            branch_serial.get(100).detecting_pattern_indices ==
                branch_parallel.get(100).detecting_pattern_indices,
            "Branch test: Serial and Parallel results match");

        cout << "\nAll Branch Fault tests passed!\n";
        // =============================================
        // Primary Output Branch Fault Test
        // =============================================

        Circuit po_circuit;

        NetId PA = po_circuit.getOrCreateNet("A");
        NetId PB = po_circuit.getOrCreateNet("B");
        NetId PC = po_circuit.getOrCreateNet("C");

        NetId PY = po_circuit.getOrCreateNet("Y");
        NetId PZ = po_circuit.getOrCreateNet("Z");

        // Primary inputs
        check(po_circuit.markPrimaryInput(PA, 1).ok(),
              "PO branch: Declare A");

        check(po_circuit.markPrimaryInput(PB, 2).ok(),
              "PO branch: Declare B");

        check(po_circuit.markPrimaryInput(PC, 3).ok(),
              "PO branch: Declare C");

        // G0: Y = A AND B
        GateId pg0 = INVALID_ID;

        check(
            po_circuit.addGate(
                          GateType::AND, {PA, PB}, PY, pg0, 4)
                .ok(),
            "PO branch: Add G0");

        // G1: Z = Y AND C
        GateId pg1 = INVALID_ID;

        check(
            po_circuit.addGate(
                          GateType::AND, {PY, PC}, PZ, pg1, 5)
                .ok(),
            "PO branch: Add G1");

        // Y is also a Primary Output.
        check(po_circuit.markPrimaryOutput(PY, 6).ok(),
              "PO branch: Declare Y");

        check(po_circuit.markPrimaryOutput(PZ, 7).ok(),
              "PO branch: Declare Z");

        vector<GateId> po_cycles;

        check(po_circuit.finalize(po_cycles),
              "PO branch: Finalize circuit");

        vector<Line> po_lines = generateLines(po_circuit);

        LineId po_branch_id = INVALID_ID;

        for (const Line &line : po_lines)
        {
            if (
                line.source_net_id == PY &&
                line.isBranch() &&
                line.destination.type ==
                    LineDestinationType::PRIMARY_OUTPUT &&
                line.destination.primary_output_index == 0)
            {
                po_branch_id = line.id;
                break;
            }
        }

        check(
            po_branch_id != INVALID_ID,
            "PO branch: Find output branch");

        Fault po_fault;

        po_fault.id = 200;
        po_fault.line_id = po_branch_id;
        po_fault.line_type = LineType::BRANCH;
        po_fault.stuck_at = StuckAtValue::SA0;

        vector<Fault> po_faults = {po_fault};

        FaultInjector po_injector(
            po_circuit, po_lines, po_fault);

        check(
            po_injector.applyToNet(PY, LogicValue::ONE) == LogicValue::ONE,
            "PO branch: Internal net remains unchanged");

        check(
            po_injector.applyToPrimaryOutput(0, LogicValue::ONE) == LogicValue::ZERO,
            "PO branch: Primary output is affected");

        FaultSimulator po_simulator(
            po_circuit, po_lines, po_faults);

        vector<vector<LogicValue>> po_patterns = {
            {LogicValue::ONE,
             LogicValue::ONE,
             LogicValue::ONE}};
        ;

        FaultResults po_serial =
            po_simulator.simulate(po_patterns, false);

        FaultResults po_parallel =
            po_simulator.simulateParallelPattern(po_patterns, false);

        check(
            po_serial.get(200).detected,
            "PO branch: Serial detects fault");

        check(
            po_parallel.get(200).detected,
            "PO branch: Parallel detects fault");

        check(
            po_serial.get(200).detecting_pattern_indices ==
                po_parallel.get(200).detecting_pattern_indices,
            "PO branch: Serial and Parallel results match");

        cout << "\nAll Primary Output Branch tests passed!\n";

        // =============================================
        // All Gate Types: Serial vs Parallel-Pattern
        // =============================================

        auto test_gate_type = [](
                                  GateType gate_type,
                                  const string &gate_name,
                                  bool unary)
        {
            Circuit test_circuit;

            NetId A = test_circuit.getOrCreateNet("A");
            NetId B = test_circuit.getOrCreateNet("B");
            NetId Y = test_circuit.getOrCreateNet("Y");

            check(
                test_circuit.markPrimaryInput(A, 1).ok(),
                gate_name + ": Declare A");

            vector<NetId> gate_inputs = {A};

            if (!unary)
            {
                check(
                    test_circuit.markPrimaryInput(B, 2).ok(),
                    gate_name + ": Declare B");

                gate_inputs.push_back(B);
            }

            GateId gate_id = INVALID_ID;

            check(
                test_circuit.addGate(
                                gate_type,
                                gate_inputs,
                                Y,
                                gate_id,
                                3)
                    .ok(),
                gate_name + ": Add gate");

            check(
                test_circuit.markPrimaryOutput(Y, 4).ok(),
                gate_name + ": Declare output");

            vector<GateId> cycles;

            check(
                test_circuit.finalize(cycles),
                gate_name + ": Finalize circuit");

            vector<Line> test_lines = generateLines(test_circuit);

            LineId output_stem = INVALID_ID;

            for (const Line &line : test_lines)
            {
                if (line.source_net_id == Y && line.isStem())
                {
                    output_stem = line.id;
                    break;
                }
            }

            check(
                output_stem != INVALID_ID,
                gate_name + ": Find output stem");

            // Test both SA0 and SA1 on the output stem.
            Fault sa0;
            sa0.id = 300;
            sa0.line_id = output_stem;
            sa0.line_type = LineType::STEM;
            sa0.stuck_at = StuckAtValue::SA0;

            Fault sa1;
            sa1.id = 301;
            sa1.line_id = output_stem;
            sa1.line_type = LineType::STEM;
            sa1.stuck_at = StuckAtValue::SA1;

            vector<Fault> test_faults = {sa0, sa1};

            FaultSimulator test_simulator(
                test_circuit,
                test_lines,
                test_faults);

            // Generate all combinations of ZERO, ONE, and X.
            vector<LogicValue> values = {
                LogicValue::ZERO,
                LogicValue::ONE,
                LogicValue::X};

            vector<vector<LogicValue>> test_patterns;

            if (unary)
            {
                for (LogicValue a : values)
                {
                    test_patterns.push_back({a});
                }
            }
            else
            {
                for (LogicValue a : values)
                {
                    for (LogicValue b : values)
                    {
                        test_patterns.push_back({a, b});
                    }
                }
            }

            FaultResults serial =
                test_simulator.simulate(test_patterns, false);

            FaultResults parallel =
                test_simulator.simulateParallelPattern(
                    test_patterns, false);

            FaultResults deductive =
                test_simulator.simulateDeductive(
                    test_patterns, false);

            // Compare Serial, Parallel-Pattern and Deductive.
            for (const Fault &fault : test_faults)
            {
                string fault_name =
                    gate_name + ": SA" +
                    to_string(
                        fault.stuck_at == StuckAtValue::SA0 ? 0 : 1);

                // Serial vs Parallel
                check(
                    serial.get(fault.id).detected ==
                        parallel.get(fault.id).detected,
                    fault_name + " Parallel detection status matches");

                check(
                    serial.get(fault.id).detecting_pattern_indices ==
                        parallel.get(fault.id).detecting_pattern_indices,
                    fault_name + " Parallel detecting patterns match");

                // Serial vs Deductive
                check(
                    serial.get(fault.id).detected ==
                        deductive.get(fault.id).detected,
                    fault_name + " Deductive detection status matches");

                check(
                    serial.get(fault.id).detecting_pattern_indices ==
                        deductive.get(fault.id).detecting_pattern_indices,
                    fault_name + " Deductive detecting patterns match");
            }

            // Compare fault dropping.
            FaultResults serial_drop =
                test_simulator.simulate(test_patterns, true);

            FaultResults deductive_drop =
                test_simulator.simulateDeductive(test_patterns, true);

            for (const Fault &fault : test_faults)
            {
                string fault_name =
                    gate_name + ": SA" +
                    to_string(
                        fault.stuck_at == StuckAtValue::SA0 ? 0 : 1);

                check(
                    serial_drop.get(fault.id).detected ==
                        deductive_drop.get(fault.id).detected,
                    fault_name + " Deductive fault dropping status matches");

                check(
                    serial_drop.get(fault.id).detecting_pattern_indices ==
                        deductive_drop.get(fault.id).detecting_pattern_indices,
                    fault_name + " Deductive fault dropping patterns match");
            }

            cout << "Completed Gate Test: " << gate_name << '\n';
        };

        // Binary gates
        test_gate_type(GateType::AND, "AND", false);
        test_gate_type(GateType::OR, "OR", false);
        test_gate_type(GateType::NAND, "NAND", false);
        test_gate_type(GateType::NOR, "NOR", false);
        test_gate_type(GateType::XOR, "XOR", false);
        test_gate_type(GateType::XNOR, "XNOR", false);

        // Unary gates
        test_gate_type(GateType::NOT, "NOT", true);
        test_gate_type(GateType::BUFF, "BUFF", true);

        cout << "\nAll Gate Type tests passed!\n";

        // =====================================================
        // DEDUCTIVE FAULT SIMULATION TESTS
        // =====================================================

        cout << "\n========== DEDUCTIVE TESTS ==========\n";

        // -----------------------------------------------------
        // Test 1: Compare Deductive with Serial on basic circuit
        // -----------------------------------------------------

        FaultResults serial_deductive_test =
            simulator.simulate(patterns, false);

        FaultResults deductive_test =
            simulator.simulateDeductive(patterns, false);

        check(
            serial_deductive_test.totalFaults() ==
                deductive_test.totalFaults(),
            "Deductive: total fault count matches Serial");

        for (const Fault &f : faults)
        {
            const auto &serial = serial_deductive_test.get(f.id);
            const auto &deductive = deductive_test.get(f.id);

            check(
                serial.detected == deductive.detected,
                "Deductive: detection status matches Serial");

            check(
                serial.detecting_pattern_indices ==
                    deductive.detecting_pattern_indices,
                "Deductive: detecting pattern indices match Serial");
        }

        // -----------------------------------------------------
        // Test 2: Fault dropping
        // -----------------------------------------------------

        FaultResults serial_drop_test =
            simulator.simulate(patterns, true);

        FaultResults deductive_drop_test =
            simulator.simulateDeductive(patterns, true);

        for (const Fault &f : faults)
        {
            check(
                serial_drop_test.get(f.id).detecting_pattern_indices ==
                    deductive_drop_test.get(f.id).detecting_pattern_indices,
                "Deductive: fault dropping matches Serial");
        }

        cout << "\nBasic Deductive tests passed!\n";

        // -----------------------------------------------------
        // Test 3: Chained gates propagation test
        // -----------------------------------------------------

        Circuit chain_circuit;

        NetId CA = chain_circuit.getOrCreateNet("CA");
        NetId CB = chain_circuit.getOrCreateNet("CB");
        NetId CN = chain_circuit.getOrCreateNet("CN");
        NetId CM = chain_circuit.getOrCreateNet("CM");
        NetId CY = chain_circuit.getOrCreateNet("CY");

        check(
            chain_circuit.markPrimaryInput(CA, 1).ok(),
            "Chain: declare CA");

        check(
            chain_circuit.markPrimaryInput(CB, 2).ok(),
            "Chain: declare CB");

        GateId cg0 = INVALID_ID;
        GateId cg1 = INVALID_ID;
        GateId cg2 = INVALID_ID;

        // CN = CA AND CB
        check(
            chain_circuit.addGate(
                             GateType::AND,
                             {CA, CB},
                             CN,
                             cg0,
                             3)
                .ok(),
            "Chain: add AND gate");

        // CM = NOT CN
        check(
            chain_circuit.addGate(
                             GateType::NOT,
                             {CN},
                             CM,
                             cg1,
                             4)
                .ok(),
            "Chain: add first NOT gate");

        // CY = NOT CM
        check(
            chain_circuit.addGate(
                             GateType::NOT,
                             {CM},
                             CY,
                             cg2,
                             5)
                .ok(),
            "Chain: add second NOT gate");

        check(
            chain_circuit.markPrimaryOutput(CY, 6).ok(),
            "Chain: declare output");

        vector<GateId> chain_cycles;

        check(
            chain_circuit.finalize(chain_cycles),
            "Chain: finalize circuit");

        vector<Line> chain_lines = generateLines(chain_circuit);

        // Find stem line of CN.
        LineId cn_stem_id = INVALID_ID;

        for (const Line &line : chain_lines)
        {
            if (line.isStem() && line.source_net_id == CN)
            {
                cn_stem_id = line.id;
                break;
            }
        }

        check(
            cn_stem_id != INVALID_ID,
            "Chain: find CN stem");

        // Inject SA1 on CN.
        Fault chain_fault;

        chain_fault.id = 500;
        chain_fault.line_id = cn_stem_id;
        chain_fault.line_type = LineType::STEM;
        chain_fault.stuck_at = StuckAtValue::SA1;

        vector<Fault> chain_faults = {chain_fault};

        FaultSimulator chain_simulator(
            chain_circuit,
            chain_lines,
            chain_faults);

        vector<vector<LogicValue>> chain_patterns = {
            {LogicValue::ZERO, LogicValue::ZERO},
            {LogicValue::ONE, LogicValue::ONE},
            {LogicValue::ONE, LogicValue::ZERO},
            {LogicValue::ZERO, LogicValue::ONE}};

        FaultResults chain_serial =
            chain_simulator.simulate(chain_patterns, false);

        FaultResults chain_deductive =
            chain_simulator.simulateDeductive(chain_patterns, false);

        check(
            chain_serial.get(500).detected,
            "Chain: Serial detects internal stem fault");

        check(
            chain_serial.get(500).detecting_pattern_indices ==
                chain_deductive.get(500).detecting_pattern_indices,
            "Chain: Deductive propagation matches Serial");

        cout << "\nChained-gate Deductive test completed!\n";

        cout << "\n========== ALL DEDUCTIVE TESTS COMPLETED ==========\n";

        // =====================================================
        // Deductive Branch Fault Tests
        // =====================================================

        cout << "\n========== Deductive Branch Fault Tests ==========\n";

        // Test both SA0 and SA1 on the same branch: N -> G1 input 0.

        Fault branch_sa0 = branch_fault;
        branch_sa0.id = 400;
        branch_sa0.stuck_at = StuckAtValue::SA0;

        Fault branch_sa1 = branch_fault;
        branch_sa1.id = 401;
        branch_sa1.stuck_at = StuckAtValue::SA1;

        vector<Fault> deductive_branch_faults = {
            branch_sa0,
            branch_sa1};

        FaultSimulator deductive_branch_simulator(
            branch_circuit,
            branch_lines,
            deductive_branch_faults);

        // Generate all 8 binary input combinations.
        vector<vector<LogicValue>> deductive_branch_patterns;

        for (LogicValue a : {LogicValue::ZERO, LogicValue::ONE})
        {
            for (LogicValue b : {LogicValue::ZERO, LogicValue::ONE})
            {
                for (LogicValue c : {LogicValue::ZERO, LogicValue::ONE})
                {
                    deductive_branch_patterns.push_back({a, b, c});
                }
            }
        }

        FaultResults branch_serial_deductive =
            deductive_branch_simulator.simulate(
                deductive_branch_patterns, false);

        FaultResults branch_deductive =
            deductive_branch_simulator.simulateDeductive(
                deductive_branch_patterns, false);

        // Compare every fault.
        for (const Fault &f : deductive_branch_faults)
        {
            check(
                branch_serial_deductive.get(f.id).detected ==
                    branch_deductive.get(f.id).detected,
                "Deductive Branch: Detection status matches for fault " +
                    to_string(f.id));

            check(
                branch_serial_deductive.get(f.id).detecting_pattern_indices ==
                    branch_deductive.get(f.id).detecting_pattern_indices,
                "Deductive Branch: Detecting patterns match for fault " +
                    to_string(f.id));
        }

        // Compare fault dropping.
        FaultResults branch_serial_drop =
            deductive_branch_simulator.simulate(
                deductive_branch_patterns, true);

        FaultResults branch_deductive_drop =
            deductive_branch_simulator.simulateDeductive(
                deductive_branch_patterns, true);

        for (const Fault &f : deductive_branch_faults)
        {
            check(
                branch_serial_drop.get(f.id).detecting_pattern_indices ==
                    branch_deductive_drop.get(f.id).detecting_pattern_indices,
                "Deductive Branch: Fault dropping matches for fault " +
                    to_string(f.id));
        }

        cout << "\nAll Deductive Branch Fault tests passed!\n";

        // =====================================================
        // Deductive Primary Output Branch Tests
        // =====================================================

        cout << "\n========== Deductive PO Branch Tests ==========\n";

        // Test SA0 and SA1 on the Primary Output Y branch.

        Fault po_sa0 = po_fault;
        po_sa0.id = 500;
        po_sa0.stuck_at = StuckAtValue::SA0;

        Fault po_sa1 = po_fault;
        po_sa1.id = 501;
        po_sa1.stuck_at = StuckAtValue::SA1;

        vector<Fault> deductive_po_faults = {
            po_sa0,
            po_sa1};

        FaultSimulator deductive_po_simulator(
            po_circuit,
            po_lines,
            deductive_po_faults);

        // Generate all 27 combinations including X.
        vector<LogicValue> test_values = {
            LogicValue::ZERO,
            LogicValue::ONE,
            LogicValue::X};

        vector<vector<LogicValue>> deductive_po_patterns;

        for (LogicValue a : test_values)
        {
            for (LogicValue b : test_values)
            {
                for (LogicValue c : test_values)
                {
                    deductive_po_patterns.push_back({a, b, c});
                }
            }
        }

        FaultResults po_serial_deductive =
            deductive_po_simulator.simulate(
                deductive_po_patterns, false);

        FaultResults po_deductive =
            deductive_po_simulator.simulateDeductive(
                deductive_po_patterns, false);

        for (const Fault &f : deductive_po_faults)
        {
            check(
                po_serial_deductive.get(f.id).detected ==
                    po_deductive.get(f.id).detected,
                "Deductive PO Branch: Detection status matches for fault " +
                    to_string(f.id));

            check(
                po_serial_deductive.get(f.id).detecting_pattern_indices ==
                    po_deductive.get(f.id).detecting_pattern_indices,
                "Deductive PO Branch: Detecting patterns match for fault " +
                    to_string(f.id));
        }

        // Fault dropping comparison.
        FaultResults po_serial_drop =
            deductive_po_simulator.simulate(
                deductive_po_patterns, true);

        FaultResults po_deductive_drop =
            deductive_po_simulator.simulateDeductive(
                deductive_po_patterns, true);

        for (const Fault &f : deductive_po_faults)
        {
            check(
                po_serial_drop.get(f.id).detecting_pattern_indices ==
                    po_deductive_drop.get(f.id).detecting_pattern_indices,
                "Deductive PO Branch: Fault dropping matches for fault " +
                    to_string(f.id));
        }

        cout << "\nAll Deductive PO Branch tests passed!\n";

        // =====================================================
        // Deductive X Propagation Through Chained Gates
        // =====================================================

        cout << "\n========== Deductive X Chain Tests ==========\n";

        Circuit x_chain_circuit;

        NetId XA = x_chain_circuit.getOrCreateNet("XA");
        NetId XB = x_chain_circuit.getOrCreateNet("XB");
        NetId XN1 = x_chain_circuit.getOrCreateNet("XN1");
        NetId XN2 = x_chain_circuit.getOrCreateNet("XN2");
        NetId XY = x_chain_circuit.getOrCreateNet("XY");

        check(
            x_chain_circuit.markPrimaryInput(XA, 1).ok(),
            "X Chain: Declare XA");

        check(
            x_chain_circuit.markPrimaryInput(XB, 2).ok(),
            "X Chain: Declare XB");

        GateId xg0 = INVALID_ID;
        GateId xg1 = INVALID_ID;
        GateId xg2 = INVALID_ID;

        check(
            x_chain_circuit.addGate(
                               GateType::AND,
                               {XA, XB},
                               XN1,
                               xg0,
                               3)
                .ok(),
            "X Chain: Add AND");

        check(
            x_chain_circuit.addGate(
                               GateType::NOT,
                               {XN1},
                               XN2,
                               xg1,
                               4)
                .ok(),
            "X Chain: Add first NOT");

        check(
            x_chain_circuit.addGate(
                               GateType::NOT,
                               {XN2},
                               XY,
                               xg2,
                               5)
                .ok(),
            "X Chain: Add second NOT");

        check(
            x_chain_circuit.markPrimaryOutput(XY, 6).ok(),
            "X Chain: Declare output");

        vector<GateId> x_chain_order;

        check(
            x_chain_circuit.finalize(x_chain_order),
            "X Chain: Finalize circuit");

        // Generate circuit lines.
        vector<Line> x_chain_lines =
            generateLines(x_chain_circuit);

        // Find N1 stem.
        LineId xn1_stem = INVALID_ID;

        for (const Line &line : x_chain_lines)
        {
            if (line.source_net_id == XN1 && line.isStem())
            {
                xn1_stem = line.id;
                break;
            }
        }

        check(
            xn1_stem != INVALID_ID,
            "X Chain: Find N1 stem");

        // Create SA0 and SA1 faults.
        Fault x_sa0;
        x_sa0.id = 600;
        x_sa0.line_id = xn1_stem;
        x_sa0.line_type = LineType::STEM;
        x_sa0.stuck_at = StuckAtValue::SA0;

        Fault x_sa1;
        x_sa1.id = 601;
        x_sa1.line_id = xn1_stem;
        x_sa1.line_type = LineType::STEM;
        x_sa1.stuck_at = StuckAtValue::SA1;

        vector<Fault> x_chain_faults = {
            x_sa0,
            x_sa1};

        FaultSimulator x_chain_simulator(
            x_chain_circuit,
            x_chain_lines,
            x_chain_faults);

        // Generate all 9 input combinations.
        vector<LogicValue> x_values = {
            LogicValue::ZERO,
            LogicValue::ONE,
            LogicValue::X};

        vector<vector<LogicValue>> x_chain_patterns;

        for (LogicValue a : x_values)
        {
            for (LogicValue b : x_values)
            {
                x_chain_patterns.push_back({a, b});
            }
        }

        // Compare Serial and Deductive without fault dropping.
        FaultResults x_chain_serial =
            x_chain_simulator.simulate(
                x_chain_patterns,
                false);

        FaultResults x_deductive =
            x_chain_simulator.simulateDeductive(
                x_chain_patterns,
                false);

        for (const Fault &fault : x_chain_faults)
        {
            check(
                x_chain_serial.get(fault.id).detected ==
                    x_deductive.get(fault.id).detected,
                "X Chain: Detection status matches for fault " +
                    to_string(fault.id));

            check(
                x_chain_serial.get(fault.id).detecting_pattern_indices ==
                    x_deductive.get(fault.id).detecting_pattern_indices,
                "X Chain: Pattern indices match for fault " +
                    to_string(fault.id));
        }

        // Compare fault dropping behavior.
        FaultResults x_chain_serial_drop =
            x_chain_simulator.simulate(
                x_chain_patterns,
                true);

        FaultResults x_deductive_drop =
            x_chain_simulator.simulateDeductive(
                x_chain_patterns,
                true);

        for (const Fault &fault : x_chain_faults)
        {
            check(
                x_chain_serial_drop.get(fault.id).detecting_pattern_indices ==
                    x_deductive_drop.get(fault.id).detecting_pattern_indices,
                "X Chain: Fault dropping matches for fault " +
                    to_string(fault.id));
        }

        cout << "\nAll Deductive X Chain tests passed!\n";

        // =============================================
        // Randomized Deductive Testing
        // =============================================

        cout << "\n========== RANDOMIZED DEDUCTIVE TESTS ==========\n";

        mt19937 rng(12345); // Fixed seed for reproducibility

        vector<GateType> gate_types = {
            GateType::AND,
            GateType::OR,
            GateType::NAND,
            GateType::NOR,
            GateType::XOR,
            GateType::XNOR,
            GateType::NOT,
            GateType::BUFF};

        vector<LogicValue> logic_values = {
            LogicValue::ZERO,
            LogicValue::ONE,
            LogicValue::X};

        uniform_int_distribution<int> gate_count_dist(3, 10);
        uniform_int_distribution<int> gate_type_dist(
            0, static_cast<int>(gate_types.size()) - 1);
        uniform_int_distribution<int> value_dist(0, 2);
        uniform_int_distribution<int> pattern_count_dist(30, 30);

        int total_random_faults = 0;

        for (int circuit_index = 0; circuit_index < 100; ++circuit_index)
        {
            Circuit random_circuit;

            vector<NetId> available_nets;

            // Create three primary inputs.
            for (int i = 0; i < 3; ++i)
            {
                string name = "R" + to_string(i);

                NetId net = random_circuit.getOrCreateNet(name);

                check(
                    random_circuit.markPrimaryInput(net, i + 1).ok(),
                    "Random circuit: Declare primary input");

                available_nets.push_back(net);
            }

            int gate_count = gate_count_dist(rng);

            // Generate an acyclic circuit.
            for (int g = 0; g < gate_count; ++g)
            {
                GateType type = gate_types[gate_type_dist(rng)];

                bool unary =
                    type == GateType::NOT ||
                    type == GateType::BUFF;

                int input_count = unary ? 1 : 2;

                vector<NetId> gate_inputs;

                uniform_int_distribution<int> net_dist(
                    0, static_cast<int>(available_nets.size()) - 1);

                for (int j = 0; j < input_count; ++j)
                {
                    gate_inputs.push_back(
                        available_nets[net_dist(rng)]);
                }

                string output_name =
                    "R_C" + to_string(circuit_index) +
                    "_G" + to_string(g);

                NetId output =
                    random_circuit.getOrCreateNet(output_name);

                GateId gate_id = INVALID_ID;

                check(
                    random_circuit.addGate(
                                      type,
                                      gate_inputs,
                                      output,
                                      gate_id,
                                      100 + g)
                        .ok(),
                    "Random circuit: Add gate");

                available_nets.push_back(output);
            }

            // Use the final generated net as primary output.
            NetId output_net = available_nets.back();

            check(
                random_circuit.markPrimaryOutput(
                                  output_net, 200)
                    .ok(),
                "Random circuit: Declare output");

            vector<GateId> cycles;

            check(
                random_circuit.finalize(cycles),
                "Random circuit: Finalize");

            // Generate stem and branch lines.
            vector<Line> random_lines =
                generateLines(random_circuit);

            vector<Fault> random_faults;

            FaultId next_fault_id =
                static_cast<FaultId>(10000 + circuit_index * 1000);

            // Create SA0 and SA1 faults on every generated line.
            for (const Line &line : random_lines)
            {
                Fault sa0;
                sa0.id = next_fault_id++;
                sa0.line_id = line.id;
                sa0.line_type = line.type;
                sa0.stuck_at = StuckAtValue::SA0;

                random_faults.push_back(sa0);

                Fault sa1;
                sa1.id = next_fault_id++;
                sa1.line_id = line.id;
                sa1.line_type = line.type;
                sa1.stuck_at = StuckAtValue::SA1;

                random_faults.push_back(sa1);
            }

            total_random_faults +=
                static_cast<int>(random_faults.size());

            FaultSimulator random_simulator(
                random_circuit,
                random_lines,
                random_faults);

            // Generate 30 random patterns.
            vector<vector<LogicValue>> random_patterns;

            int pattern_count = pattern_count_dist(rng);

            for (int p = 0; p < pattern_count; ++p)
            {
                vector<LogicValue> pattern;

                for (int input = 0; input < 3; ++input)
                {
                    pattern.push_back(
                        logic_values[value_dist(rng)]);
                }

                random_patterns.push_back(pattern);
            }

            // Compare without fault dropping.
            FaultResults serial =
                random_simulator.simulate(
                    random_patterns, false);

            FaultResults deductive =
                random_simulator.simulateDeductive(
                    random_patterns, false);

            check(
                serial.totalFaults() == deductive.totalFaults(),
                "Random: Fault count matches");

            for (const Fault &fault : random_faults)
            {
                check(
                    serial.get(fault.id).detected ==
                        deductive.get(fault.id).detected,
                    "Random: Detection status matches");

                check(
                    serial.get(fault.id).detecting_pattern_indices ==
                        deductive.get(fault.id).detecting_pattern_indices,
                    "Random: Detecting patterns match");
            }

            // Compare with fault dropping.
            FaultResults serial_drop =
                random_simulator.simulate(
                    random_patterns, true);

            FaultResults deductive_drop =
                random_simulator.simulateDeductive(
                    random_patterns, true);

            for (const Fault &fault : random_faults)
            {
                check(
                    serial_drop.get(fault.id).detected ==
                        deductive_drop.get(fault.id).detected,
                    "Random: Fault dropping status matches");

                check(
                    serial_drop.get(fault.id).detecting_pattern_indices ==
                        deductive_drop.get(fault.id).detecting_pattern_indices,
                    "Random: Fault dropping patterns match");
            }

            cout << "Random Circuit " << circuit_index + 1
                 << "/100 passed. Gates: " << gate_count
                 << ", Faults: " << random_faults.size()
                 << '\n';
        }

        cout << "\nTotal randomized faults tested: "
             << total_random_faults << '\n';

        cout << "\nAll Randomized Deductive tests passed!\n";
        
        // =====================================================
        // DEDUCTIVE STRESS TEST
        // More than 64 patterns and more than 64 faults
        // =====================================================

        cout << "\n========== DEDUCTIVE STRESS TEST ==========\n";

        Circuit stress_circuit;

        NetId SA = stress_circuit.getOrCreateNet("SA");
        NetId SB = stress_circuit.getOrCreateNet("SB");
        NetId SC = stress_circuit.getOrCreateNet("SC");

        check(stress_circuit.markPrimaryInput(SA, 1).ok(),
              "Stress: declare SA");
        check(stress_circuit.markPrimaryInput(SB, 2).ok(),
              "Stress: declare SB");
        check(stress_circuit.markPrimaryInput(SC, 3).ok(),
              "Stress: declare SC");

        NetId previous_net = SA;

        const int GATE_COUNT = 70;

        vector<GateType> stress_gate_types = {
            GateType::AND,
            GateType::OR,
            GateType::XOR,
            GateType::NAND,
            GateType::NOR,
            GateType::XNOR,
            GateType::AND
        };

        for (int i = 0; i < GATE_COUNT; ++i)
        {
            NetId output_net =
                stress_circuit.getOrCreateNet(
                    "STRESS_N" + to_string(i));

            NetId second_input = (i % 2 == 0) ? SB : SC;

            GateId gate_id = INVALID_ID;

            GateType gate_type =
                stress_gate_types[i % stress_gate_types.size()];

            auto status = stress_circuit.addGate(
                gate_type,
                {previous_net, second_input},
                output_net,
                gate_id,
                10 + i
            );

            check(status.ok(),
                  "Stress: add gate " + to_string(i));

            previous_net = output_net;
        }

        check(
            stress_circuit.markPrimaryOutput(previous_net, 100).ok(),
            "Stress: declare primary output"
        );

        vector<GateId> stress_cycles;

        check(
            stress_circuit.finalize(stress_cycles),
            "Stress: finalize circuit"
        );

        // Generate all stem and branch lines.
        vector<Line> stress_lines =
            generateLines(stress_circuit);

        check(!stress_lines.empty(),
              "Stress: generate lines");

        // Add SA0 and SA1 faults on every line.
        vector<Fault> stress_faults;

        FaultId next_stress_fault_id = 100000;

        for (const Line& line : stress_lines)
        {
            Fault sa0;
            sa0.id = next_stress_fault_id++;
            sa0.line_id = line.id;
            sa0.line_type = line.type;
            sa0.stuck_at = StuckAtValue::SA0;

            stress_faults.push_back(sa0);

            Fault sa1;
            sa1.id = next_stress_fault_id++;
            sa1.line_id = line.id;
            sa1.line_type = line.type;
            sa1.stuck_at = StuckAtValue::SA1;

            stress_faults.push_back(sa1);
        }

        cout << "Stress lines: " << stress_lines.size() << '\n';
        cout << "Stress faults: " << stress_faults.size() << '\n';

        check(stress_faults.size() > 64,
              "Stress: more than 64 faults generated");

        FaultSimulator stress_simulator(
            stress_circuit,
            stress_lines,
            stress_faults
        );

        // Generate 130 deterministic patterns.
        vector<vector<LogicValue>> stress_patterns;

        mt19937 stress_rng(98765);

        vector<LogicValue> stress_values = {
            LogicValue::ZERO,
            LogicValue::ONE,
            LogicValue::X
        };

        uniform_int_distribution<int> stress_value_dist(
            0, static_cast<int>(stress_values.size()) - 1
        );

        const int PATTERN_COUNT = 130;

        for (int i = 0; i < PATTERN_COUNT; ++i)
        {
            stress_patterns.push_back({
                stress_values[stress_value_dist(stress_rng)],
                stress_values[stress_value_dist(stress_rng)],
                stress_values[stress_value_dist(stress_rng)]
            });
        }

        check(stress_patterns.size() > 64,
              "Stress: more than 64 patterns generated");

        // Compare Serial and Deductive without fault dropping.
        FaultResults stress_serial =
            stress_simulator.simulate(stress_patterns, false);

        FaultResults stress_deductive =
            stress_simulator.simulateDeductive(stress_patterns, false);

        check(
            stress_serial.totalFaults() ==
                stress_deductive.totalFaults(),
            "Stress: total fault count matches"
        );

        for (const Fault& fault : stress_faults)
        {
            const auto& serial = stress_serial.get(fault.id);
            const auto& deductive = stress_deductive.get(fault.id);

            if (serial.detected != deductive.detected)
            {
                throw runtime_error(
                    "Stress FAILED: detection status mismatch for fault " +
                    to_string(fault.id)
                );
            }

            if (serial.detecting_pattern_indices !=
                deductive.detecting_pattern_indices)
            {
                throw runtime_error(
                    "Stress FAILED: detecting pattern mismatch for fault " +
                    to_string(fault.id)
                );
            }
        }

        cout << "PASSED: Stress no-drop comparison for all faults\n";

        // Compare Serial and Deductive with fault dropping.
        FaultResults stress_serial_drop =
            stress_simulator.simulate(stress_patterns, true);

        FaultResults stress_deductive_drop =
            stress_simulator.simulateDeductive(stress_patterns, true);

        for (const Fault& fault : stress_faults)
        {
            const auto& serial = stress_serial_drop.get(fault.id);
            const auto& deductive = stress_deductive_drop.get(fault.id);

            if (serial.detected != deductive.detected)
            {
                throw runtime_error(
                    "Stress FAILED: dropping status mismatch for fault " +
                    to_string(fault.id)
                );
            }

            if (serial.detecting_pattern_indices !=
                deductive.detecting_pattern_indices)
            {
                throw runtime_error(
                    "Stress FAILED: dropping pattern mismatch for fault " +
                    to_string(fault.id)
                );
            }
        }

        cout << "PASSED: Stress fault-dropping comparison for all faults\n";

        cout << "Patterns tested: " << stress_patterns.size() << '\n';
        cout << "Faults tested: " << stress_faults.size() << '\n';

        cout << "\nAll Deductive Stress Tests passed!\n";


        return 0;
    }
    catch (const exception &e)
    {
        cerr << "\n"
             << e.what() << '\n';
        return 1;
    }
}
