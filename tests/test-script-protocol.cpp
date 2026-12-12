// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <unity.h>
#include "assert-enum.h"
#include "script-protocol.h"
#include "utils/result.hpp"

void setUp(void) {}

void tearDown(void) {}

void test_ScriptProtocol_buildsMessage(void) {
    const uint8_t payload[] = {0x80};
    uint8_t message[ScriptProtocol::MAX_MESSAGE_SIZE] = {};

    size_t size = ScriptProtocol::buildMessage(ScriptProtocol::DATA, payload,
        sizeof(payload), message);

    const uint8_t expected[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x01, 0x00,
        0xF7};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, message, sizeof(expected));
}

static utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus>
    read(const uint8_t* message, size_t size) {
    static uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE];
    return ScriptProtocol::readMessage(message, size, payload);
}

static void assertIgnored(const uint8_t* message, size_t size,
    ScriptProtocol::ReadStatus expected) {
    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> result =
        read(message, size);
    TEST_ASSERT_FALSE(result.value.has_value());
    ASSERT_EQUAL_ENUM(expected, result.status);
}

void test_ScriptProtocol_readsMessage(void) {
    const uint8_t message[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x01, 0x00,
        0xF7};
    uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE] = {};

    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> result =
        ScriptProtocol::readMessage(message, sizeof(message), payload);

    ASSERT_EQUAL_ENUM(ScriptProtocol::ReadStatus::Ok, result.status);
    TEST_ASSERT_TRUE(result.value.has_value());
    TEST_ASSERT_EQUAL_HEX8(ScriptProtocol::DATA, result.value->command);
    TEST_ASSERT_EQUAL_size_t(1, result.value->payloadSize);
    TEST_ASSERT_EQUAL_HEX8(0x80, payload[0]);
}

void test_ScriptProtocol_ignoresMessagesForOtherDevices(void) {
    const uint8_t otherManufacturer[] = {0xF0, 0x7E, 0x59, 0x4D, 0x01, 0x01,
        0xF7};
    const uint8_t otherDevice[] = {0xF0, 0x7D, 0x00, 0x00, 0x01, 0x01, 0xF7};
    const uint8_t withoutStart[] = {0x00, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0xF7};

    assertIgnored(otherManufacturer, sizeof(otherManufacturer),
        ScriptProtocol::ReadStatus::NotForThisDevice);
    assertIgnored(otherDevice, sizeof(otherDevice),
        ScriptProtocol::ReadStatus::NotForThisDevice);
    assertIgnored(withoutStart, sizeof(withoutStart),
        ScriptProtocol::ReadStatus::NotForThisDevice);
}

void test_ScriptProtocol_ignoresIncompleteMessages(void) {
    const uint8_t withoutCommand[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0xF7};
    const uint8_t withoutEnd[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00};
    const uint8_t shortHeader[] = {0xF0, 0x7D, 0xF7};

    assertIgnored(withoutCommand, sizeof(withoutCommand),
        ScriptProtocol::ReadStatus::Incomplete);
    assertIgnored(withoutEnd, sizeof(withoutEnd),
        ScriptProtocol::ReadStatus::Incomplete);
    assertIgnored(shortHeader, sizeof(shortHeader),
        ScriptProtocol::ReadStatus::Incomplete);
}

void test_ScriptProtocol_reportsOtherVersionsAsUnsupported(void) {
    const uint8_t message[] = {0xF0, 0x7D, 0x59, 0x4D, 0x02, 0x01, 0xF7};

    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> result =
        read(message, sizeof(message));

    ASSERT_EQUAL_ENUM(ScriptProtocol::ReadStatus::UnsupportedVersion,
        result.status);
    TEST_ASSERT_TRUE(result.value.has_value());
    TEST_ASSERT_EQUAL_HEX8(ScriptProtocol::BEGIN, result.value->command);
}

void test_ScriptProtocol_reportsInvalidPayloadsAsUnsupported(void) {
    const uint8_t message[] = {0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0xF7};

    utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus> result =
        read(message, sizeof(message));

    ASSERT_EQUAL_ENUM(ScriptProtocol::ReadStatus::InvalidPayload,
        result.status);
    TEST_ASSERT_TRUE(result.value.has_value());
    TEST_ASSERT_EQUAL_HEX8(ScriptProtocol::BEGIN, result.value->command);
}

void test_ScriptProtocol_writesAndReadsLittleEndianNumbers(void) {
    uint8_t bytes[4] = {};

    ScriptProtocol::writeUint32(0x12345678, bytes);

    const uint8_t expected[] = {0x78, 0x56, 0x34, 0x12};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, bytes, sizeof(expected));
    TEST_ASSERT_EQUAL_HEX32(0x12345678, ScriptProtocol::readUint32(bytes));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptProtocol_buildsMessage);
    RUN_TEST(test_ScriptProtocol_readsMessage);
    RUN_TEST(test_ScriptProtocol_ignoresMessagesForOtherDevices);
    RUN_TEST(test_ScriptProtocol_ignoresIncompleteMessages);
    RUN_TEST(test_ScriptProtocol_reportsOtherVersionsAsUnsupported);
    RUN_TEST(test_ScriptProtocol_reportsInvalidPayloadsAsUnsupported);
    RUN_TEST(test_ScriptProtocol_writesAndReadsLittleEndianNumbers);

    return UNITY_END();
}
