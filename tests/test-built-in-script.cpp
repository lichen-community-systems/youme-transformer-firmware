// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <unity.h>
#include "built-in-script.h"
#include "script-fixture.h"

void setUp(void) {
    loadScript(BUILT_IN_SCRIPT, sizeof(BUILT_IN_SCRIPT) - 1,
        BUILT_IN_SCRIPT_NAME);
}

void tearDown(void) {}

void test_builtInScript_isNamedForItsFile(void) {
    TEST_ASSERT_EQUAL_STRING("forward.js", BUILT_IN_SCRIPT_NAME);
}

void test_builtInScript_forwardsTRSInputToEveryOutput(void) {
    RECEIVE("trs", 0x90, 0x3C, 0x40);

    assertSent("trs 144,60,64; usbDevice 144,60,64; usbHost 144,60,64");
}

void test_builtInScript_forwardsUSBDeviceInputToTRSAndUSBHost(void) {
    RECEIVE("usbDevice", 0x90, 0x3C, 0x40);

    assertSent("trs 144,60,64; usbHost 144,60,64");
}

void test_builtInScript_forwardsUSBHostInputToTRSAndUSBDevice(void) {
    RECEIVE("usbHost", 0x90, 0x3C, 0x40);

    assertSent("trs 144,60,64; usbDevice 144,60,64");
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_builtInScript_isNamedForItsFile);
    RUN_TEST(test_builtInScript_forwardsTRSInputToEveryOutput);
    RUN_TEST(test_builtInScript_forwardsUSBDeviceInputToTRSAndUSBHost);
    RUN_TEST(test_builtInScript_forwardsUSBHostInputToTRSAndUSBDevice);

    return UNITY_END();
}
