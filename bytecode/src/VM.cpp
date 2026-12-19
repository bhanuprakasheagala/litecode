#include "VM.hpp"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <utility>

namespace bytecode {

InterpretStatus VirtualMachine::interpret(const Chunk& chunk, std::ostream& out) {
    return interpret(chunk, out, std::cerr);
}

InterpretStatus VirtualMachine::runtimeError(std::ostream& err, const std::string& message) {
    err << message << '\n';
    return InterpretStatus::RuntimeError;
}

bool VirtualMachine::pop(Value& out, std::ostream& err) {
    if (stack_.empty()) {
        err << "VM stack underflow.\n";
        return false;
    }
    out = std::move(stack_.back());
    stack_.pop_back();
    return true;
}

bool VirtualMachine::readU8(const Chunk& chunk, uint8_t& out, std::ostream& err) {
    if (ip_ >= chunk.code().size()) {
        err << "Unexpected end of bytecode.\n";
        return false;
    }
    out = chunk.code()[ip_++];
    return true;
}

bool VirtualMachine::readU16(const Chunk& chunk, uint16_t& out, std::ostream& err) {
    if (ip_ + 1 >= chunk.code().size()) {
        err << "Unexpected end of bytecode operand.\n";
        return false;
    }
    const uint16_t hi = chunk.code()[ip_++];
    const uint16_t lo = chunk.code()[ip_++];
    out = static_cast<uint16_t>((hi << 8) | lo);
    return true;
}

InterpretStatus VirtualMachine::interpret(const Chunk& chunk, std::ostream& out, std::ostream& err) {
    returnValue_ = nullptr;
    hasReturnValue_ = false;
    ip_ = 0;
    stack_.clear();

    const auto& code = chunk.code();
    const auto& constants = chunk.constants();

    while (ip_ < code.size()) {
        const auto op = static_cast<OpCode>(code[ip_++]);
        switch (op) {
            case OpCode::Constant: {
                uint16_t index = 0;
                if (!readU16(chunk, index, err)) return InterpretStatus::RuntimeError;
                if (index >= constants.size()) {
                    return runtimeError(err, "Constant index out of range.");
                }
                push(constants[index]);
                break;
            }
            case OpCode::Nil:
                push(nullptr);
                break;
            case OpCode::True:
                push(true);
                break;
            case OpCode::False:
                push(false);
                break;
            case OpCode::Negate: {
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(value)) {
                    return runtimeError(err, "Operand must be a number.");
                }
                push(-std::get<double>(value));
                break;
            }
            case OpCode::Add: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (std::holds_alternative<double>(lhs) && std::holds_alternative<double>(rhs)) {
                    push(std::get<double>(lhs) + std::get<double>(rhs));
                } else if (std::holds_alternative<std::string>(lhs) && std::holds_alternative<std::string>(rhs)) {
                    push(std::get<std::string>(lhs) + std::get<std::string>(rhs));
                } else {
                    return runtimeError(err, "Operands must be two numbers or two strings.");
                }
                break;
            }
            case OpCode::Subtract: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) - std::get<double>(rhs));
                break;
            }
            case OpCode::Multiply: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) * std::get<double>(rhs));
                break;
            }
            case OpCode::Divide: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) / std::get<double>(rhs));
                break;
            }
            case OpCode::Equal: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                push(isEqual(lhs, rhs));
                break;
            }
            case OpCode::NotEqual: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                push(!isEqual(lhs, rhs));
                break;
            }
            case OpCode::Greater: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) > std::get<double>(rhs));
                break;
            }
            case OpCode::GreaterEqual: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) >= std::get<double>(rhs));
                break;
            }
            case OpCode::Less: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) < std::get<double>(rhs));
                break;
            }
            case OpCode::LessEqual: {
                Value rhs;
                Value lhs;
                if (!pop(rhs, err) || !pop(lhs, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<double>(lhs) || !std::holds_alternative<double>(rhs)) {
                    return runtimeError(err, "Operands must be numbers.");
                }
                push(std::get<double>(lhs) <= std::get<double>(rhs));
                break;
            }
            case OpCode::Print: {
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                out << stringify(value) << '\n';
                break;
            }
            case OpCode::Pop: {
                Value discarded;
                if (!pop(discarded, err)) return InterpretStatus::RuntimeError;
                break;
            }
            case OpCode::Not: {
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                push(!isTruthy(value));
                break;
            }
            case OpCode::JumpIfFalse: {
                uint16_t target = 0;
                if (!readU16(chunk, target, err)) return InterpretStatus::RuntimeError;
                if (target > code.size()) {
                    return runtimeError(err, "Jump target out of range.");
                }
                Value condition;
                if (!pop(condition, err)) return InterpretStatus::RuntimeError;
                if (!isTruthy(condition)) {
                    ip_ = target;
                }
                break;
            }
            case OpCode::Jump: {
                uint16_t target = 0;
                if (!readU16(chunk, target, err)) return InterpretStatus::RuntimeError;
                if (target > code.size()) {
                    return runtimeError(err, "Jump target out of range.");
                }
                ip_ = target;
                break;
            }
            case OpCode::DefineGlobal: {
                uint16_t index = 0;
                if (!readU16(chunk, index, err)) return InterpretStatus::RuntimeError;
                if (index >= constants.size() || !std::holds_alternative<std::string>(constants[index])) {
                    return runtimeError(err, "Invalid global name constant.");
                }
                const std::string& name = std::get<std::string>(constants[index]);
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                (*globals_)[name] = value;
                push(value);
                break;
            }
            case OpCode::GetGlobal: {
                uint16_t index = 0;
                if (!readU16(chunk, index, err)) return InterpretStatus::RuntimeError;
                if (index >= constants.size() || !std::holds_alternative<std::string>(constants[index])) {
                    return runtimeError(err, "Invalid global name constant.");
                }
                const std::string& name = std::get<std::string>(constants[index]);
                const auto it = globals_->find(name);
                if (it == globals_->end()) {
                    return runtimeError(err, "Undefined variable '" + name + "'.");
                }
                push(it->second);
                break;
            }
            case OpCode::SetGlobal: {
                uint16_t index = 0;
                if (!readU16(chunk, index, err)) return InterpretStatus::RuntimeError;
                if (index >= constants.size() || !std::holds_alternative<std::string>(constants[index])) {
                    return runtimeError(err, "Invalid global name constant.");
                }
                const std::string& name = std::get<std::string>(constants[index]);
                auto it = globals_->find(name);
                if (it == globals_->end()) {
                    return runtimeError(err, "Undefined variable '" + name + "'.");
                }
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                it->second = value;
                push(value);
                break;
            }
            case OpCode::GetLocal: {
                uint16_t slot = 0;
                if (!readU16(chunk, slot, err)) return InterpretStatus::RuntimeError;
                if (slot >= locals_.size()) {
                    return runtimeError(err, "Local variable slot out of range.");
                }
                push(locals_[slot]);
                break;
            }
            case OpCode::SetLocal: {
                uint16_t slot = 0;
                if (!readU16(chunk, slot, err)) return InterpretStatus::RuntimeError;
                if (slot >= locals_.size()) {
                    locals_.resize(static_cast<std::size_t>(slot) + 1);
                }
                Value value;
                if (!pop(value, err)) return InterpretStatus::RuntimeError;
                locals_[slot] = value;
                push(value);
                break;
            }
            case OpCode::Call: {
                uint8_t argCount = 0;
                if (!readU8(chunk, argCount, err)) return InterpretStatus::RuntimeError;
                std::vector<Value> args;
                args.reserve(argCount);
                for (std::size_t i = 0; i < argCount; ++i) {
                    Value arg;
                    if (!pop(arg, err)) return InterpretStatus::RuntimeError;
                    args.push_back(std::move(arg));
                }
                std::reverse(args.begin(), args.end());

                Value callee;
                if (!pop(callee, err)) return InterpretStatus::RuntimeError;
                if (!std::holds_alternative<std::shared_ptr<Function>>(callee)) {
                    return runtimeError(err, "Can only call functions.");
                }

                const auto function = std::get<std::shared_ptr<Function>>(callee);
                if (!function) {
                    return runtimeError(err, "Can only call functions.");
                }
                if (args.size() != function->params.size()) {
                    return runtimeError(
                        err,
                        "Expected " + std::to_string(function->params.size()) +
                            " arguments but got " + std::to_string(args.size()) + ".");
                }

                Value result = nullptr;
                const InterpretStatus status = interpretFunction(*function, args, out, err, result);
                if (status != InterpretStatus::Ok) {
                    return status;
                }
                push(std::move(result));
                break;
            }
            case OpCode::Return: {
                if (!stack_.empty()) {
                    returnValue_ = std::move(stack_.back());
                    stack_.pop_back();
                } else {
                    returnValue_ = nullptr;
                }
                hasReturnValue_ = true;
                if (!suppressResultOutput_) {
                    out << stringify(returnValue_) << '\n';
                }
                return InterpretStatus::Ok;
            }
            default:
                return runtimeError(err, "Unknown bytecode opcode.");
        }
    }

    if (!suppressResultOutput_) {
        if (hasReturnValue_) {
            out << stringify(returnValue_) << '\n';
        } else if (!stack_.empty()) {
            const Value value = std::move(stack_.back());
            stack_.pop_back();
            out << stringify(value) << '\n';
        }
    }

    return InterpretStatus::Ok;
}

InterpretStatus VirtualMachine::interpretFunction(const Function& function,
                                                  const std::vector<Value>& args,
                                                  std::ostream& out,
                                                  std::ostream& err,
                                                  Value& resultOut) {
    VirtualMachine callee;
    callee.globals_ = globals_;
    callee.locals_.resize(function.params.size());
    for (std::size_t i = 0; i < args.size() && i < function.params.size(); ++i) {
        callee.locals_[i] = args[i];
    }
    callee.suppressResultOutput_ = true;

    const Chunk functionChunk(function.code, function.constants);
    const auto status = callee.interpret(functionChunk, out, err);
    if (status != InterpretStatus::Ok) {
        return status;
    }
    resultOut = std::move(callee.returnValue_);
    return InterpretStatus::Ok;
}

void VirtualMachine::push(const Value& value) {
    stack_.push_back(value);
}

bool VirtualMachine::isTruthy(const Value& value) {
    if (std::holds_alternative<std::nullptr_t>(value)) {
        return false;
    }
    if (std::holds_alternative<bool>(value)) {
        return std::get<bool>(value);
    }
    return true;
}

std::string VirtualMachine::stringify(const Value& value) {
    if (std::holds_alternative<std::nullptr_t>(value)) {
        return "nil";
    }
    if (std::holds_alternative<bool>(value)) {
        return std::get<bool>(value) ? "true" : "false";
    }
    if (std::holds_alternative<double>(value)) {
        std::ostringstream out;
        out << std::setprecision(15) << std::get<double>(value);
        std::string text = out.str();

        // Keep parity with Interpreter::stringify: trim trailing zeroes and a
        // trailing decimal point only from the mantissa, never from an exponent
        // (for example, "1.2e+20" must not be trimmed into "1.2e+2").
        const std::size_t expPos = text.find_first_of("eE");
        std::string mantissa = (expPos == std::string::npos) ? text : text.substr(0, expPos);
        const std::string exponent = (expPos == std::string::npos) ? "" : text.substr(expPos);
        if (mantissa.find('.') != std::string::npos) {
            while (!mantissa.empty() && mantissa.back() == '0') mantissa.pop_back();
            if (!mantissa.empty() && mantissa.back() == '.') mantissa.pop_back();
        }
        return mantissa + exponent;
    }
    if (std::holds_alternative<std::string>(value)) {
        return std::get<std::string>(value);
    }
    if (std::holds_alternative<std::shared_ptr<Function>>(value)) {
        const auto function = std::get<std::shared_ptr<Function>>(value);
        return function ? "<fn " + function->name + ">" : "<fn>";
    }
    return "<unknown>";
}

bool VirtualMachine::isEqual(const Value& lhs, const Value& rhs) {
    if (lhs.index() != rhs.index()) {
        return false;
    }
    if (std::holds_alternative<std::nullptr_t>(lhs)) {
        return true;
    }
    if (std::holds_alternative<bool>(lhs)) {
        return std::get<bool>(lhs) == std::get<bool>(rhs);
    }
    if (std::holds_alternative<double>(lhs)) {
        return std::get<double>(lhs) == std::get<double>(rhs);
    }
    if (std::holds_alternative<std::string>(lhs)) {
        return std::get<std::string>(lhs) == std::get<std::string>(rhs);
    }
    if (std::holds_alternative<std::shared_ptr<Function>>(lhs)) {
        return std::get<std::shared_ptr<Function>>(lhs) ==
               std::get<std::shared_ptr<Function>>(rhs);
    }
    return false;
}

}  // namespace bytecode
