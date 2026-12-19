#include <gtest/gtest.h>

#include <memory>
#include <sstream>
#include <string>
#include <variant>

#include "Compiler.hpp"
#include "ErrorReporter.hpp"
#include "Parser.hpp"
#include "Scanner.hpp"
#include "VM.hpp"

namespace {

struct VmRunResult {
    bool compileError = false;
    std::string compileErr;
    bytecode::InterpretStatus status = bytecode::InterpretStatus::Ok;
    std::string out;
    std::string err;
};

VmRunResult runVmSource(const std::string& source) {
    VmRunResult result;
    lexer::ErrorReporter::reset();
    lexer::Scanner scanner(source);
    auto tokens = scanner.scanTokens();
    if (lexer::ErrorReporter::hadError()) {
        result.compileError = true;
        result.compileErr = "lex error";
        return result;
    }

    parser::Parser parser(tokens);
    auto statements = parser.parse();
    if (parser.hadError()) {
        result.compileError = true;
        result.compileErr = "parse error";
        return result;
    }

    bytecode::Compiler compiler;
    bytecode::Chunk chunk = compiler.compileProgram(statements);
    if (compiler.hadError()) {
        result.compileError = true;
        result.compileErr = compiler.errorMessage();
        return result;
    }

    std::ostringstream out;
    std::ostringstream err;
    bytecode::VirtualMachine vm;
    result.status = vm.interpret(chunk, out, err);
    result.out = out.str();
    result.err = err.str();
    return result;
}

}  // namespace

TEST(BytecodeTest, CompilesSimpleLiteralAndBinaryExpression) {
    auto literal = std::make_unique<parser::Literal>(42.0);
    bytecode::Compiler compiler;
    bytecode::Chunk chunk = compiler.compileExpression(*literal);

    EXPECT_FALSE(compiler.hadError());
    EXPECT_FALSE(chunk.code().empty());
    EXPECT_EQ(chunk.constants().size(), 1u);
    EXPECT_TRUE(std::holds_alternative<double>(chunk.constants()[0]));
    EXPECT_DOUBLE_EQ(std::get<double>(chunk.constants()[0]), 42.0);

    auto left = std::make_unique<parser::Literal>(10.0);
    auto right = std::make_unique<parser::Literal>(5.0);
    lexer::Token op(lexer::TokenType::PLUS, "+", "", 1);
    auto binary = std::make_unique<parser::Binary>(std::move(left), std::move(op), std::move(right));

    bytecode::Chunk binaryChunk = compiler.compileExpression(*binary);
    EXPECT_FALSE(compiler.hadError());
    EXPECT_GT(binaryChunk.code().size(), 0u);
    EXPECT_GE(binaryChunk.constants().size(), 2u);
}

TEST(BytecodeTest, ExecutesCompiledArithmeticChunk) {
    bytecode::Compiler compiler;
    auto left = std::make_unique<parser::Literal>(12.0);
    auto right = std::make_unique<parser::Literal>(30.0);
    lexer::Token op(lexer::TokenType::PLUS, "+", "", 1);
    auto expr = std::make_unique<parser::Binary>(std::move(left), std::move(op), std::move(right));

    bytecode::Chunk chunk = compiler.compileExpression(*expr);
    std::ostringstream output;
    std::ostringstream err;
    bytecode::VirtualMachine vm;
    auto status = vm.interpret(chunk, output, err);

    EXPECT_EQ(status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(output.str(), "42\n");
    EXPECT_TRUE(err.str().empty());
}

TEST(BytecodeTest, StoresAndReadsGlobalsAcrossInterpretCalls) {
    bytecode::Compiler compiler;
    bytecode::VirtualMachine vm;

    lexer::Token name(lexer::TokenType::IDENTIFIER, "x", "", 1);
    std::vector<parser::StmtPtr> declProgram;
    declProgram.push_back(std::make_unique<parser::VarStmt>(name, std::make_unique<parser::Literal>(21.0)));
    auto declChunk = compiler.compileProgram(declProgram);

    std::ostringstream declOutput;
    std::ostringstream err;
    EXPECT_EQ(vm.interpret(declChunk, declOutput, err), bytecode::InterpretStatus::Ok);

    auto variable = std::make_unique<parser::Variable>(name);
    auto readChunk = compiler.compileExpression(*variable);

    std::ostringstream readOutput;
    EXPECT_EQ(vm.interpret(readChunk, readOutput, err), bytecode::InterpretStatus::Ok);
    EXPECT_EQ(readOutput.str(), "21\n");
}

TEST(BytecodeTest, UndefinedGlobalAssignmentFailsWithDiagnostic) {
    auto res = runVmSource("missing = 5;");
    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::RuntimeError);
    EXPECT_NE(res.err.find("Undefined variable 'missing'."), std::string::npos);
}

TEST(BytecodeTest, EarlyReturnStopsFunctionExecution) {
    auto res = runVmSource(
        "fun test(x) {"
        "  if (x > 0) {"
        "    return 1;"
        "  }"
        "  print \"should not run\";"
        "  return 2;"
        "}"
        "print test(5);");

    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "1\n");
}

TEST(BytecodeTest, NestedLocalScopesAndParamsDoNotCollide) {
    auto res = runVmSource(
        "fun compute(a) {"
        "  var b = 10;"
        "  {"
        "    var c = 100;"
        "    return a + b + c;"
        "  }"
        "}"
        "print compute(2);"
        "{"
        "  var x = 1;"
        "  {"
        "    var y = 2;"
        "    print x;"
        "    print y;"
        "  }"
        "  print x;"
        "}");

    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "112\n1\n2\n1\n");
}

TEST(BytecodeTest, SupportsNotEqualGreaterEqualAndLessEqual) {
    auto res = runVmSource(
        "print 1 != 2;"
        "print 2 != 2;"
        "print 2 >= 2;"
        "print 1 >= 2;"
        "print 2 <= 2;"
        "print 3 <= 2;"
        "var nan = 0 / 0;"
        "print nan >= 0;"
        "print nan <= 0;");

    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "true\nfalse\ntrue\nfalse\ntrue\nfalse\nfalse\nfalse\n");
}

TEST(BytecodeTest, FunctionMutatesSharedGlobals) {
    auto res = runVmSource(
        "var count = 0;"
        "fun inc() { count = count + 1; }"
        "inc();"
        "inc();"
        "print count;");

    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "2\n");
}

TEST(BytecodeTest, EnforcesArityAndPropagatesNestedRuntimeError) {
    auto arity = runVmSource("fun add(a, b) { return a + b; } print add(1);");
    EXPECT_FALSE(arity.compileError);
    EXPECT_EQ(arity.status, bytecode::InterpretStatus::RuntimeError);
    EXPECT_NE(arity.err.find("Expected 2 arguments but got 1."), std::string::npos);

    auto nested = runVmSource("fun boom() { return 1 + \"x\"; } print boom();");
    EXPECT_FALSE(nested.compileError);
    EXPECT_EQ(nested.status, bytecode::InterpretStatus::RuntimeError);
    EXPECT_NE(nested.err.find("Operands must be two numbers or two strings."), std::string::npos);
}

TEST(BytecodeTest, ReportsCompileErrorForUnsupportedFeatures) {
    EXPECT_TRUE(runVmSource("print true and false;").compileError);
    EXPECT_TRUE(runVmSource("class A {}").compileError);
    EXPECT_TRUE(runVmSource("return 1;").compileError);
    EXPECT_TRUE(runVmSource("{ fun local() {} }").compileError);
}

TEST(BytecodeTest, HandlesJumpsBeyond255Bytes) {
    std::string source = "var sum = 0; var i = 0; while (i < 2) {";
    for (int k = 0; k < 70; ++k) {
        source += "sum = sum + 1;";
    }
    source += "i = i + 1; } print sum;";

    auto res = runVmSource(source);
    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "140\n");
}

TEST(BytecodeTest, FunctionEqualityUsesIdentityAndFloatFormattingMatchesInterpreter) {
    auto res = runVmSource(
        "fun a() {}"
        "var b = a;"
        "print a == b;"
        "print 1.5;"
        "print 10.0;"
        "print 120000000000000000000;"
        "print 0.00000000012;");

    EXPECT_FALSE(res.compileError);
    EXPECT_EQ(res.status, bytecode::InterpretStatus::Ok);
    EXPECT_EQ(res.out, "true\n1.5\n10\n1.2e+20\n1.2e-10\n");
}
