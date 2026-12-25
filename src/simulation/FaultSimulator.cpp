
#include "FaultSimulator.h"
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <algorithm>
#include <unordered_set>
#include "GateOperations.h"
#include <unordered_map>

FaultSimulator::FaultSimulator(
    const Circuit &circuit,
    const std::vector<Line> &lines,
    const std::vector<Fault> &faults)
    : circuit_(circuit),
      lines_(lines),
      faults_(faults)
{
    // Ensure the circuit has been finalized.
    if (circuit_.evaluation_order.size() != circuit_.gates.size())
    {
        throw std::invalid_argument(
            "FaultSimulator: circuit is not finalized");
    }
}

namespace
{

    // Each bit represents one input pattern.
    // known = 1 means the value is ZERO or ONE.
    // ones  = 1 means the value is ONE.
    struct PackedLogic
    {
        std::uint64_t ones = 0;
        std::uint64_t known = 0;
    };

    PackedLogic packedConstant(
        LogicValue value,
        std::uint64_t mask)
    {
        if (value == LogicValue::ZERO)
        {
            return {0, mask};
        }

        if (value == LogicValue::ONE)
        {
            return {mask, mask};
        }

        return {0, 0};
    }

    PackedLogic evaluatePackedGate(
        GateType type,
        const std::vector<PackedLogic> &inputs,
        std::uint64_t mask)
    {
        if (type == GateType::NOT || type == GateType::BUFF)
        {
            if (inputs.size() != 1)
            {
                throw std::invalid_argument(
                    "ParallelPattern: NOT/BUFF requires one input");
            }
        }
        else if (inputs.size() < 2)
        {
            throw std::invalid_argument(
                "ParallelPattern: gate requires at least two inputs");
        }

        PackedLogic result;

        switch (type)
        {

        case GateType::AND:
        {
            std::uint64_t any_zero = 0;
            std::uint64_t all_one = mask;

            for (const auto &input : inputs)
            {
                any_zero |= input.known & ~input.ones;
                all_one &= input.known & input.ones;
            }

            result.known = (any_zero | all_one) & mask;
            result.ones = all_one & mask;
            break;
        }

        case GateType::OR:
        {
            std::uint64_t any_one = 0;
            std::uint64_t all_zero = mask;

            for (const auto &input : inputs)
            {
                any_one |= input.known & input.ones;
                all_zero &= input.known & ~input.ones;
            }

            result.known = (any_one | all_zero) & mask;
            result.ones = any_one & mask;
            break;
        }

        case GateType::NAND:
        case GateType::NOR:
        {
            GateType base_type =
                (type == GateType::NAND)
                    ? GateType::AND
                    : GateType::OR;

            PackedLogic base =
                evaluatePackedGate(base_type, inputs, mask);

            result.known = base.known;
            result.ones = (~base.ones) & base.known & mask;
            break;
        }

        case GateType::XOR:
        case GateType::XNOR:
        {
            std::uint64_t all_known = mask;
            std::uint64_t parity = 0;

            for (const auto &input : inputs)
            {
                all_known &= input.known;
                parity ^= input.ones;
            }

            result.known = all_known & mask;

            if (type == GateType::XOR)
            {
                result.ones = parity & result.known;
            }
            else
            {
                result.ones = (~parity) & result.known & mask;
            }

            break;
        }

        case GateType::NOT:
        {
            result.known = inputs[0].known & mask;
            result.ones =
                (~inputs[0].ones) & result.known & mask;
            break;
        }

        case GateType::BUFF:
        {
            result.known = inputs[0].known & mask;
            result.ones = inputs[0].ones & result.known;
            break;
        }
        }

        return result;
    }

} // anonymous namespace

FaultResults FaultSimulator::simulateParallelPattern(
    const std::vector<std::vector<LogicValue>> &patterns,
    bool fault_dropping) const
{

    FaultResults results;

    // Register all faults.
    for (const Fault &fault : faults_)
    {
        results.addFault(fault);
    }

    // Validate all input patterns before starting simulation.
    for (const auto &pattern : patterns)
    {
        if (pattern.size() != circuit_.primary_inputs.size())
        {
            throw std::invalid_argument(
                "ParallelPattern: input pattern size mismatch");
        }
    }

    std::vector<bool> active_faults(faults_.size(), true);

    // Process patterns in batches of at most 64.
    for (std::size_t batch_start = 0;
         batch_start < patterns.size();
         batch_start += 64)
    {

        const std::size_t batch_size =
            std::min<std::size_t>(
                64,
                patterns.size() - batch_start);

        const std::uint64_t mask =
            (batch_size == 64)
                ? UINT64_MAX
                : ((std::uint64_t{1} << batch_size) - 1);

        // -----------------------------------------
        // 1. Simulate the good circuit in parallel
        // -----------------------------------------

        std::vector<PackedLogic> good_values(
            circuit_.nets.size());

        for (std::size_t pi = 0;
             pi < circuit_.primary_inputs.size();
             ++pi)
        {

            PackedLogic packed_input;

            for (std::size_t bit = 0;
                 bit < batch_size;
                 ++bit)
            {

                LogicValue value =
                    patterns[batch_start + bit][pi];

                const std::uint64_t bit_mask =
                    std::uint64_t{1} << bit;

                if (value == LogicValue::ZERO)
                {
                    packed_input.known |= bit_mask;
                }
                else if (value == LogicValue::ONE)
                {
                    packed_input.known |= bit_mask;
                    packed_input.ones |= bit_mask;
                }
            }

            NetId net_id = circuit_.primary_inputs[pi];

            good_values[static_cast<std::size_t>(net_id)] =
                packed_input;
        }

        std::vector<PackedLogic> gate_inputs;

        for (NetId output_net : circuit_.evaluation_order)
        {

            const Net &net =
                circuit_.nets[static_cast<std::size_t>(output_net)];

            const Gate &gate =
                circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

            gate_inputs.clear();

            for (NetId input_net : gate.inputs)
            {
                gate_inputs.push_back(
                    good_values[static_cast<std::size_t>(input_net)]);
            }

            good_values[static_cast<std::size_t>(output_net)] =
                evaluatePackedGate(
                    gate.type,
                    gate_inputs,
                    mask);
        }

        // -----------------------------------------
        // 2. Simulate each active fault in parallel
        // -----------------------------------------

        for (std::size_t fault_index = 0;
             fault_index < faults_.size();
             ++fault_index)
        {

            if (fault_dropping && !active_faults[fault_index])
            {
                continue;
            }

            const Fault &fault = faults_[fault_index];

            // Validate fault and locate its line.
            FaultInjector injector(circuit_, lines_, fault);

            const Line *fault_line = nullptr;

            for (const Line &line : lines_)
            {
                if (line.id == fault.line_id)
                {
                    fault_line = &line;
                    break;
                }
            }

            if (fault_line == nullptr)
            {
                throw std::invalid_argument(
                    "ParallelPattern: fault line not found");
            }

            const LogicValue stuck_value =
                (fault.stuck_at == StuckAtValue::SA0)
                    ? LogicValue::ZERO
                    : LogicValue::ONE;

            const PackedLogic packed_stuck =
                packedConstant(stuck_value, mask);

            std::vector<PackedLogic> faulty_values =
                good_values;

            // Re-evaluate the faulty circuit.
            for (NetId output_net : circuit_.evaluation_order)
            {

                const Net &net =
                    circuit_.nets[static_cast<std::size_t>(output_net)];

                const Gate &gate =
                    circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

                gate_inputs.clear();

                for (std::size_t input_index = 0;
                     input_index < gate.inputs.size();
                     ++input_index)
                {

                    NetId input_net = gate.inputs[input_index];

                    PackedLogic input_value =
                        faulty_values[static_cast<std::size_t>(input_net)];

                    // Stem fault affects every destination of its net.
                    if (fault_line->isStem() &&
                        fault_line->source_net_id == input_net)
                    {

                        input_value = packed_stuck;
                    }

                    // Branch fault affects one gate input only.
                    if (fault_line->isBranch() &&
                        fault_line->destination.type ==
                            LineDestinationType::GATE_INPUT &&
                        fault_line->destination.gate_id == gate.id &&
                        fault_line->destination.input_index ==
                            static_cast<int>(input_index))
                    {

                        input_value = packed_stuck;
                    }

                    gate_inputs.push_back(input_value);
                }

                faulty_values[static_cast<std::size_t>(output_net)] = evaluatePackedGate(
                    gate.type,
                    gate_inputs,
                    mask);
            }

            // -----------------------------------------
            // 3. Compare primary outputs
            // -----------------------------------------
            std::uint64_t detected_mask = 0;

            for (std::size_t po_index = 0;
                 po_index < circuit_.primary_outputs.size();
                 ++po_index)
            {

                NetId output_net =
                    circuit_.primary_outputs[po_index];

                PackedLogic good_output =
                    good_values[static_cast<std::size_t>(output_net)];

                PackedLogic faulty_output =
                    faulty_values[static_cast<std::size_t>(output_net)];

                if (fault_line->isStem() &&
                    fault_line->source_net_id == output_net)
                {
                    faulty_output = packed_stuck;
                }

                if (fault_line->isBranch() &&
                    fault_line->destination.type ==
                        LineDestinationType::PRIMARY_OUTPUT &&
                    fault_line->destination.primary_output_index ==
                        static_cast<int>(po_index))
                {
                    faulty_output = packed_stuck;
                }

                std::uint64_t difference =
                    good_output.known &
                    faulty_output.known &
                    (good_output.ones ^ faulty_output.ones);

                detected_mask |= difference;
            }

            // Record detections.
            if (detected_mask != 0)
            {

                if (fault_dropping)
                {

                    // Record only the first detecting pattern.
                    std::size_t first_bit = 0;

                    while ((detected_mask & (std::uint64_t{1} << first_bit)) == 0)
                    {
                        ++first_bit;
                    }

                    results.recordDetection(
                        fault.id,
                        batch_start + first_bit);

                    active_faults[fault_index] = false;
                }
                else
                {

                    // Record every detecting pattern.
                    for (std::size_t bit = 0;
                         bit < batch_size;
                         ++bit)
                    {

                        if (detected_mask & (std::uint64_t{1} << bit))
                        {
                            results.recordDetection(
                                fault.id,
                                batch_start + bit);
                        }
                    }
                }
            }
        }
    }

    return results;
}

FaultResults FaultSimulator::simulateParallelFault(
    const std::vector<std::vector<LogicValue>> &patterns,
    bool fault_dropping) const
{

    FaultResults results;

    // Register all faults.
    for (const Fault &fault : faults_)
    {
        results.addFault(fault);
    }

    // Validate input patterns.
    for (const auto &pattern : patterns)
    {
        if (pattern.size() != circuit_.primary_inputs.size())
        {
            throw std::invalid_argument(
                "ParallelFault: input pattern size mismatch");
        }
    }

    // Resolve and validate fault lines once.
    std::vector<const Line *> fault_lines(faults_.size(), nullptr);

    for (std::size_t i = 0; i < faults_.size(); ++i)
    {

        for (const Line &line : lines_)
        {
            if (line.id == faults_[i].line_id)
            {
                fault_lines[i] = &line;
                break;
            }
        }

        if (fault_lines[i] == nullptr)
        {
            throw std::invalid_argument(
                "ParallelFault: fault line not found");
        }

        // Validate fault using the existing injector.
        FaultInjector injector(circuit_, lines_, faults_[i]);
    }

    std::vector<bool> active_faults(faults_.size(), true);

    // Process each input pattern.
    for (std::size_t pattern_index = 0;
         pattern_index < patterns.size();
         ++pattern_index)
    {

        const auto &pattern = patterns[pattern_index];

        // Simulate the good circuit once.
        LogicSimulator good_simulator(circuit_);

        SimulationResult good_result =
            good_simulator.simulate(pattern);

        // Process faults in batches of 64.
        for (std::size_t batch_start = 0;
             batch_start < faults_.size();
             batch_start += 64)
        {

            const std::size_t batch_size =
                std::min<std::size_t>(
                    64,
                    faults_.size() - batch_start);

            const std::uint64_t mask =
                (batch_size == 64)
                    ? UINT64_MAX
                    : ((std::uint64_t{1} << batch_size) - 1);

            // Build a mask containing only active faults.
            std::uint64_t active_mask = 0;

            for (std::size_t bit = 0; bit < batch_size; ++bit)
            {
                if (!fault_dropping ||
                    active_faults[batch_start + bit])
                {

                    active_mask |= (std::uint64_t{1} << bit);
                }
            }

            if (active_mask == 0)
            {
                continue;
            }

            // Initialize faulty net values.
            std::vector<PackedLogic> faulty_values(
                circuit_.nets.size());

            // Every fault lane initially receives the good PI value.
            for (std::size_t pi = 0;
                 pi < circuit_.primary_inputs.size();
                 ++pi)
            {

                NetId net_id = circuit_.primary_inputs[pi];

                faulty_values[static_cast<std::size_t>(net_id)] =
                    packedConstant(pattern[pi], active_mask);
            }

            // Evaluate the faulty circuit.
            std::vector<PackedLogic> gate_inputs;

            for (NetId output_net : circuit_.evaluation_order)
            {

                const Net &net =
                    circuit_.nets[static_cast<std::size_t>(output_net)];

                const Gate &gate =
                    circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

                gate_inputs.clear();

                for (std::size_t input_index = 0;
                     input_index < gate.inputs.size();
                     ++input_index)
                {

                    NetId input_net = gate.inputs[input_index];

                    PackedLogic input_value =
                        faulty_values[static_cast<std::size_t>(input_net)];

                    // Apply the faults targeting this gate input.
                    for (std::size_t bit = 0;
                         bit < batch_size;
                         ++bit)
                    {

                        const std::uint64_t bit_mask =
                            std::uint64_t{1} << bit;

                        if ((active_mask & bit_mask) == 0)
                        {
                            continue;
                        }

                        const std::size_t fault_index =
                            batch_start + bit;

                        const Fault &fault = faults_[fault_index];
                        const Line &line = *fault_lines[fault_index];

                        bool applies = false;

                        // Stem fault affects every destination of its net.
                        if (line.isStem() &&
                            line.source_net_id == input_net)
                        {

                            applies = true;
                        }

                        // Branch fault affects one exact gate input.
                        if (line.isBranch() &&
                            line.destination.type ==
                                LineDestinationType::GATE_INPUT &&
                            line.destination.gate_id == gate.id &&
                            line.destination.input_index ==
                                static_cast<int>(input_index))
                        {

                            applies = true;
                        }

                        if (applies)
                        {

                            input_value.known |= bit_mask;

                            if (fault.stuck_at == StuckAtValue::SA1)
                            {
                                input_value.ones |= bit_mask;
                            }
                            else
                            {
                                input_value.ones &= ~bit_mask;
                            }
                        }
                    }

                    gate_inputs.push_back(input_value);
                }

                faulty_values[static_cast<std::size_t>(output_net)] = evaluatePackedGate(
                    gate.type,
                    gate_inputs,
                    active_mask);
            }

            // Compare faulty outputs with the good outputs.
            std::uint64_t detected_mask = 0;

            for (std::size_t po_index = 0;
                 po_index < circuit_.primary_outputs.size();
                 ++po_index)
            {

                NetId output_net =
                    circuit_.primary_outputs[po_index];

                LogicValue good_output =
                    good_result.outputValue(po_index);

                PackedLogic faulty_output =
                    faulty_values[static_cast<std::size_t>(output_net)];

                // Apply stem or primary-output branch faults.
                for (std::size_t bit = 0;
                     bit < batch_size;
                     ++bit)
                {

                    const std::uint64_t bit_mask =
                        std::uint64_t{1} << bit;

                    if ((active_mask & bit_mask) == 0)
                    {
                        continue;
                    }

                    const std::size_t fault_index =
                        batch_start + bit;

                    const Fault &fault = faults_[fault_index];
                    const Line &line = *fault_lines[fault_index];

                    bool applies = false;

                    if (line.isStem() &&
                        line.source_net_id == output_net)
                    {

                        applies = true;
                    }

                    if (line.isBranch() &&
                        line.destination.type ==
                            LineDestinationType::PRIMARY_OUTPUT &&
                        line.destination.primary_output_index ==
                            static_cast<int>(po_index))
                    {

                        applies = true;
                    }

                    if (applies)
                    {

                        faulty_output.known |= bit_mask;

                        if (fault.stuck_at == StuckAtValue::SA1)
                        {
                            faulty_output.ones |= bit_mask;
                        }
                        else
                        {
                            faulty_output.ones &= ~bit_mask;
                        }
                    }
                }

                // A definite ZERO/ONE difference means detection.
                if (good_output == LogicValue::ZERO)
                {

                    detected_mask |=
                        faulty_output.known &
                        faulty_output.ones &
                        active_mask;
                }
                else if (good_output == LogicValue::ONE)
                {

                    detected_mask |=
                        faulty_output.known &
                        ~faulty_output.ones &
                        active_mask;
                }
            }

            // Record detected faults.
            for (std::size_t bit = 0;
                 bit < batch_size;
                 ++bit)
            {

                const std::uint64_t bit_mask =
                    std::uint64_t{1} << bit;

                if (detected_mask & bit_mask)
                {

                    const std::size_t fault_index =
                        batch_start + bit;

                    results.recordDetection(
                        faults_[fault_index].id,
                        pattern_index);

                    if (fault_dropping)
                    {
                        active_faults[fault_index] = false;
                    }
                }
            }
        }
    }

    return results;
}

SimulationResult FaultSimulator::simulateFaulty(
    const Fault &fault,
    const std::vector<LogicValue> &pattern) const
{
    if (pattern.size() != circuit_.primary_inputs.size())
    {
        throw std::invalid_argument(
            "FaultSimulator: input pattern size mismatch");
    }

    // Create an injector for this specific fault.
    FaultInjector injector(circuit_, lines_, fault);

    // Start all nets as unknown.
    std::vector<LogicValue> values(
        circuit_.nets.size(),
        LogicValue::X);

    // Assign primary input values.
    for (std::size_t i = 0; i < circuit_.primary_inputs.size(); ++i)
    {
        NetId net_id = circuit_.primary_inputs[i];

        values[static_cast<std::size_t>(net_id)] = pattern[i];
    }

    // Evaluate gates in topological order.
    std::vector<LogicValue> gate_inputs;

    for (NetId output_net : circuit_.evaluation_order)
    {

        const Net &net =
            circuit_.nets[static_cast<std::size_t>(output_net)];

        const Gate &gate =
            circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

        gate_inputs.clear();

        for (std::size_t i = 0; i < gate.inputs.size(); ++i)
        {

            NetId input_net = gate.inputs[i];

            LogicValue input_value =
                values[static_cast<std::size_t>(input_net)];

            // Apply a stem fault to the source net.
            input_value = injector.applyToNet(
                input_net,
                input_value);

            // Apply a branch fault to this specific gate input.
            input_value = injector.applyToGateInput(
                gate.id,
                static_cast<int>(i),
                input_value);

            gate_inputs.push_back(input_value);
        }

        values[static_cast<std::size_t>(output_net)] =
            evaluateGate(gate.type, gate_inputs);
    }

    // Read primary outputs and apply output-related faults.
    for (std::size_t i = 0;
         i < circuit_.primary_outputs.size();
         ++i)
    {

        NetId output_net = circuit_.primary_outputs[i];

        LogicValue output_value =
            values[static_cast<std::size_t>(output_net)];

        // Stem fault affects the net wherever it is observed.
        output_value = injector.applyToNet(
            output_net,
            output_value);

        // Branch fault may target this particular PO connection.
        output_value = injector.applyToPrimaryOutput(
            static_cast<int>(i),
            output_value);

        // Store the possibly faulty output value.
        values[static_cast<std::size_t>(output_net)] = output_value;
    }

    return SimulationResult(
        std::move(values),
        circuit_.primary_outputs);
}

bool FaultSimulator::isDetected(
    const SimulationResult &good_result,
    const SimulationResult &faulty_result) const
{
    if (good_result.outputCount() != faulty_result.outputCount())
    {
        throw std::invalid_argument(
            "FaultSimulator: output count mismatch");
    }

    for (std::size_t i = 0;
         i < good_result.outputCount();
         ++i)
    {

        LogicValue good = good_result.outputValue(i);
        LogicValue faulty = faulty_result.outputValue(i);

        // A fault is detected only by a definite 0/1 difference.
        if ((good == LogicValue::ZERO &&
             faulty == LogicValue::ONE) ||
            (good == LogicValue::ONE &&
             faulty == LogicValue::ZERO))
        {

            return true;
        }
    }

    return false;
}

FaultResults FaultSimulator::simulateDeductive(
    const std::vector<std::vector<LogicValue>> &patterns,
    bool fault_dropping) const
{
    FaultResults results;

    // Register all faults.
    for (const Fault &fault : faults_)
        results.addFault(fault);

    // Validate patterns.
    for (const auto &pattern : patterns)
    {
        if (pattern.size() != circuit_.primary_inputs.size())
        {
            throw std::invalid_argument(
                "Deductive: input pattern size mismatch");
        }
    }

    // Resolve fault lines and build a fault lookup table.
    std::vector<const Line *> fault_lines(faults_.size(), nullptr);
    std::unordered_map<FaultId, std::size_t> fault_index;

    for (std::size_t fi = 0; fi < faults_.size(); ++fi)
    {
        fault_index[faults_[fi].id] = fi;

        for (const Line &line : lines_)
        {
            if (line.id == faults_[fi].line_id)
            {
                fault_lines[fi] = &line;
                break;
            }
        }

        if (fault_lines[fi] == nullptr)
        {
            throw std::invalid_argument(
                "Deductive: fault line not found");
        }

        FaultInjector injector(circuit_, lines_, faults_[fi]);
    }

    std::vector<bool> active_faults(faults_.size(), true);

    LogicSimulator good_simulator(circuit_);

    // Process every input pattern.
    for (std::size_t pattern_index = 0;
         pattern_index < patterns.size();
         ++pattern_index)
    {
        SimulationResult good_result =
            good_simulator.simulate(patterns[pattern_index]);

        // Each net stores the ACTUAL faulty value for each fault.
        // FaultId -> faulty LogicValue
        std::vector<std::unordered_map<FaultId, LogicValue>>
            net_faulty_values(circuit_.nets.size());

        // Activate stem faults on primary inputs.
        for (std::size_t fi = 0; fi < faults_.size(); ++fi)
        {
            if (fault_dropping && !active_faults[fi])
                continue;

            const Fault &fault = faults_[fi];
            const Line &line = *fault_lines[fi];

            if (!line.isStem())
                continue;

            NetId source = line.source_net_id;

            bool is_primary_input = false;

            for (NetId pi : circuit_.primary_inputs)
            {
                if (pi == source)
                {
                    is_primary_input = true;
                    break;
                }
            }

            if (!is_primary_input)
                continue;

            LogicValue good_value = good_result.netValue(source);

            LogicValue stuck_value =
                (fault.stuck_at == StuckAtValue::SA0)
                    ? LogicValue::ZERO
                    : LogicValue::ONE;

            if (good_value != stuck_value)
            {
                net_faulty_values[static_cast<std::size_t>(source)][fault.id] = stuck_value;
            }
        }

        // Propagate faults through the circuit.
        for (NetId output_net : circuit_.evaluation_order)
        {
            const Net &net =
                circuit_.nets[static_cast<std::size_t>(output_net)];

            const Gate &gate =
                circuit_.gates[static_cast<std::size_t>(net.driver_gate_id)];

            std::vector<LogicValue> good_inputs;
            good_inputs.reserve(gate.inputs.size());

            std::unordered_set<FaultId> candidates;

            // Collect faults already affecting the input nets.
            for (NetId input_net : gate.inputs)
            {
                good_inputs.push_back(
                    good_result.netValue(input_net));

                const auto &input_faults =
                    net_faulty_values[static_cast<std::size_t>(input_net)];

                for (const auto &entry : input_faults)
                    candidates.insert(entry.first);
            }

            // Add active branch faults targeting this gate.
            for (std::size_t fi = 0; fi < faults_.size(); ++fi)
            {
                if (fault_dropping && !active_faults[fi])
                    continue;

                const Line &line = *fault_lines[fi];

                if (!line.isBranch() ||
                    line.destination.type !=
                        LineDestinationType::GATE_INPUT ||
                    line.destination.gate_id != gate.id)
                {
                    continue;
                }

                int input_index = line.destination.input_index;

                if (input_index < 0 ||
                    static_cast<std::size_t>(input_index) >=
                        gate.inputs.size())
                {
                    throw std::invalid_argument(
                        "Deductive: invalid branch input index");
                }

                LogicValue good_value =
                    good_inputs[static_cast<std::size_t>(input_index)];

                LogicValue stuck_value =
                    (faults_[fi].stuck_at == StuckAtValue::SA0)
                        ? LogicValue::ZERO
                        : LogicValue::ONE;

                if (good_value != stuck_value)
                    candidates.insert(faults_[fi].id);
            }

            // A stem fault on this gate's output must also be considered.
            for (std::size_t fi = 0; fi < faults_.size(); ++fi)
            {
                if (fault_dropping && !active_faults[fi])
                    continue;

                const Line &line = *fault_lines[fi];

                if (line.isStem() &&
                    line.source_net_id == output_net)
                {
                    LogicValue good_output =
                        good_result.netValue(output_net);

                    LogicValue stuck_value =
                        (faults_[fi].stuck_at == StuckAtValue::SA0)
                            ? LogicValue::ZERO
                            : LogicValue::ONE;

                    if (good_output != stuck_value)
                        candidates.insert(faults_[fi].id);
                }
            }

            // Evaluate each fault independently at this gate.
            for (FaultId fault_id : candidates)
            {
                auto fault_it = fault_index.find(fault_id);

                if (fault_it == fault_index.end())
                    throw std::logic_error(
                        "Deductive: candidate fault not found");

                std::size_t fi = fault_it->second;

                if (fault_dropping && !active_faults[fi])
                    continue;

                const Fault &fault = faults_[fi];
                const Line &line = *fault_lines[fi];

                std::vector<LogicValue> faulty_inputs = good_inputs;

                // Use the actual faulty value propagated from upstream.
                for (std::size_t input_index = 0;
                     input_index < gate.inputs.size();
                     ++input_index)
                {
                    NetId input_net = gate.inputs[input_index];

                    const auto &input_faults =
                        net_faulty_values[static_cast<std::size_t>(input_net)];

                    auto propagated = input_faults.find(fault_id);

                    if (propagated != input_faults.end())
                    {
                        faulty_inputs[input_index] = propagated->second;
                    }

                    // Direct branch fault overrides this exact input.
                    if (line.isBranch() &&
                        line.destination.type ==
                            LineDestinationType::GATE_INPUT &&
                        line.destination.gate_id == gate.id &&
                        line.destination.input_index ==
                            static_cast<int>(input_index))
                    {
                        faulty_inputs[input_index] =
                            (fault.stuck_at == StuckAtValue::SA0)
                                ? LogicValue::ZERO
                                : LogicValue::ONE;
                    }
                }

                LogicValue faulty_output =
                    evaluateGate(gate.type, faulty_inputs);

                LogicValue good_output =
                    good_result.netValue(output_net);

                // Apply a stem fault on this gate's output.
                if (line.isStem() &&
                    line.source_net_id == output_net)
                {
                    faulty_output =
                        (fault.stuck_at == StuckAtValue::SA0)
                            ? LogicValue::ZERO
                            : LogicValue::ONE;
                }

                // Keep the actual value, including X.
                // An X difference may become observable downstream.
                if (faulty_output != good_output)
                {
                    net_faulty_values[static_cast<std::size_t>(output_net)][fault_id] = faulty_output;
                }
            }
        }

        // Collect faults detected at primary outputs.
        std::unordered_set<FaultId> detected_faults;

        for (std::size_t po_index = 0;
             po_index < circuit_.primary_outputs.size();
             ++po_index)
        {
            NetId output_net = circuit_.primary_outputs[po_index];

            LogicValue good_output =
                good_result.outputValue(po_index);

            const auto &output_faults =
                net_faulty_values[static_cast<std::size_t>(output_net)];

            for (const auto &entry : output_faults)
            {
                LogicValue faulty_output = entry.second;

                if ((good_output == LogicValue::ZERO &&
                     faulty_output == LogicValue::ONE) ||
                    (good_output == LogicValue::ONE &&
                     faulty_output == LogicValue::ZERO))
                {
                    detected_faults.insert(entry.first);
                }
            }
        }

        // Check primary-output branch faults separately.
        for (std::size_t fi = 0; fi < faults_.size(); ++fi)
        {
            if (fault_dropping && !active_faults[fi])
                continue;

            const Line &line = *fault_lines[fi];

            if (!line.isBranch() ||
                line.destination.type !=
                    LineDestinationType::PRIMARY_OUTPUT)
            {
                continue;
            }

            int po_index = line.destination.primary_output_index;

            if (po_index < 0 ||
                static_cast<std::size_t>(po_index) >=
                    circuit_.primary_outputs.size())
            {
                throw std::invalid_argument(
                    "Deductive: invalid primary output index");
            }

            LogicValue good_output =
                good_result.outputValue(
                    static_cast<std::size_t>(po_index));

            LogicValue stuck_value =
                (faults_[fi].stuck_at == StuckAtValue::SA0)
                    ? LogicValue::ZERO
                    : LogicValue::ONE;

            if ((good_output == LogicValue::ZERO &&
                 stuck_value == LogicValue::ONE) ||
                (good_output == LogicValue::ONE &&
                 stuck_value == LogicValue::ZERO))
            {
                detected_faults.insert(faults_[fi].id);
            }
        }

        // Record detections and apply fault dropping.
        for (FaultId fault_id : detected_faults)
        {
            results.recordDetection(fault_id, pattern_index);

            if (fault_dropping)
                active_faults[fault_index.at(fault_id)] = false;
        }
    }

    return results;
}

FaultResults FaultSimulator::simulate(
    const std::vector<std::vector<LogicValue>> &patterns,
    bool fault_dropping) const
{
    FaultResults results;

    // Register every fault, including faults that remain undetected.
    for (const Fault &fault : faults_)
    {
        results.addFault(fault);
    }

    // Good-circuit simulator.
    LogicSimulator good_simulator(circuit_);

    // Track which faults are still active.
    std::vector<bool> active_faults(faults_.size(), true);

    for (std::size_t pattern_index = 0;
         pattern_index < patterns.size();
         ++pattern_index)
    {

        const auto &pattern = patterns[pattern_index];

        // Simulate the fault-free circuit once per pattern.
        SimulationResult good_result =
            good_simulator.simulate(pattern);

        // Simulate each active fault.
        for (std::size_t fault_index = 0;
             fault_index < faults_.size();
             ++fault_index)
        {

            if (fault_dropping && !active_faults[fault_index])
            {
                continue;
            }

            const Fault &fault = faults_[fault_index];

            SimulationResult faulty_result =
                simulateFaulty(fault, pattern);

            if (isDetected(good_result, faulty_result))
            {

                results.recordDetection(
                    fault.id,
                    pattern_index);

                // Once detected, this fault can be dropped.
                if (fault_dropping)
                {
                    active_faults[fault_index] = false;
                }
            }
        }
    }

    return results;
}
