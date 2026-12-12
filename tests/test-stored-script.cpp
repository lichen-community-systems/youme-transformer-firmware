// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // memset
#include <string_view> // string_view
#include <unity.h>
#include "assert-enum.h"
#include "script-partition-reader.h"
#include "script-storage-fixture.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/callback.hpp"
#include "utils/result.hpp"

static Tread::Status failToRead(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    (void) data;
    (void) maxSize;
    (void) bytesRead;
    return Tread::Status::ReadError;
}

static void assertNoScript(Tread::Status expected) {
    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();
    TEST_ASSERT_FALSE(source.value.has_value());
    ASSERT_EQUAL_ENUM(expected, source.status);
}

void setUp(void) {
    initScriptStorage();
}

void tearDown(void) {}

void test_StoredScript_readsSourceOfStoredScript(void) {
    storeScript("var a = 1;");

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    ASSERT_EQUAL_ENUM(Tread::Status::Success, source.status);
    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_size_t(10, source.value->size());
    TEST_ASSERT_EQUAL_STRING("var a = 1;", source.value->data());
}

void test_StoredScript_findsNoScriptInErasedFlash(void) {
    assertNoScript(Tread::Status::NoData);
}

void test_StoredScript_findsNoScriptInRecordWithoutSource(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION};
    storeRecord(record, sizeof(record));

    assertNoScript(Tread::Status::Success);
}

void test_StoredScript_findsNoScriptInRecordOfAnotherVersion(void) {
    const uint8_t record[] = {StoredScript::FORMAT_VERSION + 1, 'a', ';'};
    storeRecord(record, sizeof(record));

    assertNoScript(Tread::Status::Success);
}

void test_StoredScript_endsSourceWithNul(void) {
    storeScript("var longer = 1;");
    TEST_ASSERT_TRUE(storedScript.readSource().value.has_value());
    storeScript("var a;");

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_STRING("var a;", source.value->data());
}

void test_StoredScript_readsSourceOfLargestRecord(void) {
    static char largest[StoredScript::MAX_RECORD_SIZE];
    memset(largest, ';', sizeof(largest) - 1);
    largest[sizeof(largest) - 1] = 0;
    storeScript(largest);

    utils::Result<std::string_view, Tread::Status> source = storedScript.readSource();

    TEST_ASSERT_TRUE(source.value.has_value());
    TEST_ASSERT_EQUAL_size_t(StoredScript::MAX_RECORD_SIZE - 1,
        source.value->size());
    TEST_ASSERT_EQUAL_STRING(largest, source.value->data());
}

void test_StoredScript_reportsAFailedRead(void) {
    storedScript.init(ScriptPartitionReader{utils::bind<failToRead>()});

    assertNoScript(Tread::Status::ReadError);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_StoredScript_readsSourceOfStoredScript);
    RUN_TEST(test_StoredScript_findsNoScriptInErasedFlash);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordWithoutSource);
    RUN_TEST(test_StoredScript_findsNoScriptInRecordOfAnotherVersion);
    RUN_TEST(test_StoredScript_endsSourceWithNul);
    RUN_TEST(test_StoredScript_readsSourceOfLargestRecord);
    RUN_TEST(test_StoredScript_reportsAFailedRead);

    return UNITY_END();
}
