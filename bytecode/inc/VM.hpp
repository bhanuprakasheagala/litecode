#ifndef VM_HPP
#define VM_HPP

#include <cstdint>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>
#include <variant>

#include "Chunk.hpp"

namespace bytecode {

/**
 * @brief Status returned by the experimental bytecode execution path.
 * @details CompileError is reserved for the combined host pipeline; the VM itself returns Ok or RuntimeError.
 */
enum class InterpretStatus {
    Ok,
    CompileError,
    RuntimeError
};

/**
 * @brief Runtime value used by the bytecode VM.
 *
 * This is the VM-side equivalent of the tree-walk runtime value. It is smaller
 * than the tree-walk model but covers the same essential categories: numbers,
 * strings, booleans, nil, and callable function objects.
 */
using Value = std::variant<std::nullptr_t, bool, double, std::string, std::shared_ptr<Function>>;

/**
 * @brief Stack-oriented execution engine paired with Litecode's bytecode compiler.
 *
 * This is the `--vm` alternative to the default tree-walk interpreter: it executes
 * compiler-produced chunks rather than traversing AST nodes. It exists to explore
 * bytecode execution while the tree-walk interpreter remains the complete,
 * authoritative runtime.
 *
 * The VM uses an operand stack, local slots, and globals. Function calls use fresh
 * VM frames that share the caller's global store; lexical closures and the parsed
 * class/property opcodes are not implemented by this execution loop.
 */
class VirtualMachine {
public:
    VirtualMachine() = default;
    VirtualMachine(const VirtualMachine&) = delete;
    VirtualMachine& operator=(const VirtualMachine&) = delete;
    VirtualMachine(VirtualMachine&&) = delete;
    VirtualMachine& operator=(VirtualMachine&&) = delete;

    /**
     * @brief Executes one compiled chunk, writing stdout to `out` and diagnostics to `err`.
     */
    InterpretStatus interpret(const Chunk& chunk, std::ostream& out, std::ostream& err);
    InterpretStatus interpret(const Chunk& chunk, std::ostream& out);

private:
    std::vector<Value> stack_;
    std::vector<Value> locals_;
    std::unordered_map<std::string, Value> ownedGlobals_;
    std::unordered_map<std::string, Value>* globals_ = &ownedGlobals_;
    Value returnValue_ = nullptr;
    bool hasReturnValue_ = false;
    bool suppressResultOutput_ = false;
    std::size_t ip_ = 0;

    void push(const Value& value);
    bool pop(Value& out, std::ostream& err);
    bool readU8(const Chunk& chunk, uint8_t& out, std::ostream& err);
    bool readU16(const Chunk& chunk, uint16_t& out, std::ostream& err);
    InterpretStatus runtimeError(std::ostream& err, const std::string& message);
    InterpretStatus interpretFunction(const Function& function,
                                      const std::vector<Value>& args,
                                      std::ostream& out,
                                      std::ostream& err,
                                      Value& resultOut);

    static bool isTruthy(const Value& value);
    static bool isEqual(const Value& lhs, const Value& rhs);
    static std::string stringify(const Value& value);
};

}  // namespace bytecode

#endif  // VM_HPP
