#include <gtest/gtest.h>

#include <vector>
#include "ErrorReporter.hpp"
#include "Scanner.hpp"

/**
 * @file scanner_test.cpp
 * @brief Unit tests for lexer scanner behavior and safety invariants.
 */

TEST(ScannerTest, RecognizesKeywordsAndDecimalNumbers) {
    lexer::Scanner scanner("while (a < 10) print a + 1.5;");
    std::vector<lexer::Token> tokens = scanner.scanTokens();

    std::vector<lexer::TokenType> types;
    types.reserve(tokens.size());
    for (const auto& token : tokens) {
        types.push_back(token.getType());
    }

    std::vector<lexer::TokenType> expected = {
        lexer::TokenType::WHILE,
        lexer::TokenType::LEFT_PARENTH,
        lexer::TokenType::IDENTIFIER,
        lexer::TokenType::LESS,
        lexer::TokenType::NUMBER,
        lexer::TokenType::RIGHT_PARENTH,
        lexer::TokenType::PRINT,
        lexer::TokenType::IDENTIFIER,
        lexer::TokenType::PLUS,
        lexer::TokenType::NUMBER,
        lexer::TokenType::SEMICOLON,
        lexer::TokenType::END_OF_FILE,
    };

    ASSERT_EQ(types, expected);
    EXPECT_EQ(tokens[9].getLiteral(), "1.5");
}

TEST(ScannerTest, NonAsciiByteDoesNotCrashAndReportsError) {
    lexer::ErrorReporter::reset();

    std::string source;
    source.push_back(static_cast<char>(0xFF));
    lexer::Scanner scanner(source);
    std::vector<lexer::Token> tokens = scanner.scanTokens();

    EXPECT_TRUE(lexer::ErrorReporter::hadError());
    ASSERT_FALSE(tokens.empty());
    EXPECT_EQ(tokens.back().getType(), lexer::TokenType::END_OF_FILE);
}

TEST(ScannerTest, HandlesCommentsSlashAndTwoCharOperators) {
    lexer::ErrorReporter::reset();
    lexer::Scanner scanner("1 / 2 // comment\n!= == <= >=");
    std::vector<lexer::Token> tokens = scanner.scanTokens();

    ASSERT_FALSE(lexer::ErrorReporter::hadError());
    std::vector<lexer::TokenType> expected = {
        lexer::TokenType::NUMBER,
        lexer::TokenType::SLASH,
        lexer::TokenType::NUMBER,
        lexer::TokenType::BANG_EQUAL,
        lexer::TokenType::EQUAL_EQUAL,
        lexer::TokenType::LESS_EQUAL,
        lexer::TokenType::GREATER_EQUAL,
        lexer::TokenType::END_OF_FILE,
    };

    ASSERT_EQ(tokens.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(tokens[i].getType(), expected[i]);
    }
}

TEST(ScannerTest, HandlesMultilineAndUnterminatedStrings) {
    lexer::ErrorReporter::reset();
    lexer::Scanner valid("\"hello\nworld\"");
    auto tokens = valid.scanTokens();
    ASSERT_FALSE(lexer::ErrorReporter::hadError());
    ASSERT_EQ(tokens.size(), 2u);
    EXPECT_EQ(tokens[0].getType(), lexer::TokenType::STRING);
    EXPECT_EQ(tokens[0].getLiteral(), "hello\nworld");

    lexer::ErrorReporter::reset();
    lexer::Scanner unterminated("\"oops");
    auto badTokens = unterminated.scanTokens();
    EXPECT_TRUE(lexer::ErrorReporter::hadError());
    ASSERT_EQ(badTokens.size(), 1u);
    EXPECT_EQ(badTokens[0].getType(), lexer::TokenType::END_OF_FILE);
}
