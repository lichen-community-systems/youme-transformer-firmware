// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t, memcpy
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-parser-support.h"
#include "midi-receiver.h"
#include "midi-stream.h"
#include "script-input.h"
#include "script.h"
#include "utils/callback.hpp"

FakeMidiOutput fakes[2];
MidiMerger outputs[2];
FakeMidiOutput heard;
ScriptInput scriptInput;
const char* heardInput;
uint8_t sysex[16];
size_t sysexSize;

static void recordSysex(const uint8_t* bytes, size_t size) {
    memcpy(sysex + sysexSize, bytes, size);
    sysexSize += size;
}

void hearFromInput(const char* inputName, const uint8_t* message,
    size_t size) {
    heardInput = inputName;
    heard.write(message, size);
}

static MidiReceiver receiverFor(ScriptInput& boundInput) {
    return MidiReceiver{
        utils::bind<&ScriptInput::receiveMessage>(&boundInput),
        utils::bind<&ScriptInput::receiveSysex>(&boundInput),
        utils::bind<&ScriptInput::hasRoomToParse>(&boundInput)};
}

void setUp(void) {
    heard = FakeMidiOutput{};
    heardInput = nullptr;
    sysexSize = 0;
    for (size_t i = 0; i < 2; i++) {
        fakes[i] = FakeMidiOutput{};
        outputs[i] = MidiMerger{fakes[i].output()};
    }
    scriptInput.init("trs", {&outputs[0], &outputs[1], nullptr},
        Script{utils::bind<hearFromInput>()}, MidiStream{});
    input.init(receiverFor(scriptInput));
}

void tearDown(void) {}

void test_ScriptInput_passesEachMessageWithItsNameToCallback(void) {
    FEED(0x90, 0x3C, 0x40, 0xF8);

    ASSERT_OUTPUT(heard, 0x90, 0x3C, 0x40, 0xF8);
    TEST_ASSERT_EQUAL_STRING("trs", heardInput);
}

void test_ScriptInput_doesNotPassSysex(void) {
    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0xF7);

    TEST_ASSERT_EQUAL_size_t(0, heard.size);
    TEST_ASSERT_NULL(heardInput);
}

void test_ScriptInput_waitsWhileAnOutputIsFull(void) {
    TEST_ASSERT_TRUE(input.hasRoomToParse(4));

    const uint8_t message[] = {0x90, 0x3C, 0x40};
    fakes[1].space = 0;
    while (outputs[1].hasRoomToParse(4, SYSEX_CHUNK_SIZE)) {
        outputs[1].writeMessage(8, message, sizeof(message));
    }

    TEST_ASSERT_FALSE(input.hasRoomToParse(4));
}

void test_ScriptInput_passesSysexToItsSysexStream(void) {
    scriptInput.init("usbDevice", {&outputs[0], &outputs[1], nullptr},
        Script{utils::bind<hearFromInput>()},
        MidiStream{utils::bind<recordSysex>()});

    FEED(0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0xF7);

    const uint8_t expected[] = {0xF0, 0x01, 0x02, 0x03, 0x04, 0x05, 0xF7};
    TEST_ASSERT_EQUAL_size_t(sizeof(expected), sysexSize);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, sysex, sizeof(expected));
    TEST_ASSERT_EQUAL_size_t(0, heard.size);
}

void test_ScriptInput_canBeBoundBeforeInit(void) {
    static ScriptInput early;
    input.init(receiverFor(early));
    early.init("usbHost", {&outputs[0], &outputs[1], nullptr},
        Script{utils::bind<hearFromInput>()}, MidiStream{});

    FEED(0x90, 0x3C, 0x40);

    ASSERT_OUTPUT(heard, 0x90, 0x3C, 0x40);
    TEST_ASSERT_EQUAL_STRING("usbHost", heardInput);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptInput_passesEachMessageWithItsNameToCallback);
    RUN_TEST(test_ScriptInput_doesNotPassSysex);
    RUN_TEST(test_ScriptInput_waitsWhileAnOutputIsFull);
    RUN_TEST(test_ScriptInput_passesSysexToItsSysexStream);
    RUN_TEST(test_ScriptInput_canBeBoundBeforeInit);

    return UNITY_END();
}
