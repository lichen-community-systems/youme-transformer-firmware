// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include <cstring> // memcpy, memset, strlen
#include <string_view> // string_view
#include <unity.h>
#include "midi-stream.h"
#include "script-console.h"
#include "script-loader.h"
#include "script-partition-writer.h"
#include "script-protocol.h"
#include "script-startup.h"
#include "script-storage-fixture.h"
#include "tread.hpp"
#include "utils/callback.hpp"
#include "utils/result.hpp"

#define RECEIVE(...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    lastReplySize = 0; \
    loader.receiveSysex(bytes, sizeof(bytes)); \
} while (0)

#define ASSERT_REPLY_BYTES(...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), lastReplySize); \
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, lastReply, sizeof(expected)); \
} while (0)

constexpr char BUILT_IN_SOURCE[] = "var builtIn;";

ScriptStartup startup;
ScriptLoader loader;
bool isWriteFailing;
uint8_t lastReply[ScriptProtocol::MAX_MESSAGE_SIZE];
size_t lastReplySize;

static Tread::Status writeStorage(const uint8_t* data, size_t size) {
    if (isWriteFailing) {
        return Tread::Status::WriteError;
    }

    return storage.write(data, size);
}

static void recordReply(const uint8_t* bytes, size_t size) {
    memcpy(lastReply, bytes, size);
    lastReplySize = size;
}

static void send(uint8_t command, const uint8_t* payload, size_t size) {
    uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE];
    size_t messageSize = ScriptProtocol::buildMessage(command, payload, size,
        message);
    lastReplySize = 0;
    loader.receive(message, messageSize);
}

static void sendNumber(uint8_t command, uint32_t value) {
    uint8_t payload[4];
    ScriptProtocol::writeUint32(value, payload);
    send(command, payload, sizeof(payload));
}

static uint32_t checksumOf(const char* source) {
    return Tread::calculateCRC32((const uint8_t*) source, strlen(source));
}

static void assertReply(uint8_t command, uint8_t status) {
    uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE];
    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> reply =
        ScriptProtocol::readMessage(lastReply, lastReplySize, payload);
    TEST_ASSERT_TRUE_MESSAGE(reply.status == ScriptProtocol::ReadStatus::Ok,
        "No reply");
    TEST_ASSERT_EQUAL_HEX8(command, reply.value->command);
    TEST_ASSERT_EQUAL_size_t(1, reply.value->payloadSize);
    TEST_ASSERT_EQUAL_HEX8(status, payload[0]);
}

static size_t buildBegin(uint32_t length, uint8_t* message) {
    uint8_t payload[4];
    ScriptProtocol::writeUint32(length, payload);
    return ScriptProtocol::buildMessage(ScriptProtocol::BEGIN, payload,
        sizeof(payload), message);
}

static void receiveInChunks(const uint8_t* message, size_t size,
    size_t chunkSize) {
    for (size_t start = 0; start < size; start += chunkSize) {
        size_t length = size - start < chunkSize ? size - start : chunkSize;
        loader.receiveSysex(message + start, length);
    }
}

static void sendScript(const char* source) {
    size_t length = strlen(source);
    sendNumber(ScriptProtocol::BEGIN, (uint32_t) length);
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
    for (size_t start = 0; start < length;
        start += ScriptProtocol::MAX_PAYLOAD_SIZE) {
        size_t size = length - start < ScriptProtocol::MAX_PAYLOAD_SIZE ?
            length - start : ScriptProtocol::MAX_PAYLOAD_SIZE;
        send(ScriptProtocol::DATA, (const uint8_t*) source + start, size);
        assertReply(ScriptProtocol::DATA, ScriptProtocol::SUCCESS);
    }
    sendNumber(ScriptProtocol::END, checksumOf(source));
}

static void assertStoredSource(const char* expected) {
    utils::Result<std::string_view, Tread::Status> source =
        storedScript.readSource();
    TEST_ASSERT_TRUE_MESSAGE(source.value.has_value(), "No stored script");
    TEST_ASSERT_EQUAL_STRING(expected, source.value->data());
}

static void initLoader(void) {
    loader.init(storedScript, ScriptPartitionWriter{utils::bind<writeStorage>()},
        fakeRunner.runner(), startup, MidiStream{utils::bind<recordReply>()});
}

void setUp(void) {
    initScriptStorage();
    isWriteFailing = false;
    lastReplySize = 0;
    startup.init(storedScript, fakeRunner.runner(),
        ScriptConsole{},
        std::string_view(BUILT_IN_SOURCE, sizeof(BUILT_IN_SOURCE) - 1),
        "built-in.js");
    initLoader();
}

void tearDown(void) {}

void test_ScriptLoader_storesAndRunsScript(void) {
    RECEIVE(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x06, 0x00, 0x00, 0x00,
        0xF7);
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
    RECEIVE(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x76, 0x61, 0x72, 0x20,
        0x61, 0x3B, 0xF7);
    assertReply(ScriptProtocol::DATA, ScriptProtocol::SUCCESS);

    RECEIVE(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x0B, 0x37, 0x0C, 0x7D, 0x7C,
        0xF7);

    ASSERT_REPLY_BYTES(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0xF7);
    TEST_ASSERT_EQUAL_STRING("stored.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("var a;", fakeRunner.lastSource);
    assertStoredSource("var a;");
}

void test_ScriptLoader_receivesSourceInSeveralDataRequests(void) {
    const char* source = "var a = 1; var b = 2;";
    sendNumber(ScriptProtocol::BEGIN, (uint32_t) strlen(source));
    send(ScriptProtocol::DATA, (const uint8_t*) source, 10);
    send(ScriptProtocol::DATA, (const uint8_t*) source + 10,
        strlen(source) - 10);

    sendNumber(ScriptProtocol::END, checksumOf(source));

    assertReply(ScriptProtocol::END, ScriptProtocol::SUCCESS);
    assertStoredSource(source);
}

void test_ScriptLoader_runsAScriptShorterThanThePreviousOne(void) {
    sendScript("var longer;");

    sendScript("var a;");

    assertReply(ScriptProtocol::END, ScriptProtocol::SUCCESS);
    TEST_ASSERT_EQUAL_STRING("var a;", fakeRunner.lastSource);
}

void test_ScriptLoader_repliesTooLargeToScriptLongerThanARecord(void) {
    sendNumber(ScriptProtocol::BEGIN, ScriptLoader::MAX_SOURCE_SIZE + 1);
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::TOO_LARGE);

    sendNumber(ScriptProtocol::BEGIN, ScriptLoader::MAX_SOURCE_SIZE);

    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
    TEST_ASSERT_EQUAL_size_t(32747, ScriptLoader::MAX_SOURCE_SIZE);
}

void test_ScriptLoader_repliesChecksumMismatchAndKeepsStoredScript(void) {
    sendScript("var old;");
    fakeRunner.clear();
    const char* source = "var new;";
    sendNumber(ScriptProtocol::BEGIN, (uint32_t) strlen(source));
    send(ScriptProtocol::DATA, (const uint8_t*) source, strlen(source));

    sendNumber(ScriptProtocol::END, checksumOf(source) + 1);

    assertReply(ScriptProtocol::END, ScriptProtocol::CHECKSUM_MISMATCH);
    TEST_ASSERT_EQUAL_STRING("", fakeRunner.names);
    assertStoredSource("var old;");
}

void test_ScriptLoader_repliesLoadFailedAndRunsStoredScriptAgain(void) {
    sendScript("var old;");
    fakeRunner.clear();

    sendScript("throw 1;");

    assertReply(ScriptProtocol::END, ScriptProtocol::LOAD_FAILED);
    TEST_ASSERT_EQUAL_STRING("stored.js; stored.js", fakeRunner.names);
    TEST_ASSERT_EQUAL_STRING("var old;", fakeRunner.lastSource);
    assertStoredSource("var old;");
}

void test_ScriptLoader_repliesWriteFailedWhenTheScriptCannotBeStored(void) {
    isWriteFailing = true;

    sendScript("var a = 1;");

    assertReply(ScriptProtocol::END, ScriptProtocol::WRITE_FAILED);
    TEST_ASSERT_EQUAL_STRING("stored.js", fakeRunner.names);
    TEST_ASSERT_FALSE(storedScript.readSource().value.has_value());
}

void test_ScriptLoader_storesEmptyScriptAndRunsBuiltInScript(void) {
    sendScript("var old;");
    fakeRunner.clear();

    RECEIVE(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xF7);
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);

    RECEIVE(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00,
        0xF7);

    ASSERT_REPLY_BYTES(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0xF7);
    TEST_ASSERT_EQUAL_STRING("built-in.js", fakeRunner.names);
    TEST_ASSERT_FALSE(storedScript.readSource().value.has_value());
}

void test_ScriptLoader_repliesOutOfOrderToDataAndEndWithoutBegin(void) {
    send(ScriptProtocol::DATA, (const uint8_t*) "var a;", 6);
    assertReply(ScriptProtocol::DATA, ScriptProtocol::OUT_OF_ORDER);

    sendNumber(ScriptProtocol::END, checksumOf(""));

    assertReply(ScriptProtocol::END, ScriptProtocol::OUT_OF_ORDER);
    TEST_ASSERT_EQUAL_STRING("", fakeRunner.names);
}

void test_ScriptLoader_repliesOutOfOrderToDataBeyondTheLength(void) {
    sendNumber(ScriptProtocol::BEGIN, 4);

    send(ScriptProtocol::DATA, (const uint8_t*) "var a;", 6);

    assertReply(ScriptProtocol::DATA, ScriptProtocol::OUT_OF_ORDER);
}

void test_ScriptLoader_repliesOutOfOrderToEndBeforeAllTheData(void) {
    sendNumber(ScriptProtocol::BEGIN, 6);
    send(ScriptProtocol::DATA, (const uint8_t*) "var", 3);

    sendNumber(ScriptProtocol::END, checksumOf("var"));

    assertReply(ScriptProtocol::END, ScriptProtocol::OUT_OF_ORDER);
    TEST_ASSERT_EQUAL_STRING("", fakeRunner.names);
}

void test_ScriptLoader_repliesUnsupportedToUnsupportedRequests(void) {
    send(0x09, nullptr, 0);
    assertReply(0x09, ScriptProtocol::UNSUPPORTED);

    const uint8_t otherVersion[] = {0xF0, 0x7D, 0x59, 0x4D, 0x02, 0x01, 0xF7};
    lastReplySize = 0;
    loader.receive(otherVersion, sizeof(otherVersion));
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::UNSUPPORTED);

    const uint8_t shortLength[] = {0x00, 0x01};
    send(ScriptProtocol::BEGIN, shortLength, sizeof(shortLength));
    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::UNSUPPORTED);
    send(ScriptProtocol::END, shortLength, sizeof(shortLength));

    assertReply(ScriptProtocol::END, ScriptProtocol::UNSUPPORTED);
}

void test_ScriptLoader_ignoresMessagesForOtherDevices(void) {
    const uint8_t otherDevice[] = {0xF0, 0x7D, 0x00, 0x00, 0x01, 0x01, 0x00,
        0x06, 0x00, 0x00, 0x00, 0xF7};
    lastReplySize = 0;

    loader.receive(otherDevice, sizeof(otherDevice));

    TEST_ASSERT_EQUAL_size_t(0, lastReplySize);
}

void test_ScriptLoader_assemblesRequestsFromSysexChunks(void) {
    uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE];
    size_t size = buildBegin(10, message);

    receiveInChunks(message, size, 4);

    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
}

void test_ScriptLoader_ignoresAnInterruptedRequest(void) {
    uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE];
    size_t size = buildBegin(10, message);
    loader.receiveSysex(message, 5);
    TEST_ASSERT_EQUAL_size_t(0, lastReplySize);

    loader.receiveSysex(message, size);

    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
}

void test_ScriptLoader_ignoresSysexTooLongForARequest(void) {
    uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE];
    size_t size = buildBegin(10, message);
    static uint8_t tooLong[ScriptProtocol::MAX_MESSAGE_SIZE + 2];
    memcpy(tooLong, message, size - 1);
    memset(tooLong + size - 1, 0x00, sizeof(tooLong) - size);
    tooLong[sizeof(tooLong) - 1] = 0xF7;

    receiveInChunks(tooLong, sizeof(tooLong), 32);
    TEST_ASSERT_EQUAL_size_t(0, lastReplySize);
    receiveInChunks(message, size, 32);

    assertReply(ScriptProtocol::BEGIN, ScriptProtocol::SUCCESS);
}

void test_ScriptLoader_storesAndRunsTheLargestScript(void) {
    static char source[ScriptLoader::MAX_SOURCE_SIZE + 1];
    for (size_t i = 0; i < ScriptLoader::MAX_SOURCE_SIZE; i++) {
        source[i] = (char) ('a' + i % 26);
    }

    sendScript(source);

    assertReply(ScriptProtocol::END, ScriptProtocol::SUCCESS);
    TEST_ASSERT_EQUAL_STRING(source, fakeRunner.lastSource);
    assertStoredSource(source);
}

void test_ScriptLoader_repliesWriteFailedWhenTheEmptyScriptCannotBeStored(void) {
    sendScript("var old;");
    fakeRunner.clear();
    isWriteFailing = true;

    sendScript("");

    assertReply(ScriptProtocol::END, ScriptProtocol::WRITE_FAILED);
    TEST_ASSERT_EQUAL_STRING("", fakeRunner.names);
    assertStoredSource("var old;");
}

void test_ScriptLoader_repliesOutOfOrderToASecondEnd(void) {
    sendScript("var a;");
    fakeRunner.clear();

    sendNumber(ScriptProtocol::END, checksumOf("var a;"));

    assertReply(ScriptProtocol::END, ScriptProtocol::OUT_OF_ORDER);
    TEST_ASSERT_EQUAL_STRING("", fakeRunner.names);
}

void test_ScriptLoader_cancelsAStoreInProgressWhenBeginIsTooLarge(void) {
    sendNumber(ScriptProtocol::BEGIN, 6);
    sendNumber(ScriptProtocol::BEGIN, ScriptLoader::MAX_SOURCE_SIZE + 1);

    send(ScriptProtocol::DATA, (const uint8_t*) "var a;", 6);

    assertReply(ScriptProtocol::DATA, ScriptProtocol::OUT_OF_ORDER);
}

void test_ScriptLoader_init_cancelsAStoreInProgress(void) {
    sendNumber(ScriptProtocol::BEGIN, 6);

    initLoader();
    send(ScriptProtocol::DATA, (const uint8_t*) "var a;", 6);

    assertReply(ScriptProtocol::DATA, ScriptProtocol::OUT_OF_ORDER);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptLoader_storesAndRunsScript);
    RUN_TEST(test_ScriptLoader_receivesSourceInSeveralDataRequests);
    RUN_TEST(test_ScriptLoader_runsAScriptShorterThanThePreviousOne);
    RUN_TEST(test_ScriptLoader_repliesTooLargeToScriptLongerThanARecord);
    RUN_TEST(test_ScriptLoader_repliesChecksumMismatchAndKeepsStoredScript);
    RUN_TEST(test_ScriptLoader_repliesLoadFailedAndRunsStoredScriptAgain);
    RUN_TEST(test_ScriptLoader_repliesWriteFailedWhenTheScriptCannotBeStored);
    RUN_TEST(test_ScriptLoader_storesEmptyScriptAndRunsBuiltInScript);
    RUN_TEST(test_ScriptLoader_repliesOutOfOrderToDataAndEndWithoutBegin);
    RUN_TEST(test_ScriptLoader_repliesOutOfOrderToDataBeyondTheLength);
    RUN_TEST(test_ScriptLoader_repliesOutOfOrderToEndBeforeAllTheData);
    RUN_TEST(test_ScriptLoader_repliesUnsupportedToUnsupportedRequests);
    RUN_TEST(test_ScriptLoader_ignoresMessagesForOtherDevices);
    RUN_TEST(test_ScriptLoader_assemblesRequestsFromSysexChunks);
    RUN_TEST(test_ScriptLoader_ignoresAnInterruptedRequest);
    RUN_TEST(test_ScriptLoader_ignoresSysexTooLongForARequest);
    RUN_TEST(test_ScriptLoader_storesAndRunsTheLargestScript);
    RUN_TEST(test_ScriptLoader_repliesWriteFailedWhenTheEmptyScriptCannotBeStored);
    RUN_TEST(test_ScriptLoader_repliesOutOfOrderToASecondEnd);
    RUN_TEST(test_ScriptLoader_cancelsAStoreInProgressWhenBeginIsTooLarge);
    RUN_TEST(test_ScriptLoader_init_cancelsAStoreInProgress);

    return UNITY_END();
}
