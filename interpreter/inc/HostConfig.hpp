#ifndef HOST_CONFIG_HPP
#define HOST_CONFIG_HPP

#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace litecode {

/**
 * @brief Parsed command-line and environment configuration for the CLI.
 *
 * The host config keeps runtime switches in one place so the driver can decide
 * between script mode, REPL mode, diagnostic output, and the bytecode VM path.
 */
struct CliOptions {
    bool dumpTokens = false;
    bool dumpAst = false;
    bool structuredDiagnostics = false;
    bool structuredDiagnosticsSet = false;
    bool useBytecode = false;
    size_t replAutoResetEvery = 0;
    size_t replMaxBatches = 32;
    bool replMaxBatchesSet = false;
    std::string scriptPath;
    bool showHelp = false;
    bool showVersion = false;
    bool hasError = false;
    std::string errorMessage;
};

/** @brief Removes only surrounding spaces and tabs from a command-line value. */
inline std::string trimOptionValue(const std::string& value) {
    std::size_t start = 0;
    while (start < value.size() && (value[start] == ' ' || value[start] == '\t')) {
        ++start;
    }
    std::size_t end = value.size();
    while (end > start && (value[end - 1] == ' ' || value[end - 1] == '\t')) {
        --end;
    }
    return value.substr(start, end - start);
}

/**
 * @brief Parses a complete non-negative decimal option value into `size_t`.
 * @return False for empty, signed, non-decimal, trailing-junk, or overflowing input.
 */
inline bool parseOptionSizeValue(const std::string& value, size_t& out) {
    std::string trimmed = trimOptionValue(value);
    if (trimmed.empty()) {
        return false;
    }
    for (unsigned char ch : trimmed) {
        if (!std::isdigit(ch)) {
            return false;
        }
    }
    errno = 0;
    char* end = nullptr;
    unsigned long long parsed = std::strtoull(trimmed.c_str(), &end, 10);
    if (errno == ERANGE || end == trimmed.c_str() || *end != '\0' ||
        parsed > static_cast<unsigned long long>(std::numeric_limits<size_t>::max())) {
        return false;
    }
    out = static_cast<size_t>(parsed);
    return true;
}

/**
 * @brief Parses CLI arguments and validates project-specific options.
 * @param argc Argument count passed to the process entrypoint.
 * @param argv Argument vector passed to the process entrypoint.
 * @return Normalized runtime configuration with any parse errors recorded.
 *
 * This function intentionally keeps the top-level command surface small: it
 * handles the script path, REPL toggles, debug output, and bytecode selection.
 * Invalid or unknown options stop parsing and are returned as `hasError`; help
 * and version suppress later validation because they exit before execution.
 */
inline CliOptions parseCliArguments(int argc, char** argv) {
    CliOptions options;

    for (int i = 1; i < argc; ++i) {
        std::string arg(argv[i]);

        if (arg == "--help") {
            options.showHelp = true;
            continue;
        }
        if (arg == "--version") {
            options.showVersion = true;
            continue;
        }
        if (arg == "--dump-tokens") {
            options.dumpTokens = true;
            continue;
        }
        if (arg == "--dump-ast") {
            options.dumpAst = true;
            continue;
        }
        if (arg == "--vm" || arg == "--bytecode") {
            options.useBytecode = true;
            continue;
        }
        if (arg == "--diagnostics=structured") {
            options.structuredDiagnostics = true;
            options.structuredDiagnosticsSet = true;
            continue;
        }
        if (arg == "--diagnostics=legacy") {
            options.structuredDiagnostics = false;
            options.structuredDiagnosticsSet = true;
            continue;
        }
        if (arg.rfind("--repl-auto-reset=", 0) == 0) {
            std::string value = arg.substr(std::string("--repl-auto-reset=").size());
            size_t parsed = 0;
            if (!parseOptionSizeValue(value, parsed)) {
                options.hasError = true;
                options.errorMessage = "Invalid value for --repl-auto-reset";
                return options;
            }
            options.replAutoResetEvery = parsed;
            continue;
        }
        if (arg.rfind("--repl-max-batches=", 0) == 0) {
            std::string value = arg.substr(std::string("--repl-max-batches=").size());
            size_t parsed = 0;
            if (!parseOptionSizeValue(value, parsed)) {
                options.hasError = true;
                options.errorMessage = "Invalid value for --repl-max-batches";
                return options;
            }
            options.replMaxBatches = parsed;
            options.replMaxBatchesSet = true;
            continue;
        }
        if (arg.rfind("--", 0) == 0) {
            options.hasError = true;
            options.errorMessage = "Unknown option: " + arg;
            return options;
        }

        if (!options.scriptPath.empty()) {
            options.hasError = true;
            options.errorMessage = "Too many positional arguments";
            return options;
        }
        options.scriptPath = arg;
    }

    if (options.showHelp || options.showVersion) {
        return options;
    }

    if (options.scriptPath.empty()) {
        return options;
    }

    return options;
}

enum class DiagnosticStage {
    Parse,
    Resolve,
    Runtime
};

/**
 * @brief Reads a boolean environment toggle.
 *
 * Unset, empty, or exactly `"0"` returns false; any other nonempty value returns true.
 */
inline bool envFlagEnabled(const char* envVarName) {
    if (envVarName == nullptr) {
        return false;
    }
    const char* env = std::getenv(envVarName);
    if (env == nullptr || std::string(env).empty()) {
        return false;
    }
    return std::string(env) != "0";
}

inline std::optional<bool>& structuredDiagnosticsOverrideStorage() {
    static std::optional<bool> overrideValue = std::nullopt;
    return overrideValue;
}

/**
 * @brief Sets or clears the CLI override for structured diagnostic formatting.
 */
inline void setStructuredDiagnosticsOverride(std::optional<bool> overrideValue) {
    structuredDiagnosticsOverrideStorage() = overrideValue;
}

/**
 * @brief Returns whether structured diagnostics are enabled.
 *
 * An explicit CLI override takes precedence over `LITECODE_STRUCTURED_DIAGNOSTICS`.
 */
inline bool structuredDiagnosticsEnabled() {
    const auto& overrideValue = structuredDiagnosticsOverrideStorage();
    if (overrideValue.has_value()) {
        return *overrideValue;
    }
    return envFlagEnabled("LITECODE_STRUCTURED_DIAGNOSTICS");
}

/** @brief Formats one diagnostic in the shared structured representation. */
inline std::string formatDiagnostic(DiagnosticStage stage,
                                    int line,
                                    const std::string& location,
                                    const std::string& message) {
    std::ostringstream out;
    const char* stageName = "unknown";
    switch (stage) {
        case DiagnosticStage::Parse: stageName = "parse"; break;
        case DiagnosticStage::Resolve: stageName = "resolve"; break;
        case DiagnosticStage::Runtime: stageName = "runtime"; break;
    }

    out << "[" << stageName << "] "
        << "[line " << line << "]"
        << " at '" << location << "': "
        << message;
    return out.str();
}

/**
 * @brief Reads a positive decimal environment setting with default and upper-bound policy.
 *
 * Missing, empty, invalid (signed, non-numeric, trailing junk, overflowing), or zero
 * values return `defaultValue`; values above `upperBound` clamp to `upperBound`.
 */
inline size_t parsePositiveSizeEnv(const char* envVarName,
                                  size_t defaultValue,
                                  size_t upperBound) {
    if (envVarName == nullptr) {
        return defaultValue;
    }

    const char* raw = std::getenv(envVarName);
    if (raw == nullptr) {
        return defaultValue;
    }

    size_t parsed = 0;
    if (!parseOptionSizeValue(raw, parsed) || parsed == 0) {
        return defaultValue;
    }
    if (parsed > upperBound) {
        return upperBound;
    }
    return parsed;
}

/** @brief Returns the help text shared by the REPL `.help` command. */
inline std::string replHelpText() {
    return
        "Litecode REPL commands:\n"
        "  .help   Show this help\n"
        "  .reset  Clear the current interpreter state\n"
        "  .quit   Exit the REPL\n";
}

/** @brief Returns command-line usage text for help and invalid-option output. */
inline std::string usageText() {
    return
        "Usage: litecode [script.lox]\n"
        "       litecode --help\n"
        "       litecode --version\n"
        "       litecode [--dump-tokens] [--dump-ast] [--vm] [--diagnostics=structured|legacy]\n"
        "                [--repl-auto-reset=N] [--repl-max-batches=N] [script.lox]\n\n"
        "Litecode runs a script file or starts an interactive REPL when no file is provided.\n"
        "Use --vm to execute via the bytecode VM bootstrap path.\n"
        "Use --help to show this message.\n";
}

/** @brief Returns the product version banner. */
inline std::string versionText() {
    return
        "Litecode version 0.1.0\n"
        "A compact interpreter built from the ground up in C++.\n";
}

}  // namespace litecode

#endif  // HOST_CONFIG_HPP
