// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <initializer_list> // initializer_list
#include <unity.h>
#include "fake-midi-receiver.h"
#include "midi-splitter.h"
#include "signaletic-midi-parser.h"

FakeMidiReceiver first;
FakeMidiReceiver second;
MidiSplitter splitter;

void setUp(void) {
    first = FakeMidiReceiver{};
    second = FakeMidiReceiver{};
    splitter.init(first.receiver(), second.receiver());
}

void tearDown(void) {}

void test_MidiSplitter_passesEachMessageToBothReceivers(void) {
    splitter.receiveMessage(sig_MidiMessage{{0x90, 0x3C, 0x40}, 3});

    for (const FakeMidiReceiver* receiver : {&first, &second}) {
        TEST_ASSERT_EQUAL_size_t(1, receiver->numEvents);
        ASSERT_EVENT(*receiver, 0, RECEIVED_MESSAGE, 0x90, 0x3C, 0x40);
    }
}

void test_MidiSplitter_passesSysexToBothReceivers(void) {
    const uint8_t chunk[] = {0xF0, 0x01, 0x02, 0x03};
    const uint8_t end[] = {0x04, 0xF7};

    splitter.receiveSysex(chunk, sizeof(chunk),
        sig_MidiSysexState_IN_PROGRESS);
    splitter.receiveSysex(end, sizeof(end), sig_MidiSysexState_ENDED);

    for (const FakeMidiReceiver* receiver : {&first, &second}) {
        TEST_ASSERT_EQUAL_size_t(2, receiver->numEvents);
        ASSERT_EVENT(*receiver, 0, RECEIVED_SYSEX_IN_PROGRESS, 0xF0, 0x01,
            0x02, 0x03);
        ASSERT_EVENT(*receiver, 1, RECEIVED_SYSEX_ENDED, 0x04, 0xF7);
    }
}

void test_MidiSplitter_hasRoomOnlyWhenBothReceiversHaveRoom(void) {
    TEST_ASSERT_TRUE(splitter.hasRoomToParse(3, 4));
    for (const FakeMidiReceiver* receiver : {&first, &second}) {
        TEST_ASSERT_EQUAL_size_t(3, receiver->checkedNumInputBytes);
        TEST_ASSERT_EQUAL_size_t(4, receiver->checkedSysexChunkSize);
    }

    first.hasRoom = false;
    TEST_ASSERT_FALSE(splitter.hasRoomToParse(3, 4));

    first.hasRoom = true;
    second.hasRoom = false;
    TEST_ASSERT_FALSE(splitter.hasRoomToParse(3, 4));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiSplitter_passesEachMessageToBothReceivers);
    RUN_TEST(test_MidiSplitter_passesSysexToBothReceivers);
    RUN_TEST(test_MidiSplitter_hasRoomOnlyWhenBothReceiversHaveRoom);

    return UNITY_END();
}
