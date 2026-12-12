// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-source.h"
#include "signaletic-midi-parser.h"

FakeMidiOutput fakes[2];
MidiMerger mergers[2];
MidiSource source;

void setUp(void) {
    for (size_t i = 0; i < 2; i++) {
        fakes[i] = FakeMidiOutput{};
        mergers[i] = MidiMerger{fakes[i].output()};
    }
    source = MidiSource{1, {&mergers[0], &mergers[1]}};
}

void tearDown(void) {}

void test_MidiSource_routesMessageToEveryDestination(void) {
    sig_MidiMessage message = {{0x90, 0x3C, 0x40}, 3};

    source.writeMessage(message);

    ASSERT_OUTPUT(fakes[0], 0x90, 0x3C, 0x40);
    ASSERT_OUTPUT(fakes[1], 0x90, 0x3C, 0x40);
}

void test_MidiSource_routesSysexToEveryDestination(void) {
    const uint8_t chunk[] = {0xF0, 0x01, 0x02, 0x03};
    const uint8_t end[] = {0xF7};

    source.writeSysex(chunk, sizeof(chunk), sig_MidiSysexState_IN_PROGRESS);
    source.writeSysex(end, sizeof(end), sig_MidiSysexState_ENDED);

    ASSERT_OUTPUT(fakes[0], 0xF0, 0x01, 0x02, 0x03, 0xF7);
    ASSERT_OUTPUT(fakes[1], 0xF0, 0x01, 0x02, 0x03, 0xF7);
}

void test_MidiSource_endsCutOffSysexAtEveryDestination(void) {
    const uint8_t cutOff[] = {0xF0, 0x01};

    source.writeSysex(cutOff, sizeof(cutOff), sig_MidiSysexState_CUT_OFF);

    ASSERT_OUTPUT(fakes[0], 0xF0, 0x01, 0xF7);
    ASSERT_OUTPUT(fakes[1], 0xF0, 0x01, 0xF7);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiSource_routesMessageToEveryDestination);
    RUN_TEST(test_MidiSource_routesSysexToEveryDestination);
    RUN_TEST(test_MidiSource_endsCutOffSysexAtEveryDestination);

    return UNITY_END();
}
