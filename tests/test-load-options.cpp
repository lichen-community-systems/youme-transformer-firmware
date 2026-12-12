// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <initializer_list> // initializer_list
#include <optional> // optional
#include <vector> // vector
#include <unity.h>
#include "load-options.h"

void setUp(void) {}

void tearDown(void) {}

static std::optional<Options> parse(
    std::initializer_list<const char*> arguments) {
    std::vector<const char*> argv{"load-youme-script"};
    argv.insert(argv.end(), arguments);
    return parseOptions((int) argv.size(), argv.data());
}

void test_parseOptions_readsThePortAndScriptPath(void) {
    std::optional<Options> options = parse({"--port", "Board 2", "script.js"});

    TEST_ASSERT_TRUE(options.has_value());
    TEST_ASSERT_EQUAL_STRING("Board 2", options->portName.c_str());
    TEST_ASSERT_TRUE(options->scriptPath.has_value());
    TEST_ASSERT_EQUAL_STRING("script.js", options->scriptPath->c_str());
    TEST_ASSERT_FALSE(options->clear);
}

void test_parseOptions_readsClearWithTheDefaultPort(void) {
    std::optional<Options> options = parse({"--clear"});

    TEST_ASSERT_TRUE(options.has_value());
    TEST_ASSERT_EQUAL_STRING("YouMe Transformer", options->portName.c_str());
    TEST_ASSERT_FALSE(options->scriptPath.has_value());
    TEST_ASSERT_TRUE(options->clear);
}

void test_parseOptions_rejectsInvalidArguments(void) {
    TEST_ASSERT_FALSE(parse({}).has_value());
    TEST_ASSERT_FALSE(parse({"--clear", "script.js"}).has_value());
    TEST_ASSERT_FALSE(parse({"a.js", "b.js"}).has_value());
    TEST_ASSERT_FALSE(parse({"--verbose"}).has_value());
    TEST_ASSERT_FALSE(parse({"script.js", "--port"}).has_value());
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_parseOptions_readsThePortAndScriptPath);
    RUN_TEST(test_parseOptions_readsClearWithTheDefaultPort);
    RUN_TEST(test_parseOptions_rejectsInvalidArguments);

    return UNITY_END();
}
