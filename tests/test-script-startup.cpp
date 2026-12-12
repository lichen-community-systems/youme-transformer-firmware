// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdio> // snprintf
#include <cstdint> // uint8_t
#include <cstring> // memcpy
#include <string_view> // string_view
#include <unity.h>
#include "assert-enum.h"
#include "script-console.h"
#include "script-partition-reader.h"
#include "script-startup.h"
#include "script-storage-fixture.h"
#include "tread.hpp"
#include "utils/callback.hpp"

constexpr char BUILT_IN_SOURCE[] = "var builtIn;";

ScriptStartup startup;
char consoleText[512];
size_t consoleTextLength;

static void writeToConsole(const char* text, size_t size) {
    TEST_ASSERT_LESS_THAN_size_t(sizeof(consoleText),
        consoleTextLength + size);

    memcpy(consoleText + consoleTextLength, text, size);
    consoleTextLength += size;
    consoleText[consoleTextLength] = '\0';
}

static void damageNewestRecord(void) {
    size_t dataAddress = storage.recordAddress(storage.state.activeSector,
        storage.state.activePage) + ScriptStorage::headerSize;
    flash.buffer[dataAddress] ^= 0xFF;
    ASSERT_EQUAL_ENUM(Tread::Status::Success, storage.init(&scriptFlash));
}

static void assertUnreadableReported(Tread::Status storageStatus) {
    char expected[128];
    snprintf(expected, sizeof(expected), "Couldn't read the script partition "
        "(status %d). Using the built-in script instead.\r\n",
        (int) storageStatus);
    TEST_ASSERT_EQUAL_STRING(expected, consoleText);
}

void setUp(void) {
    initScriptStorage();
    consoleTextLength = 0;
    consoleText[0] = '\0';
    startup.init(storedScript, fakeRunner.runner(),
        ScriptConsole{utils::bind<writeToConsole>()},
        std::string_view(BUILT_IN_SOURCE, sizeof(BUILT_IN_SOURCE) - 1),
        "built-in.js");
}

void tearDown(void) {}

void test_ScriptStartup_runsStoredScript(void) {
    storeScript("var stored;");

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::RUNNING, status);
    TEST_ASSERT_EQUAL_STRING("stored.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("var stored;", fakeRunner.lastSource);
    TEST_ASSERT_EQUAL_STRING("", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenNoScriptIsStored(void) {
    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::ABSENT, status);
    TEST_ASSERT_EQUAL_STRING("built-in.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING(BUILT_IN_SOURCE, fakeRunner.lastSource);
    TEST_ASSERT_EQUAL_STRING("", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenStoredScriptFailsToLoad(void) {
    storeScript("throw 1;");

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::FAILED_TO_LOAD, status);
    TEST_ASSERT_EQUAL_STRING("stored.js; built-in.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("The stored script failed to load. Using the "
        "built-in script instead.\r\n", consoleText);
}

void test_ScriptStartup_runsBuiltInScriptWhenPartitionIsUnreadable(void) {
    storeScript("var stored;");

    StoredScriptStatus status = startup.run(Tread::Status::ReadError);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::UNREADABLE, status);
    TEST_ASSERT_EQUAL_STRING("built-in.js", fakeRunner.names);
    assertUnreadableReported(Tread::Status::ReadError);
}

void test_ScriptStartup_isFailure_isTrueOnlyForFailures(void) {
    TEST_ASSERT_FALSE(ScriptStartup::isFailure(StoredScriptStatus::RUNNING));
    TEST_ASSERT_FALSE(ScriptStartup::isFailure(StoredScriptStatus::ABSENT));
    TEST_ASSERT_TRUE(ScriptStartup::isFailure(StoredScriptStatus::UNREADABLE));
    TEST_ASSERT_TRUE(
        ScriptStartup::isFailure(StoredScriptStatus::FAILED_TO_LOAD));
    TEST_ASSERT_TRUE(ScriptStartup::isFailure(StoredScriptStatus::DAMAGED));
    TEST_ASSERT_FALSE(
        ScriptStartup::isFailure(StoredScriptStatus::RUNNING_OLDER));
}

static Tread::Status failToRead(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    (void) data;
    (void) maxSize;
    (void) bytesRead;
    return Tread::Status::ChecksumMismatch;
}

void test_ScriptStartup_runsBuiltInScriptWhenStoredScriptCannotBeRead(void) {
    storedScript.init(ScriptPartitionReader{utils::bind<failToRead>()});

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::UNREADABLE, status);
    TEST_ASSERT_EQUAL_STRING("built-in.js", fakeRunner.names);
    assertUnreadableReported(Tread::Status::ChecksumMismatch);
}

void test_ScriptStartup_runsBuiltInScriptWhenEveryStoredScriptIsDamaged(void) {
    storeScript("var stored;");
    damageNewestRecord();

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::DAMAGED, status);
    TEST_ASSERT_EQUAL_STRING("built-in.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("The stored script is damaged. Using the "
        "built-in script instead.\r\n", consoleText);
}

void test_ScriptStartup_runsAnOlderScriptWhenTheNewestIsDamaged(void) {
    storeScript("var older;");
    storeScript("var newer;");
    damageNewestRecord();

    StoredScriptStatus status = startup.run(Tread::Status::Success);

    ASSERT_EQUAL_ENUM(StoredScriptStatus::RUNNING_OLDER, status);
    TEST_ASSERT_EQUAL_STRING("stored.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("var older;", fakeRunner.lastSource);
    TEST_ASSERT_EQUAL_STRING("The newest stored script is damaged, so an "
        "older one is running.\r\n", consoleText);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptStartup_runsStoredScript);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenNoScriptIsStored);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenStoredScriptFailsToLoad);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenPartitionIsUnreadable);
    RUN_TEST(test_ScriptStartup_isFailure_isTrueOnlyForFailures);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenStoredScriptCannotBeRead);
    RUN_TEST(test_ScriptStartup_runsBuiltInScriptWhenEveryStoredScriptIsDamaged);
    RUN_TEST(test_ScriptStartup_runsAnOlderScriptWhenTheNewestIsDamaged);

    return UNITY_END();
}
