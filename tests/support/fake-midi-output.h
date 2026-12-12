// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint8_t, SIZE_MAX
#include <cstring> // size_t, memcpy
#include <unity.h>
#include "midi-output.h"
#include "utils/callback.hpp"

struct FakeMidiOutput {
    static constexpr size_t CAPACITY = 1024;

    uint8_t bytes[CAPACITY] = {};
    size_t size = 0;
    size_t space = SIZE_MAX;

    size_t write(const uint8_t* data, size_t dataSize) {
        size_t accepted = dataSize < space ? dataSize : space;
        TEST_ASSERT_LESS_OR_EQUAL_size_t(CAPACITY, size + accepted);

        memcpy(bytes + size, data, accepted);
        size += accepted;
        space -= accepted;
        return accepted;
    }

    MidiOutput output() {
        return MidiOutput{utils::bind<&FakeMidiOutput::write>(this)};
    }
};

inline void assertOutput(const FakeMidiOutput& fake, const uint8_t* expected,
    size_t size) {
    TEST_ASSERT_EQUAL_size_t(size, fake.size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, fake.bytes, size);
}

#define ASSERT_OUTPUT(fake, ...) do { \
    const uint8_t expected[] = {__VA_ARGS__}; \
    assertOutput((fake), expected, sizeof(expected)); \
} while (0)
