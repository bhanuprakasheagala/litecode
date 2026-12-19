#include "Compiler.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace bytecode {

Compiler::Compiler() {
    scopes_.emplace_back();
}

void Compiler::reportError(const std::string& message) {
    if (!hadError_) {
        hadError_ = true;
        errorMessage_ = message;
    }
}

void Compiler::emitConstantOperand(Chunk& chunk, ConstantValue value) {
    if (!chunk.writeConstant(std::move(value))) {
        reportError("Too many constants in one chunk.");
    }
}

Chunk Compiler::compileExpression(const parser::Expr& expr) {
    hadError_ = false;
    errorMessage_.clear();

    Chunk chunk;
    emitExpression(chunk, expr);
    chunk.writeOp(OpCode::Return);
    return chunk;
}

Chunk Compiler::compileProgram(const std::vector<parser::StmtPtr>& statements) {
    hadError_ = false;
    errorMessage_.clear();

    Chunk chunk;
    for (const auto& statement : statements) {
        if (!statement) {
            continue;
        }
        emitStatement(chunk, *statement);
        if (hadError_) {
            break;
        }
    }
    return chunk;
}

void Compiler::beginScope() {
    scopeBaseSlots_.push_back(nextLocalSlot_);
    scopes_.emplace_back();
}

void Compiler::endScope() {
    if (scopes_.size() > 1) {
        scopes_.pop_back();
        if (!scopeBaseSlots_.empty()) {
            nextLocalSlot_ = scopeBaseSlots_.back();
            scopeBaseSlots_.pop_back();
        }
    }
}

bool Compiler::resolveLocal(const std::string& name, std::size_t& slot) const {
    for (std::size_t depth = scopes_.size(); depth > 1; --depth) {
        const auto& scope = scopes_[depth - 1];
        const auto it = scope.find(name);
        if (it != scope.end()) {
            slot = it->second;
            return true;
        }
    }
    return false;
}

bool Compiler::declareLocal(const std::string& name, std::size_t& slotOut) {
    auto& scope = scopes_.back();
    if (scope.count(name) != 0) {
        reportError("Already a variable with this name in this scope.");
        return false;
    }
    if (nextLocalSlot_ > 0xFFFFu) {
        reportError("Too many local variables in one scope.");
        return false;
    }
    const std::size_t slot = nextLocalSlot_++;
    scope[name] = slot;
    slotOut = slot;
    return true;
}

void Compiler::emitStatement(Chunk& chunk, const parser::Stmt& stmt) {
    if (hadError_) {
        return;
    }

    if (const auto* expression = dynamic_cast<const parser::ExpressionStmt*>(&stmt)) {
        emitExpression(chunk, *expression->expression);
        chunk.writeOp(OpCode::Pop);
        return;
    }

    if (const auto* print = dynamic_cast<const parser::PrintStmt*>(&stmt)) {
        emitExpression(chunk, *print->expression);
        chunk.writeOp(OpCode::Print);
        return;
    }

    if (const auto* var = dynamic_cast<const parser::VarStmt*>(&stmt)) {
        if (var->initializer) {
            emitExpression(chunk, *var->initializer);
        } else {
            chunk.writeOp(OpCode::Nil);
        }

        if (scopes_.size() == 1) {
            globals_.insert(var->name.getLexeme());
            chunk.writeOp(OpCode::DefineGlobal);
            emitConstantOperand(chunk, var->name.getLexeme());
        } else {
            std::size_t slot = 0;
            if (!declareLocal(var->name.getLexeme(), slot)) {
                return;
            }
            chunk.writeOp(OpCode::SetLocal);
            chunk.writeU16(static_cast<uint16_t>(slot));
        }
        chunk.writeOp(OpCode::Pop);
        return;
    }

    if (const auto* function = dynamic_cast<const parser::FunctionStmt*>(&stmt)) {
        if (scopes_.size() != 1) {
            reportError("Local functions are not supported in the bytecode VM.");
            return;
        }
        if (function->params.size() > 255) {
            reportError("Can't have more than 255 parameters.");
            return;
        }

        const auto savedScopes = std::move(scopes_);
        const auto savedBases = std::move(scopeBaseSlots_);
        const std::size_t savedNextSlot = nextLocalSlot_;

        scopes_.clear();
        scopes_.emplace_back();
        scopeBaseSlots_.clear();
        nextLocalSlot_ = 0;

        Chunk functionChunk;
        beginScope();
        for (const auto& param : function->params) {
            std::size_t slot = 0;
            if (!declareLocal(param.getLexeme(), slot)) {
                break;
            }
        }
        for (const auto& bodyStmt : function->body) {
            if (bodyStmt) {
                emitStatement(functionChunk, *bodyStmt);
            }
            if (hadError_) {
                break;
            }
        }
        if (!hadError_ && (functionChunk.code().empty() ||
                           functionChunk.code().back() != static_cast<uint8_t>(OpCode::Return))) {
            functionChunk.writeOp(OpCode::Nil);
            functionChunk.writeOp(OpCode::Return);
        }
        endScope();

        scopes_ = savedScopes;
        scopeBaseSlots_ = savedBases;
        nextLocalSlot_ = savedNextSlot;

        if (hadError_) {
            return;
        }

        auto fn = std::make_shared<Function>();
        fn->name = function->name.getLexeme();
        for (const auto& param : function->params) {
            fn->params.push_back(param.getLexeme());
        }
        fn->code = functionChunk.code();
        fn->constants = functionChunk.constants();

        globals_.insert(function->name.getLexeme());
        chunk.writeOp(OpCode::Constant);
        emitConstantOperand(chunk, fn);
        chunk.writeOp(OpCode::DefineGlobal);
        emitConstantOperand(chunk, function->name.getLexeme());
        chunk.writeOp(OpCode::Pop);
        return;
    }

    if (const auto* returnStmt = dynamic_cast<const parser::ReturnStmt*>(&stmt)) {
        if (scopes_.size() == 1) {
            reportError("Can't return from top-level code.");
            return;
        }
        if (returnStmt->value) {
            emitExpression(chunk, *returnStmt->value);
        } else {
            chunk.writeOp(OpCode::Nil);
        }
        chunk.writeOp(OpCode::Return);
        return;
    }

    if (const auto* block = dynamic_cast<const parser::BlockStmt*>(&stmt)) {
        beginScope();
        for (const auto& statement : block->statements) {
            if (statement) {
                emitStatement(chunk, *statement);
            }
            if (hadError_) {
                break;
            }
        }
        endScope();
        return;
    }

    if (const auto* ifStmt = dynamic_cast<const parser::IfStmt*>(&stmt)) {
        emitExpression(chunk, *ifStmt->condition);
        chunk.writeOp(OpCode::JumpIfFalse);
        const std::size_t falseJumpIndex = chunk.code().size();
        chunk.writeU16(0);

        emitStatement(chunk, *ifStmt->thenBranch);
        if (ifStmt->elseBranch) {
            chunk.writeOp(OpCode::Jump);
            const std::size_t endJumpIndex = chunk.code().size();
            chunk.writeU16(0);

            patchJump(chunk, falseJumpIndex, chunk.code().size());
            emitStatement(chunk, *ifStmt->elseBranch);
            patchJump(chunk, endJumpIndex, chunk.code().size());
        } else {
            patchJump(chunk, falseJumpIndex, chunk.code().size());
        }
        return;
    }

    if (const auto* whileStmt = dynamic_cast<const parser::WhileStmt*>(&stmt)) {
        const std::size_t loopStart = chunk.code().size();
        if (loopStart > 0xFFFFu) {
            reportError("Jump target exceeds 16-bit bytecode limit.");
            return;
        }
        emitExpression(chunk, *whileStmt->condition);
        chunk.writeOp(OpCode::JumpIfFalse);
        const std::size_t exitJumpIndex = chunk.code().size();
        chunk.writeU16(0);

        emitStatement(chunk, *whileStmt->body);
        chunk.writeOp(OpCode::Jump);
        chunk.writeU16(static_cast<uint16_t>(loopStart));
        patchJump(chunk, exitJumpIndex, chunk.code().size());
        return;
    }

    if (dynamic_cast<const parser::ClassStmt*>(&stmt) != nullptr) {
        reportError("Classes are not yet supported in the bytecode VM.");
        return;
    }

    reportError("Unsupported statement in the bytecode VM.");
}

void Compiler::emitExpression(Chunk& chunk, const parser::Expr& expr) {
    if (hadError_) {
        return;
    }

    if (const auto* literal = dynamic_cast<const parser::Literal*>(&expr)) {
        if (std::holds_alternative<std::nullptr_t>(literal->value)) {
            chunk.writeOp(OpCode::Nil);
            return;
        }
        if (std::holds_alternative<bool>(literal->value)) {
            chunk.writeOp(std::get<bool>(literal->value) ? OpCode::True : OpCode::False);
            return;
        }
        if (std::holds_alternative<double>(literal->value)) {
            chunk.writeOp(OpCode::Constant);
            emitConstantOperand(chunk, std::get<double>(literal->value));
            return;
        }
        if (std::holds_alternative<std::string>(literal->value)) {
            chunk.writeOp(OpCode::Constant);
            emitConstantOperand(chunk, std::get<std::string>(literal->value));
            return;
        }
        return;
    }

    if (const auto* binary = dynamic_cast<const parser::Binary*>(&expr)) {
        emitExpression(chunk, *binary->left);
        emitExpression(chunk, *binary->right);

        switch (binary->op.getType()) {
            case lexer::TokenType::PLUS:
                chunk.writeOp(OpCode::Add);
                break;
            case lexer::TokenType::MINUS:
                chunk.writeOp(OpCode::Subtract);
                break;
            case lexer::TokenType::STAR:
                chunk.writeOp(OpCode::Multiply);
                break;
            case lexer::TokenType::SLASH:
                chunk.writeOp(OpCode::Divide);
                break;
            case lexer::TokenType::GREATER:
                chunk.writeOp(OpCode::Greater);
                break;
            case lexer::TokenType::GREATER_EQUAL:
                chunk.writeOp(OpCode::GreaterEqual);
                break;
            case lexer::TokenType::LESS:
                chunk.writeOp(OpCode::Less);
                break;
            case lexer::TokenType::LESS_EQUAL:
                chunk.writeOp(OpCode::LessEqual);
                break;
            case lexer::TokenType::EQUAL_EQUAL:
                chunk.writeOp(OpCode::Equal);
                break;
            case lexer::TokenType::BANG_EQUAL:
                chunk.writeOp(OpCode::NotEqual);
                break;
            default:
                reportError("Unsupported binary operator in the bytecode VM.");
                break;
        }
        return;
    }

    if (const auto* unary = dynamic_cast<const parser::Unary*>(&expr)) {
        emitExpression(chunk, *unary->right);
        if (unary->op.getType() == lexer::TokenType::MINUS) {
            chunk.writeOp(OpCode::Negate);
        } else if (unary->op.getType() == lexer::TokenType::BANG) {
            chunk.writeOp(OpCode::Not);
        } else {
            reportError("Unsupported unary operator in the bytecode VM.");
        }
        return;
    }

    if (const auto* call = dynamic_cast<const parser::Call*>(&expr)) {
        if (call->arguments.size() > 255) {
            reportError("Can't have more than 255 arguments.");
            return;
        }
        emitExpression(chunk, *call->callee);
        for (const auto& argument : call->arguments) {
            emitExpression(chunk, *argument);
        }
        chunk.writeOp(OpCode::Call);
        chunk.write(static_cast<uint8_t>(call->arguments.size()));
        return;
    }

    if (const auto* grouping = dynamic_cast<const parser::Grouping*>(&expr)) {
        emitExpression(chunk, *grouping->expression);
        return;
    }

    if (const auto* variable = dynamic_cast<const parser::Variable*>(&expr)) {
        std::size_t slot = 0;
        if (resolveLocal(variable->name.getLexeme(), slot)) {
            chunk.writeOp(OpCode::GetLocal);
            chunk.writeU16(static_cast<uint16_t>(slot));
        } else {
            chunk.writeOp(OpCode::GetGlobal);
            emitConstantOperand(chunk, variable->name.getLexeme());
        }
        return;
    }

    if (const auto* assign = dynamic_cast<const parser::Assign*>(&expr)) {
        emitExpression(chunk, *assign->value);
        std::size_t slot = 0;
        if (resolveLocal(assign->name.getLexeme(), slot)) {
            chunk.writeOp(OpCode::SetLocal);
            chunk.writeU16(static_cast<uint16_t>(slot));
        } else {
            chunk.writeOp(OpCode::SetGlobal);
            emitConstantOperand(chunk, assign->name.getLexeme());
        }
        return;
    }

    if (dynamic_cast<const parser::Logical*>(&expr) != nullptr) {
        reportError("Logical operators ('and'/'or') are not yet supported in the bytecode VM.");
        return;
    }
    if (dynamic_cast<const parser::Get*>(&expr) != nullptr ||
        dynamic_cast<const parser::Set*>(&expr) != nullptr ||
        dynamic_cast<const parser::This*>(&expr) != nullptr ||
        dynamic_cast<const parser::Super*>(&expr) != nullptr) {
        reportError("Classes, properties, 'this', and 'super' are not yet supported in the bytecode VM.");
        return;
    }

    reportError("Unsupported expression in the bytecode VM.");
}

void Compiler::patchJump(Chunk& chunk, std::size_t jumpIndex, std::size_t target) {
    if (target > 0xFFFFu) {
        reportError("Jump target exceeds 16-bit bytecode limit.");
        return;
    }
    if (jumpIndex + 1 >= chunk.code().size()) {
        reportError("Invalid jump patch offset.");
        return;
    }
    chunk.writeU16At(jumpIndex, static_cast<uint16_t>(target));
}

}  // namespace bytecode
