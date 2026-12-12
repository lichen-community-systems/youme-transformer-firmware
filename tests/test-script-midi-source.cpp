// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "script-midi-source.h"

#define WRITE(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    (source).write(bytes, sizeof(bytes)); \
} while (0)

FakeMidiOutput fakes[2];
MidiMerger outputs[2];
ScriptMidiSource<SYSEX_CHUNK_SIZE> sources[2];

void setUp(void) {
    for (size_t i = 0; i < 2; i++) {
        fakes[i] = FakeMidiOutput{};
        outputs[i] = MidiMerger{fakes[i].output()};
    }
    sources[0].init(1, &outputs[0]);
    sources[1].init(2, &outputs[1]);
}

void tearDown(void) {}

void test_ScriptMidiSource_writesMessagesToItsOutput(void) {
    WRITE(sources[0], 0x90, 0x3C, 0x40, 0x3E, 0x40, 0xF8);

    ASSERT_OUTPUT(fakes[0], 0x90, 0x3C, 0x40, 0x90, 0x3E, 0x40, 0xF8);
}

void test_ScriptMidiSource_writesSysexToItsOutput(void) {
    WRITE(sources[0], 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    ASSERT_OUTPUT(fakes[0], 0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);
}

void test_ScriptMidiSource_writesOnlyToItsOwnOutput(void) {
    WRITE(sources[0], 0x90, 0x3C, 0x40);
    WRITE(sources[1], 0x80, 0x3C, 0x40);

    ASSERT_OUTPUT(fakes[0], 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(fakes[1], 0x80, 0x3C, 0x40);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptMidiSource_writesMessagesToItsOutput);
    RUN_TEST(test_ScriptMidiSource_writesSysexToItsOutput);
    RUN_TEST(test_ScriptMidiSource_writesOnlyToItsOwnOutput);

    return UNITY_END();
}
