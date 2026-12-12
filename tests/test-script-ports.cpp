// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint8_t
#include <cstring> // size_t
#include <unity.h>
#include "fake-midi-output.h"
#include "midi-merger.h"
#include "midi-stream.h"
#include "script-input.h"
#include "script-ports.h"
#include "script.h"
#include "signaletic-midi-parser.h"
#include "utils/callback.hpp"

#define WRITE(source, ...) do { \
    const uint8_t bytes[] = {__VA_ARGS__}; \
    (source).write(bytes, sizeof(bytes)); \
} while (0)

FakeMidiOutput fakes[3];
MidiMerger outputs[3];
FakeMidiOutput requests;
ScriptPorts ports;
const char* heardInputs[3];
size_t numHeardInputs;

static void hearInput(const char* input, const uint8_t* message, size_t size) {
    (void) message;
    (void) size;
    TEST_ASSERT_LESS_THAN_size_t(3, numHeardInputs);

    heardInputs[numHeardInputs] = input;
    numHeardInputs++;
}

static void receiveNoteOn(ScriptInput& input) {
    ScriptPorts::receiverFor(input).receiveMessage(
        sig_MidiMessage{{0x90, 0x3C, 0x40}, 3});
}

static void receiveSysex(ScriptInput& input) {
    const uint8_t sysex[] = {0xF0, 0x01, 0xF7};
    ScriptPorts::receiverFor(input).receiveSysex(sysex, sizeof(sysex),
        sig_MidiSysexState_ENDED);
}

static bool hasRoomToParse(ScriptInput& input) {
    return ScriptPorts::receiverFor(input).hasRoomToParse(4,
        ScriptPorts::SYSEX_BUFFER_SIZE);
}

static void fill(size_t output) {
    const uint8_t message[] = {0x90, 0x3C, 0x40};
    fakes[output].space = 0;
    while (outputs[output].hasRoomToParse(4, ScriptPorts::SYSEX_BUFFER_SIZE)) {
        outputs[output].writeMessage(8, message, sizeof(message));
    }
}

void setUp(void) {
    numHeardInputs = 0;
    requests = FakeMidiOutput{};
    for (size_t i = 0; i < 3; i++) {
        fakes[i] = FakeMidiOutput{};
        outputs[i] = MidiMerger{fakes[i].output()};
    }
    ports.init(outputs[0], outputs[1], outputs[2],
        Script{utils::bind<hearInput>()},
        MidiStream{utils::bind<&FakeMidiOutput::write>(&requests)});
}

void tearDown(void) {}

void test_ScriptPorts_passesEachInputsMessagesToTheScriptWithItsName(void) {
    receiveNoteOn(ports.uartInput);
    receiveNoteOn(ports.usbDeviceInput);
    receiveNoteOn(ports.usbHostInput);

    TEST_ASSERT_EQUAL_size_t(3, numHeardInputs);
    TEST_ASSERT_EQUAL_STRING("trs", heardInputs[0]);
    TEST_ASSERT_EQUAL_STRING("usbDevice", heardInputs[1]);
    TEST_ASSERT_EQUAL_STRING("usbHost", heardInputs[2]);
}

void test_ScriptPorts_passesOnlyUSBDeviceSysexToTheRequestStream(void) {
    receiveSysex(ports.uartInput);
    receiveSysex(ports.usbDeviceInput);
    receiveSysex(ports.usbHostInput);

    ASSERT_OUTPUT(requests, 0xF0, 0x01, 0xF7);
}

void test_ScriptPorts_writesEachScriptOutputToItsMerger(void) {
    WRITE(ports.uartSource, 0xF8);
    WRITE(ports.usbDeviceSource, 0xFA);
    WRITE(ports.usbHostSource, 0xFC);

    ASSERT_OUTPUT(fakes[0], 0xF8);
    ASSERT_OUTPUT(fakes[1], 0xFA);
    ASSERT_OUTPUT(fakes[2], 0xFC);
}

void test_ScriptPorts_writesRepliesAfterTheScriptsSysex(void) {
    uint8_t sysex[ScriptPorts::SYSEX_BUFFER_SIZE + 1] = {0xF0};
    ports.usbDeviceSource.write(sysex, sizeof(sysex));
    WRITE(ports.replySource, 0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x00,
        0xF7);
    TEST_ASSERT_EQUAL_size_t(ScriptPorts::SYSEX_BUFFER_SIZE, fakes[1].size);

    WRITE(ports.usbDeviceSource, 0xF7);

    const uint8_t endAndReply[] = {0x00, 0xF7, 0xF0, 0x7D, 0x59, 0x4D, 0x01,
        0x01, 0x00, 0x00, 0xF7};
    TEST_ASSERT_EQUAL_size_t(ScriptPorts::SYSEX_BUFFER_SIZE +
        sizeof(endAndReply), fakes[1].size);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(endAndReply,
        fakes[1].bytes + ScriptPorts::SYSEX_BUFFER_SIZE, sizeof(endAndReply));
}

void test_ScriptPorts_waitsWhileAnyOutputIsFull(void) {
    for (size_t i = 0; i < 3; i++) {
        outputs[i] = MidiMerger{fakes[i].output()};
        TEST_ASSERT_TRUE(hasRoomToParse(ports.uartInput));

        fill(i);

        TEST_ASSERT_FALSE(hasRoomToParse(ports.uartInput));
        TEST_ASSERT_FALSE(hasRoomToParse(ports.usbDeviceInput));
        TEST_ASSERT_FALSE(hasRoomToParse(ports.usbHostInput));
        outputs[i] = MidiMerger{fakes[i].output()};
    }
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_ScriptPorts_passesEachInputsMessagesToTheScriptWithItsName);
    RUN_TEST(test_ScriptPorts_passesOnlyUSBDeviceSysexToTheRequestStream);
    RUN_TEST(test_ScriptPorts_writesEachScriptOutputToItsMerger);
    RUN_TEST(test_ScriptPorts_writesRepliesAfterTheScriptsSysex);
    RUN_TEST(test_ScriptPorts_waitsWhileAnyOutputIsFull);

    return UNITY_END();
}
