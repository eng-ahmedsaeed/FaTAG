#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include "../../include/Parser.h"
#include "../../include/Circuit.h"


using namespace std;

static void require(bool condition, const string& message)
{
    if (!condition)
        throw runtime_error(message);
}

static NetId netId(const Circuit& c, const string& name)
{
    NetId id = c.findNet(name);
    require(id != INVALID_ID, "Missing net: " + name);
    return id;
}

static void requireFanout(const Circuit& c, const string& netName,
                          GateId expectedGate, int expectedInputIndex)
{
    const Net& net = c.nets.at(static_cast<size_t>(netId(c, netName)));
    int matches = 0;

    for (const FanoutConnection& fanout : net.fanouts)
    {
        if (fanout.gate_id == expectedGate &&
            fanout.input_index == expectedInputIndex)
        {
            ++matches;
        }
    }

    require(matches == 1,
            "Expected exactly one fanout from " + netName +
            " to gate " + to_string(expectedGate) +
            " input " + to_string(expectedInputIndex));
}

int main(int argc, char* argv[])
{
    if (argc != 2)
    {
        cerr << "Usage: circuit_structure_test.exe <bench-file>\n";
        return 1;
    }

    try
    {
        ifstream inputFile(argv[1]);

if (!inputFile.is_open())
{
    throw runtime_error("Cannot open BENCH file");
}

stringstream buffer;
buffer << inputFile.rdbuf();

string sourceCode = buffer.str();

Parser parser(sourceCode);
        Circuit c = parser.buildCircuit();

        // Gate IDs follow source assignment order:
        // G0=Y, G1=N2, G2=N1, G3=Z.
        require(c.gates.size() == 4, "Expected exactly 4 gates");
        require(c.nets.size() == 7, "Expected exactly 6 nets");
        require(c.primary_inputs.size() == 3, "Expected 3 primary inputs");
        require(c.primary_outputs.size() == 2, "Expected 2 primary outputs");

        NetId A  = netId(c, "A");
        NetId B  = netId(c, "B");
        NetId C  = netId(c, "C");
        NetId Y  = netId(c, "Y");
        NetId Z  = netId(c, "Z");
        NetId N1 = netId(c, "N1");
        NetId N2 = netId(c, "N2");

        // Gate connectivity and input-pin ordering.
        require(c.gates.at(0).output == Y, "G0 must drive Y");
        require(c.gates.at(0).inputs == vector<NetId>({N2, N1}),
                "G0 inputs must be [N2, N1]");

        require(c.gates.at(1).output == N2, "G1 must drive N2");
        require(c.gates.at(1).inputs == vector<NetId>({N1, C}),
                "G1 inputs must be [N1, C]");

        require(c.gates.at(2).output == N1, "G2 must drive N1");
        require(c.gates.at(2).inputs == vector<NetId>({A, B}),
                "G2 inputs must be [A, B]");

        require(c.gates.at(3).output == Z, "G3 must drive Z");
        require(c.gates.at(3).inputs == vector<NetId>({Y}),
                "G3 input must be [Y]");

        // Exact topological order of output nets.
        vector<NetId> expectedOrder = {N1, N2, Y, Z};
        require(c.evaluation_order == expectedOrder,
                "Incorrect evaluation_order. Expected N1, N2, Y, Z");

        // PIs are level 0; each gate output is one level above its deepest input.
        require(c.levels.at(static_cast<size_t>(A)) == 0, "A level must be 0");
        require(c.levels.at(static_cast<size_t>(B)) == 0, "B level must be 0");
        require(c.levels.at(static_cast<size_t>(C)) == 0, "C level must be 0");
        require(c.levels.at(static_cast<size_t>(N1)) == 1, "N1 level must be 1");
        require(c.levels.at(static_cast<size_t>(N2)) == 2, "N2 level must be 2");
        require(c.levels.at(static_cast<size_t>(Y)) == 3, "Y level must be 3");
        require(c.levels.at(static_cast<size_t>(Z)) == 4, "Z level must be 4");
        require(c.depth == 4, "Circuit depth must be 4");

        // Driver bookkeeping.
        require(c.nets.at(static_cast<size_t>(A)).driver_gate_id == INVALID_ID,
                "Primary input A must not have a gate driver");
        require(c.nets.at(static_cast<size_t>(N1)).driver_gate_id == 2,
                "N1 driver must be G2");
        require(c.nets.at(static_cast<size_t>(N2)).driver_gate_id == 1,
                "N2 driver must be G1");
        require(c.nets.at(static_cast<size_t>(Y)).driver_gate_id == 0,
                "Y driver must be G0");
        require(c.nets.at(static_cast<size_t>(Z)).driver_gate_id == 3,
                "Z driver must be G3");

        // Fanout bookkeeping: one record per gate input pin.
        requireFanout(c, "A", 2, 0);
        requireFanout(c, "B", 2, 1);
        requireFanout(c, "N1", 1, 0);
        requireFanout(c, "N1", 0, 1);
        requireFanout(c, "C", 1, 1);
        requireFanout(c, "N2", 0, 0);
        requireFanout(c, "Y", 3, 0);

        cout << "[PASS] Gate connectivity\n";
        cout << "[PASS] Topological evaluation order\n";
        cout << "[PASS] Per-net levels\n";
        cout << "[PASS] Circuit depth\n";
        cout << "[PASS] Driver bookkeeping\n";
        cout << "[PASS] Fanout bookkeeping\n";
        cout << "ALL CIRCUIT STRUCTURE CHECKS PASSED\n";
        return 0;
    }
    catch (const exception& e)
    {
        cerr << "[FAIL] " << e.what() << '\n';
        return 2;
    }
}
