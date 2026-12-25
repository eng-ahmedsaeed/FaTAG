// Common.h
// Purpose : Shared types used by every module (IDs, gate types, logic values,
//           error codes, exit codes). Defined once so no module redefines them.
// Input   : none
// Output  : type definitions + tiny inline helpers only
#ifndef FATAG_COMMON_H
#define FATAG_COMMON_H

#include <string>

using NetId   = int;
using GateId  = int;
using LineId  = int;
using FaultId = int;

constexpr int INVALID_ID = -1;

enum class GateType {
    AND,
    OR,
    NAND,
    NOR,
    XOR,
    XNOR,
    NOT,
    BUFF
};

// Two-/three-valued logic. Five-valued (D, D_BAR) lives in Logic5.h (Stage 5).
enum class LogicValue {
    ZERO,
    ONE,
    X
};

// Parser diagnostics (spec section 6).
enum class ErrorCode {
    NONE = 0,
    E01,  // Unknown gate type
    E02,  // Malformed line
    E03,  // Wrong input count
    E04,  // Duplicate driver
    E05,  // Undriven net
    E06,  // OUTPUT on nonexistent net
    E07,  // Combinational loop
    E08,  // Duplicate INPUT/OUTPUT
    E09,  // No INPUT or no OUTPUT
    E10,  // Unsupported construct (e.g. DFF)
    USAGE_IO  // command-line usage or file I/O problem
};

// Process exit codes (spec section 5.3).
enum class ExitCode {
    SUCCESS        = 0,
    USAGE_IO_ERROR = 1,
    SYNTAX_ERROR   = 2,
    SEMANTIC_ERROR = 3
};

// Result of an operation that can fail with a line-numbered diagnostic.
struct Status {
    ErrorCode   code = ErrorCode::NONE;
    int         line = 0;      // 0 = not applicable
    std::string message;

    bool ok() const { return code == ErrorCode::NONE; }
};

inline const char* errorCodeToString(ErrorCode c) {
    switch (c) {
        case ErrorCode::NONE:     return "OK";
        case ErrorCode::E01:      return "E01";
        case ErrorCode::E02:      return "E02";
        case ErrorCode::E03:      return "E03";
        case ErrorCode::E04:      return "E04";
        case ErrorCode::E05:      return "E05";
        case ErrorCode::E06:      return "E06";
        case ErrorCode::E07:      return "E07";
        case ErrorCode::E08:      return "E08";
        case ErrorCode::E09:      return "E09";
        case ErrorCode::E10:      return "E10";
        case ErrorCode::USAGE_IO: return "USAGE";
    }
    return "?";
}

// Human-readable meaning of each code (spec section 6).
inline const char* errorDescription(ErrorCode c) {
    switch (c) {
        case ErrorCode::NONE:     return "No error";
        case ErrorCode::E01:      return "Unknown gate type";
        case ErrorCode::E02:      return "Malformed line";
        case ErrorCode::E03:      return "Wrong number of gate inputs";
        case ErrorCode::E04:      return "Duplicate driver";
        case ErrorCode::E05:      return "Undriven net";
        case ErrorCode::E06:      return "OUTPUT declared for a net that does not exist";
        case ErrorCode::E07:      return "Combinational loop";
        case ErrorCode::E08:      return "Duplicate INPUT or OUTPUT declaration";
        case ErrorCode::E09:      return "No INPUT or no OUTPUT declared";
        case ErrorCode::E10:      return "Unsupported construct";
        case ErrorCode::USAGE_IO: return "Usage or I/O error";
    }
    return "Unknown error";
}

// Builds the single stderr line required by spec section 5.3:
//   ERROR <code> line <n>: <message>
// Example: ERROR E01 line 12: Unknown gate type: FOO
// The description is always shown; any extra detail in Status::message is appended.
inline std::string formatError(const Status& s)
{
    std::string out = "ERROR ";
    out += errorCodeToString(s.code);

    if (s.line > 0)
    {
        out += " line " + std::to_string(s.line);
    }

    out += ": ";

    if (!s.message.empty())
    {
        out += s.message;
    }
    else
    {
        out += errorDescription(s.code);
    }

    return out;
}

// Syntax errors -> exit 2, semantic errors -> exit 3, usage/I-O -> exit 1.
inline ExitCode exitCodeFor(ErrorCode c) {
    switch (c) {
        case ErrorCode::NONE:
            return ExitCode::SUCCESS;
        case ErrorCode::E01:
        case ErrorCode::E02:
        case ErrorCode::E03:
        case ErrorCode::E10:
            return ExitCode::SYNTAX_ERROR;
        case ErrorCode::E04:
        case ErrorCode::E05:
        case ErrorCode::E06:
        case ErrorCode::E07:
        case ErrorCode::E08:
        case ErrorCode::E09:
            return ExitCode::SEMANTIC_ERROR;
        case ErrorCode::USAGE_IO:
            return ExitCode::USAGE_IO_ERROR;
    }
    return ExitCode::USAGE_IO_ERROR;
}

#endif  // FATAG_COMMON_H