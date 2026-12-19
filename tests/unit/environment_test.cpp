#include <gtest/gtest.h>

#include <memory>
#include "Environment.hpp"
#include "Token.hpp"
#include "TokenType.hpp"

/**
 * @file environment_test.cpp
 * @brief Unit tests for runtime lexical environment distance operations.
 */

TEST(EnvironmentTest, AssignAtAndGetAtAcrossNestedScopes) {
    auto global = std::make_shared<interpreter::Environment>();
    global->define("a", 1.0);

    auto mid = std::make_shared<interpreter::Environment>(global);
    auto local = std::make_shared<interpreter::Environment>(mid);

    lexer::Token name(lexer::TokenType::IDENTIFIER, "a", "", 1);
    local->assignAt(2, name, 42.0);

    auto globalValue = global->get(name);
    ASSERT_TRUE(std::holds_alternative<double>(globalValue));
    EXPECT_EQ(std::get<double>(globalValue), 42.0);

    auto viaDistance = local->getAt(2, "a");
    ASSERT_TRUE(std::holds_alternative<double>(viaDistance));
    EXPECT_EQ(std::get<double>(viaDistance), 42.0);
}

TEST(EnvironmentTest, ThrowsOnUndefinedAndInvalidDistance) {
    auto root = std::make_shared<interpreter::Environment>();
    lexer::Token missing(lexer::TokenType::IDENTIFIER, "missing", "", 3);

    EXPECT_THROW(root->get(missing), interpreter::RuntimeError);
    EXPECT_THROW(root->assign(missing, 1.0), interpreter::RuntimeError);
    EXPECT_THROW(root->getAt(1, missing), interpreter::RuntimeError);
    EXPECT_THROW(root->assignAt(1, missing, 1.0), interpreter::RuntimeError);
}

TEST(EnvironmentTest, ClearReleasesBindingsAndParentLink) {
    auto parent = std::make_shared<interpreter::Environment>();
    parent->define("x", 10.0);
    auto child = std::make_shared<interpreter::Environment>(parent);
    child->define("y", 20.0);

    child->clear();

    lexer::Token x(lexer::TokenType::IDENTIFIER, "x", "", 1);
    lexer::Token y(lexer::TokenType::IDENTIFIER, "y", "", 1);
    EXPECT_THROW(child->get(x), interpreter::RuntimeError);
    EXPECT_THROW(child->get(y), interpreter::RuntimeError);
}
