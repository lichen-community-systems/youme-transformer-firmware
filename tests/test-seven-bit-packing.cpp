// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <unity.h>
#include "assert-enum.h"
#include "seven-bit-packing.h"
#include "utils/result.hpp"

static void assertRejected(const uint8_t* packed, size_t size, uint8_t* data,
    size_t maxSize, SevenBitPacking::UnpackStatus expected) {
    utils::Result<size_t, SevenBitPacking::UnpackStatus> result =
        SevenBitPacking::unpack(packed, size, data, maxSize);
    TEST_ASSERT_FALSE(result.value.has_value());
    ASSERT_EQUAL_ENUM(expected, result.status);
}

void setUp(void) {}

void tearDown(void) {}

void test_SevenBitPacking_packsAFullGroup(void) {
    const uint8_t data[] = {0x80, 0x01, 0xFF, 0x7F, 0x00, 0x81, 0x40};
    uint8_t packed[8] = {};

    size_t size = SevenBitPacking::pack(data, sizeof(data), packed);

    const uint8_t expected[] = {0x25, 0x00, 0x01, 0x7F, 0x7F, 0x00, 0x01, 0x40};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, packed, sizeof(expected));
}

void test_SevenBitPacking_packsAShorterLastGroup(void) {
    const uint8_t data[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x88,
        0x09};
    uint8_t packed[11] = {};

    size_t size = SevenBitPacking::pack(data, sizeof(data), packed);

    const uint8_t expected[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x01, 0x08, 0x09};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, packed, sizeof(expected));
}

void test_SevenBitPacking_unpacksGroups(void) {
    const uint8_t packed[] = {0x25, 0x00, 0x01, 0x7F, 0x7F, 0x00, 0x01, 0x40,
        0x01, 0x08, 0x09};
    uint8_t data[9] = {};

    utils::Result<size_t, SevenBitPacking::UnpackStatus> size =
        SevenBitPacking::unpack(packed, sizeof(packed), data, sizeof(data));

    const uint8_t expected[] = {0x80, 0x01, 0xFF, 0x7F, 0x00, 0x81, 0x40, 0x88,
        0x09};
    ASSERT_EQUAL_ENUM(SevenBitPacking::UnpackStatus::Ok, size.status);
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), size.value.value_or(0));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, data, sizeof(expected));
}

void test_SevenBitPacking_unpack_rejectsBytesAboveSevenBits(void) {
    const uint8_t packed[] = {0x00, 0x01, 0x80};
    uint8_t data[2] = {};

    assertRejected(packed, sizeof(packed), data, sizeof(data),
        SevenBitPacking::UnpackStatus::EightBitByte);
}

void test_SevenBitPacking_unpack_rejectsAGroupWithoutBytes(void) {
    const uint8_t packed[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
        0x00};
    uint8_t data[8] = {};

    assertRejected(packed, sizeof(packed), data, sizeof(data),
        SevenBitPacking::UnpackStatus::GroupWithoutBytes);
}

void test_SevenBitPacking_unpack_rejectsDataLargerThanItsBuffer(void) {
    const uint8_t packed[] = {0x00, 0x01, 0x02, 0x03};
    uint8_t data[3] = {};

    assertRejected(packed, sizeof(packed), data, sizeof(data) - 1,
        SevenBitPacking::UnpackStatus::TooLarge);
}

void test_SevenBitPacking_packedSize_addsAByteForEachGroup(void) {
    TEST_ASSERT_EQUAL_size_t(0, SevenBitPacking::packedSize(0));
    TEST_ASSERT_EQUAL_size_t(2, SevenBitPacking::packedSize(1));
    TEST_ASSERT_EQUAL_size_t(8, SevenBitPacking::packedSize(7));
    TEST_ASSERT_EQUAL_size_t(10, SevenBitPacking::packedSize(8));
    TEST_ASSERT_EQUAL_size_t(293, SevenBitPacking::packedSize(256));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_SevenBitPacking_packsAFullGroup);
    RUN_TEST(test_SevenBitPacking_packsAShorterLastGroup);
    RUN_TEST(test_SevenBitPacking_unpacksGroups);
    RUN_TEST(test_SevenBitPacking_unpack_rejectsBytesAboveSevenBits);
    RUN_TEST(test_SevenBitPacking_unpack_rejectsAGroupWithoutBytes);
    RUN_TEST(test_SevenBitPacking_unpack_rejectsDataLargerThanItsBuffer);
    RUN_TEST(test_SevenBitPacking_packedSize_addsAByteForEachGroup);

    return UNITY_END();
}
