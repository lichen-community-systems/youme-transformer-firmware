// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t, SIZE_MAX, UINT8_MAX
#include <cstring> // size_t, NULL
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "script-midi-source.h"


FakeMidiOutput fake;
MidiMerger merger;
ScriptMidiSource<SYSEX_CHUNK_SIZE> parsedSource;

#define SOURCE_A 1
#define SOURCE_B 2
#define SOURCE_C 3

#define MESSAGE(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.writeMessage((source), bytes, sizeof(bytes)); \
} while (0)

#define SYSEX_CHUNK(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.writeSysexChunk((source), bytes, sizeof(bytes)); \
} while (0)

#define SYSEX_END(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    merger.endSysex((source), bytes, sizeof(bytes)); \
} while (0)

static size_t fillQueue(uint8_t source) {
    size_t numMessages = MidiMerger::QUEUE_SIZE /
        (MidiMerger::ENTRY_HEADER_SIZE + 3);
    for (size_t i = 0; i < numMessages; i++) {
        MESSAGE(source, 0x90, (uint8_t) i, 0x40);
    }

    return numMessages;
}

static void assertNoteOnsAt(size_t offset, size_t numMessages) {
    for (size_t i = 0; i < numMessages; i++) {
        const uint8_t expected[] = {0x90, (uint8_t) i, 0x40};
        TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, fake.bytes + offset + i * 3, 3);
    }
}

void setUp(void) {
    fake = FakeMidiOutput{};
    merger = MidiMerger{fake.output()};
}

void tearDown(void) {}

void test_MidiMerger_writesMessage(void) {
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(fake, 0x90, 0x3C, 0x40);
}

static void assertHoldsOtherSourcesDuringSysexFrom(uint8_t source) {
    SYSEX_CHUNK(source, 0xF0, 0x01, 0x02);
    MESSAGE(SOURCE_B, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0x02);

    SYSEX_END(source, 0x03, 0xF7);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0x02, 0x03, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_holdsOtherSourcesDuringSysex(void) {
    assertHoldsOtherSourcesDuringSysexFrom(SOURCE_A);
}

void test_MidiMerger_holdsOtherSourcesDuringSysexFromSource255(void) {
    assertHoldsOtherSourcesDuringSysexFrom(UINT8_MAX);
}

void test_MidiMerger_writesRealtimeDuringSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    MESSAGE(SOURCE_B, 0xF8);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0x02, 0xF8);
}

void test_MidiMerger_endsSysexWithEndOfExclusive(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    SYSEX_END(SOURCE_A, 0x03);
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0x02, 0x03, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_endsSysexWithEmptyFinalChunk(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    merger.endSysex(SOURCE_A, NULL, 0);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0x02, 0xF7);
}

void test_MidiMerger_keepsOrderWhenOutputIsFull(void) {
    fake.space = 2;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);

    ASSERT_OUTPUT(fake, 0x90, 0x3C);

    fake.space = SIZE_MAX;
    merger.tick();

    ASSERT_OUTPUT(fake, 0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40);
}

void test_MidiMerger_writesQueuedRealtimeFirst(void) {
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0xF8);

    fake.space = SIZE_MAX;
    merger.tick();

    ASSERT_OUTPUT(fake, 0xF8, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_keepsEachSourcesOrder(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01);
    MESSAGE(SOURCE_B, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_C, 0x91, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);
    SYSEX_END(SOURCE_A, 0xF7);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0xF7, 0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40,
        0x91, 0x3C, 0x40);
}

void test_MidiMerger_holdsOutputForWaitingSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01);
    SYSEX_CHUNK(SOURCE_B, 0xF0, 0x02);
    MESSAGE(SOURCE_C, 0x90, 0x3C, 0x40);
    SYSEX_END(SOURCE_A, 0xF7);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0xF7, 0xF0, 0x02);

    SYSEX_END(SOURCE_B, 0xF7);

    ASSERT_OUTPUT(fake, 0xF0, 0x01, 0xF7, 0xF0, 0x02, 0xF7, 0x90, 0x3C, 0x40);
}

void test_MidiMerger_cutsSysexWhenWaitingQueueIsFull(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    size_t numMessages = fillQueue(SOURCE_B) + 1;
    MESSAGE(SOURCE_B, 0x90, (uint8_t) (numMessages - 1), 0x40);
    SYSEX_CHUNK(SOURCE_A, 0x03, 0x04);
    SYSEX_END(SOURCE_A, 0xF7);
    MESSAGE(SOURCE_A, 0xC0, 0x05);

    TEST_ASSERT_EQUAL_size_t(4 + numMessages * 3 + 2, fake.size);
    const uint8_t cutSysex[] = {0xF0, 0x01, 0x02, 0xF7};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(cutSysex, fake.bytes, 4);
    assertNoteOnsAt(4, numMessages);
    const uint8_t programChange[] = {0xC0, 0x05};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(programChange,
        fake.bytes + 4 + numMessages * 3, 2);
}

void test_MidiMerger_writesMessageThatInterruptsCutSysex(void) {
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    size_t numMessages = fillQueue(SOURCE_B) + 1;
    MESSAGE(SOURCE_B, 0x90, (uint8_t) (numMessages - 1), 0x40);
    MESSAGE(SOURCE_A, 0xC0, 0x05);
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x06);

    TEST_ASSERT_EQUAL_size_t(4 + numMessages * 3 + 4, fake.size);
    assertNoteOnsAt(4, numMessages);
    const uint8_t interruptingMessages[] = {0xC0, 0x05, 0xF0, 0x06};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(interruptingMessages,
        fake.bytes + 4 + numMessages * 3, 4);
}

void test_MidiMerger_dropsWhenNoSysexCanBeCut(void) {
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    size_t numMessages = fillQueue(SOURCE_B);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);

    fake.space = SIZE_MAX;
    merger.tick();

    TEST_ASSERT_EQUAL_size_t(3, merger.numBytesDropped);
    TEST_ASSERT_EQUAL_size_t(3 + numMessages * 3, fake.size);
    const uint8_t noteOn[] = {0x90, 0x3C, 0x40};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(noteOn, fake.bytes, 3);
    assertNoteOnsAt(3, numMessages);
}

void test_MidiMerger_endsACutSysexWhenItsOutputHasRoom(void) {
    fake.space = 2;
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    size_t numMessages = fillQueue(SOURCE_B);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);
    SYSEX_CHUNK(SOURCE_A, 0x03, 0x04);
    SYSEX_END(SOURCE_A, 0xF7);

    fake.space = SIZE_MAX;
    merger.tick();

    TEST_ASSERT_EQUAL_size_t(3 + numMessages * 3, fake.size);
    const uint8_t cutSysex[] = {0xF0, 0x01, 0xF7};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(cutSysex, fake.bytes, 3);
    assertNoteOnsAt(3, numMessages);
    TEST_ASSERT_EQUAL_size_t(3, merger.numBytesDropped);
}

void test_MidiMerger_removesAQueuedSysexThatItCuts(void) {
    fake.space = 0;
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x01, 0x02);
    SYSEX_END(SOURCE_A, 0x03, 0xF7);
    size_t numMessages = fillQueue(SOURCE_B);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);
    SYSEX_CHUNK(SOURCE_A, 0xF0, 0x05);
    SYSEX_END(SOURCE_A, 0xF7);

    fake.space = SIZE_MAX;
    merger.tick();

    TEST_ASSERT_EQUAL_size_t(numMessages * 3 + 3, fake.size);
    assertNoteOnsAt(0, numMessages);
    const uint8_t nextSysex[] = {0xF0, 0x05, 0xF7};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(nextSysex, fake.bytes + numMessages * 3, 3);
}

void test_MidiMerger_dropsRealtimeBytesWhenItsRealtimeQueueIsFull(void) {
    fake.space = 0;
    for (size_t i = 0; i <= MidiMerger::REALTIME_QUEUE_SIZE; i++) {
        MESSAGE(SOURCE_A, 0xF8);
    }

    fake.space = SIZE_MAX;
    merger.tick();

    TEST_ASSERT_EQUAL_size_t(MidiMerger::REALTIME_QUEUE_SIZE, fake.size);
    TEST_ASSERT_EQUAL_size_t(1, merger.numBytesDropped);
}

void test_MidiMerger_hasRoomToParseOnlyWhileItsQueuesHaveRoom(void) {
    fake.space = 0;
    TEST_ASSERT_TRUE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));
    fillQueue(SOURCE_A);
    TEST_ASSERT_FALSE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));
    fake.space = SIZE_MAX;
    merger.tick();
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    TEST_ASSERT_TRUE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));

    fillQueue(SOURCE_B);

    TEST_ASSERT_FALSE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));
}

void test_MidiMerger_hasRoomToParseOnlyWhileItsRealtimeQueueHasRoom(void) {
    fake.space = 0;
    for (size_t i = 0; i < MidiMerger::REALTIME_QUEUE_SIZE - 4; i++) {
        MESSAGE(SOURCE_A, 0xF8);
    }
    TEST_ASSERT_TRUE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));

    MESSAGE(SOURCE_A, 0xF8);

    TEST_ASSERT_FALSE(merger.hasRoomToParse(4, SYSEX_CHUNK_SIZE));
}

static void fillUntilJustEnoughRoomToParse(size_t numInputBytes) {
    uint8_t chunk[MidiMerger::MAX_ENTRY_LENGTH] = {0xF0};
    for (size_t size = sizeof(chunk); size > 0; size--) {
        MidiMerger filled = merger;
        filled.writeSysexChunk(SOURCE_B, chunk, size);
        if (filled.numBytesDropped == 0 &&
            filled.hasRoomToParse(numInputBytes, SYSEX_CHUNK_SIZE)) {
            merger.writeSysexChunk(SOURCE_B, chunk, size);
            return;
        }
    }
}

void test_MidiMerger_hasRoomToParseTheMostThatParsedInputCanQueue(void) {
    parsedSource.init(SOURCE_C, &merger);
    const uint8_t sysexStart[] = {0xF0, 0x01, 0x02};
    parsedSource.write(sysexStart, sizeof(sysexStart));
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    fillUntilJustEnoughRoomToParse(4);

    const uint8_t worstCase[] = {0x03, 0xC0, 0x05, 0x05};
    parsedSource.write(worstCase, sizeof(worstCase));

    TEST_ASSERT_EQUAL_size_t(0, merger.numBytesDropped);
}

void test_MidiMerger_dropsEntryLongerThanMaximum(void) {
    uint8_t chunk[MidiMerger::MAX_ENTRY_LENGTH + 1] = {0xF0};
    fake.space = 0;
    MESSAGE(SOURCE_A, 0x90, 0x3C, 0x40);
    MESSAGE(SOURCE_B, 0x80, 0x3C, 0x40);

    merger.writeSysexChunk(SOURCE_C, chunk, sizeof(chunk));
    fake.space = SIZE_MAX;
    merger.tick();

    ASSERT_OUTPUT(fake, 0x90, 0x3C, 0x40, 0x80, 0x3C, 0x40);
    TEST_ASSERT_EQUAL_size_t(sizeof(chunk), merger.numBytesDropped);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_MidiMerger_writesMessage);
    RUN_TEST(test_MidiMerger_holdsOtherSourcesDuringSysex);
    RUN_TEST(test_MidiMerger_holdsOtherSourcesDuringSysexFromSource255);
    RUN_TEST(test_MidiMerger_writesRealtimeDuringSysex);
    RUN_TEST(test_MidiMerger_endsSysexWithEndOfExclusive);
    RUN_TEST(test_MidiMerger_endsSysexWithEmptyFinalChunk);
    RUN_TEST(test_MidiMerger_keepsOrderWhenOutputIsFull);
    RUN_TEST(test_MidiMerger_writesQueuedRealtimeFirst);
    RUN_TEST(test_MidiMerger_keepsEachSourcesOrder);
    RUN_TEST(test_MidiMerger_holdsOutputForWaitingSysex);
    RUN_TEST(test_MidiMerger_cutsSysexWhenWaitingQueueIsFull);
    RUN_TEST(test_MidiMerger_writesMessageThatInterruptsCutSysex);
    RUN_TEST(test_MidiMerger_dropsWhenNoSysexCanBeCut);
    RUN_TEST(test_MidiMerger_endsACutSysexWhenItsOutputHasRoom);
    RUN_TEST(test_MidiMerger_removesAQueuedSysexThatItCuts);
    RUN_TEST(test_MidiMerger_dropsRealtimeBytesWhenItsRealtimeQueueIsFull);
    RUN_TEST(test_MidiMerger_hasRoomToParseOnlyWhileItsQueuesHaveRoom);
    RUN_TEST(test_MidiMerger_hasRoomToParseOnlyWhileItsRealtimeQueueHasRoom);
    RUN_TEST(test_MidiMerger_hasRoomToParseTheMostThatParsedInputCanQueue);
    RUN_TEST(test_MidiMerger_dropsEntryLongerThanMaximum);

    return UNITY_END();
}
