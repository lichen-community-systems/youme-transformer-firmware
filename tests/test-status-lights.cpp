// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <unity.h>
#include "fake-output-pins.h"
#include "signaletic-midi-parser.h"
#include "script-startup.h"
#include "status-lights.h"

#define MAIN_PIN 25
#define NOTE_PIN 24

FakeOutputPins fakePins;
StatusLights lights;

void setUp(void) {
    fakePins = FakeOutputPins{};
    fakePins.isHigh[MAIN_PIN] = true;
    fakePins.isHigh[NOTE_PIN] = true;
    lights.init(fakePins.pins(), MAIN_PIN, NOTE_PIN);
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
