#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

#include "Scanner.h"
#include "../../include/Parser.h"
#include "FaultGenerator.h"
#include "FaultCollapser.h"
#include "PODEM.h"
#include "ATPGValidator.h"

void check(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);

    std::cout << "PASSED: " << message << '\n';
}

int main()
{
    try
    {
        const std::string source =
            "INPUT(A)\n"
            "INPUT(B)\n"
            "OUTPUT(Y)\n"
            "Y = AND(A, B)\n";

        // 1. Scanner
        Scanner scanner(source);
        std::size_t tokenCount = 0;

        while (scanner.hasTokens())
        {
            Token token = scanner.popToken();
            ++tokenCount;

            if (token.type == TokenType::END_OF_FILE)
                break;
        }

        check(tokenCount > 0, "Scanner generates tokens");

        // 2. Parser
        Parser parser(source);
        check(parser.getSyntaxTree() != nullptr,
              "Parser builds syntax tree");

        // 3. Circuit Builder
        Circuit circuit = parser.buildCircuit();

        check(circuit.primary_inputs.size() == 2,
              "Circuit has two primary inputs");

        check(circuit.primary_outputs.size() == 1,
              "Circuit has one primary output");

        check(circuit.gates.size() == 1,
              "Circuit has one gate");

        // 4. Line Generation
        std::vector<Line> lines = generateLines(circuit);

        check(!lines.empty(), "Generate circuit lines");

        // 5. Fault Generation
        std::vector<Fault> allFaults = generateFaults(lines);

        check(allFaults.size() == lines.size() * 2,
              "Generate SA0 and SA1 faults");

        // 6. Fault Collapsing
        CollapseResult collapsed = collapseFaults(
            circuit,
            lines,
            allFaults,
            CollapseMode::EQUIVALENCE
        );

        check(!collapsed.faults.empty(),
              "Fault collapsing produces representative faults");

        check(collapsed.faults.size() <= allFaults.size(),
              "Collapsed fault count does not increase");

        // 7. PODEM
        PODEM podem(circuit, lines);

        std::vector<std::pair<Fault, PODEMResult>> candidates;

        for (const Fault& fault : collapsed.faults)
        {
            PODEMResult result = podem.generateTest(fault);

            std::cout << "Fault " << fault.id
                      << " -> "
                      << podemStatusToString(result.status)
                      << '\n';

            candidates.push_back({fault, result});
        }

        check(!candidates.empty(),
              "PODEM processes collapsed faults");

        // 8. ATPG Validation
        ATPGValidator validator(circuit, lines);

        ATPGValidationReport report =
            validator.validateAll(candidates);

        check(report.totalFaults() == collapsed.faults.size(),
              "Validator processes all PODEM candidates");

        check(report.detectedCount() > 0,
              "At least one fault is detected");

        std::cout << "\n========== FULL FLOW SUMMARY ==========\n";
        std::cout << "Tokens: " << tokenCount << '\n';
        std::cout << "Lines: " << lines.size() << '\n';
        std::cout << "Original faults: " << allFaults.size() << '\n';
        std::cout << "Collapsed faults: " << collapsed.faults.size() << '\n';
        std::cout << "Detected faults: " << report.detectedCount() << '\n';

        std::cout << "\nALL FULL FLOW TESTS PASSED\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "\nFULL FLOW TEST FAILED: "
                  << e.what() << '\n';
        return 1;
    }
}