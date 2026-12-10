// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memset
#include <unity.h>
#include "signaletic-midi-parser.h"
#include "output-pins.h"
#include "script-startup.h"
#include "status-lights.h"
#include "utils/callback.hpp"

#define MAIN_PIN 25
#define NOTE_PIN 24

struct FakePins {
    bool isConfigured[32];
    bool isHigh[32];
};

FakePins fakePins;
StatusLights lights;

static void configureFakePin(uint8_t pin) {
    fakePins.isConfigured[pin] = true;
}

static void writeFakePin(uint8_t pin, bool isHigh) {
    fakePins.isHigh[pin] = isHigh;
}

void setUp(void) {
    memset(&fakePins, 0, sizeof(fakePins));
    fakePins.isHigh[MAIN_PIN] = true;
    fakePins.isHigh[NOTE_PIN] = true;
    lights.init(OutputPins{utils::bind<configureFakePin>(),
        utils::bind<writeFakePin>()}, MAIN_PIN, NOTE_PIN);
}

void tearDown(void) {}

void test_StatusLights_start_turnsBothLightsOff(void) {
    lights.start();

    TEST_ASSERT_TRUE(fakePins.isConfigured[MAIN_PIN]);
    TEST_ASSERT_TRUE(fakePins.isConfigured[NOTE_PIN]);
    TEST_ASSERT_FALSE(fakePins.isHigh[MAIN_PIN]);
    TEST_ASSERT_FALSE(fakePins.isHigh[NOTE_PIN]);
}

void test_StatusLights_showNotes_followsNotes(void) {
    sig_MidiMessage noteOn = {{0x90, 60, 64}, 3};
    sig_MidiMessage controlChange = {{0xB0, 1, 64}, 3};
    sig_MidiMessage noteOff = {{0x80, 60, 0}, 3};
    lights.start();

    lights.showNotes(noteOn);
    TEST_ASSERT_TRUE(fakePins.isHigh[NOTE_PIN]);
    lights.showNotes(controlChange);
    TEST_ASSERT_TRUE(fakePins.isHigh[NOTE_PIN]);
    lights.showNotes(noteOff);

    TEST_ASSERT_FALSE(fakePins.isHigh[NOTE_PIN]);
    TEST_ASSERT_FALSE(fakePins.isHigh[MAIN_PIN]);
}

void test_StatusLights_showScriptStatus_lightsMainLightWhileTheScriptRuns(void) {
    lights.start();

    lights.showScriptStatus(StoredScriptStatus::ABSENT);
    lights.tick(250000);

    TEST_ASSERT_TRUE(fakePins.isHigh[MAIN_PIN]);
}

void test_StatusLights_showScriptStatus_blinksMainLightAfterAFailure(void) {
    lights.start();

    lights.showScriptStatus(StoredScriptStatus::FAILED_TO_LOAD);
    lights.tick(0);
    TEST_ASSERT_TRUE(fakePins.isHigh[MAIN_PIN]);
    lights.tick(250000);

    TEST_ASSERT_FALSE(fakePins.isHigh[MAIN_PIN]);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_StatusLights_start_turnsBothLightsOff);
    RUN_TEST(test_StatusLights_showNotes_followsNotes);
    RUN_TEST(test_StatusLights_showScriptStatus_lightsMainLightWhileTheScriptRuns);
    RUN_TEST(test_StatusLights_showScriptStatus_blinksMainLightAfterAFailure);

    return UNITY_END();
}
