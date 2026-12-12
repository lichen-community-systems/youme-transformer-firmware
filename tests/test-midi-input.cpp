// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "fake-midi-receiver.h"
#include "midi-input.h"
#include "midi-parser-support.h"
#include "midi-receiver.h"
#include "utils/callback.hpp"

FakeMidiReceiver receiver;

void setUp(void) {
    receiver = FakeMidiReceiver{};
    input.init(receiver.receiver());
}

void tearDown(void) {}

void test_MidiInput_passesParsedMessagesToReceiver(void) {
    FEED(0x90, 0x3C, 0x40);

    TEST_ASSERT_EQUAL_size_t(1, receiver.numEvents);
    ASSERT_EVENT(receiver, 0, RECEIVED_MESSAGE, 0x90, 0x3C, 0x40);
}

void test_MidiInput_passesSysexInChunksOfItsBufferSize(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0xF7);

    TEST_ASSERT_EQUAL_size_t(2, receiver.numEvents);
    ASSERT_EVENT(receiver, 0, RECEIVED_SYSEX_IN_PROGRESS, 0xF0, 0x01, 0x02,
        0x03);
    ASSERT_EVENT(receiver, 1, RECEIVED_SYSEX_ENDED, 0x04, 0xF7);
}

void test_MidiInput_asksReceiverForRoomWithItsBufferSize(void) {
    receiver.hasRoom = false;

    TEST_ASSERT_FALSE(input.hasRoomToParse(3));
    TEST_ASSERT_EQUAL_size_t(3, receiver.checkedNumInputBytes);
    TEST_ASSERT_EQUAL_size_t(SYSEX_CHUNK_SIZE, receiver.checkedSysexChunkSize);

    receiver.hasRoom = true;

    TEST_ASSERT_TRUE(input.hasRoomToParse(3));
}

void test_MidiInput_resetCutsOffSysexMessage(void) {
    FEED(0xF0, 0x01);

    input.reset();

    TEST_ASSERT_EQUAL_size_t(1, receiver.numEvents);
    ASSERT_EVENT(receiver, 0, RECEIVED_SYSEX_CUT_OFF, 0xF0, 0x01);
}

void test_MidiInput_resetOutsideSysexPassesNothing(void) {
    FEED(0x90, 0x3C, 0x40);

    input.reset();

    TEST_ASSERT_EQUAL_size_t(1, receiver.numEvents);
}

void test_MidiInput_hasRoomWhenItsReceiverDoesNotCheck(void) {
    input.init(MidiReceiver{utils::bind<&FakeMidiReceiver::receiveMessage>(
        &receiver)});

    TEST_ASSERT_TRUE(input.hasRoomToParse(3));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiInput_passesParsedMessagesToReceiver);
    RUN_TEST(test_MidiInput_passesSysexInChunksOfItsBufferSize);
    RUN_TEST(test_MidiInput_asksReceiverForRoomWithItsBufferSize);
    RUN_TEST(test_MidiInput_resetCutsOffSysexMessage);
    RUN_TEST(test_MidiInput_resetOutsideSysexPassesNothing);
    RUN_TEST(test_MidiInput_hasRoomWhenItsReceiverDoesNotCheck);

    return UNITY_END();
}
