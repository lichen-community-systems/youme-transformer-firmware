// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // strlen
#include <optional> // optional
#include <unity.h>
#include "assert-enum.h"
#include "script-protocol.h"
#include "script-upload.h"
#include "utils/result.hpp"

constexpr char SOURCE[] = "var a;";

ScriptUpload upload;
uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE];

static void startUpload(const char* source, size_t size) {
    upload.init(reinterpret_cast<const uint8_t*>(source), size);
}

static void assertNextRequest(const uint8_t* expected, size_t expectedSize) {
    size_t size = upload.nextRequest(message);
    TEST_ASSERT_EQUAL_size_t(expectedSize, size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, message, size);
}

static void skipRequest(void) {
    TEST_ASSERT_NOT_EQUAL(0, upload.nextRequest(message));
}

static void assertNextData(const char* expected, size_t expectedSize) {
    size_t size = upload.nextRequest(message);
    uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE];
    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> request =
        ScriptProtocol::readMessage(message, size, payload);
    ASSERT_EQUAL_ENUM(ScriptProtocol::ReadStatus::Ok, request.status);
    TEST_ASSERT_EQUAL_HEX8(ScriptProtocol::DATA, request.value->command);
    TEST_ASSERT_EQUAL_size_t(expectedSize, request.value->payloadSize);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, payload, expectedSize);
}

#define ASSERT_NEXT_REQUEST(...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertNextRequest(expected, sizeof(expected)); \
} while (0)

void setUp(void) {
    startUpload(SOURCE, strlen(SOURCE));
}

void tearDown(void) {}

void test_ScriptUpload_sendsTheLengthTheSourceAndItsChecksum(void) {
    ASSERT_NEXT_REQUEST(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x06, 0x00,
        0x00, 0x00, 0xF7);
    ASSERT_NEXT_REQUEST(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x76, 0x61,
        0x72, 0x20, 0x61, 0x3B, 0xF7);
    ASSERT_NEXT_REQUEST(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x0B, 0x37, 0x0C,
        0x7D, 0x7C, 0xF7);
    TEST_ASSERT_EQUAL_size_t(0, upload.nextRequest(message));
}

void test_ScriptUpload_sendsTheSourceInDataRequestsOfUpTo256Bytes(void) {
    static char source[300];
    for (size_t i = 0; i < sizeof(source); i++) {
        source[i] = (char) ('a' + i % 26);
    }
    startUpload(source, sizeof(source));
    skipRequest();

    assertNextData(source, 256);
    assertNextData(source + 256, sizeof(source) - 256);
}

void test_ScriptUpload_sendsNoDataForAnEmptySource(void) {
    startUpload("", 0);

    ASSERT_NEXT_REQUEST(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x00, 0x00,
        0x00, 0x00, 0xF7);
    ASSERT_NEXT_REQUEST(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0x00,
        0x00, 0x00, 0xF7);
    TEST_ASSERT_EQUAL_size_t(0, upload.nextRequest(message));
}

void test_ScriptUpload_readsTheStatusOfTheReplyToItsLastRequest(void) {
    skipRequest();
    const uint8_t reply[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x03,
        0xF7};

    std::optional<uint8_t> status = upload.statusOf(reply, sizeof(reply));

    TEST_ASSERT_TRUE(status.has_value());
    TEST_ASSERT_EQUAL_HEX8(ScriptProtocol::TOO_LARGE, *status);
}

void test_ScriptUpload_ignoresMessagesThatDoNotReplyToItsLastRequest(void) {
    skipRequest();
    const uint8_t replyToData[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00,
        0x00, 0xF7};
    const uint8_t forAnotherDevice[] = {0xF0, 0x7D, 0x00, 0x00, 0x01, 0x01,
        0x00, 0x03, 0xF7};
    const uint8_t withoutStatus[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01,
        0xF7};

    TEST_ASSERT_FALSE(upload.statusOf(replyToData, sizeof(replyToData)));
    TEST_ASSERT_FALSE(
        upload.statusOf(forAnotherDevice, sizeof(forAnotherDevice)));
    TEST_ASSERT_FALSE(upload.statusOf(withoutStatus, sizeof(withoutStatus)));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptUpload_sendsTheLengthTheSourceAndItsChecksum);
    RUN_TEST(test_ScriptUpload_sendsTheSourceInDataRequestsOfUpTo256Bytes);
    RUN_TEST(test_ScriptUpload_sendsNoDataForAnEmptySource);
    RUN_TEST(test_ScriptUpload_readsTheStatusOfTheReplyToItsLastRequest);
    RUN_TEST(test_ScriptUpload_ignoresMessagesThatDoNotReplyToItsLastRequest);

    return UNITY_END();
}
