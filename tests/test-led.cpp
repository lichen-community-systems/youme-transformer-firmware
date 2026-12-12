// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <unity.h>
#include "fake-output-pins.h"
#include "led.h"

#define LED_PIN 25

FakeOutputPins fakePins;
LED led;

static void initLED(void) {
    led.init(LED_PIN, fakePins.pins());
}

void setUp(void) {
    fakePins = FakeOutputPins{};
    initLED();
}

void tearDown(void) {}

void test_LED_start_configuresItsPinAndTurnsItOff(void) {
    led.start();

    TEST_ASSERT_TRUE(fakePins.isConfigured[LED_PIN]);
    TEST_ASSERT_EQUAL_size_t(1, fakePins.numWrites[LED_PIN]);
    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
}

void test_LED_on_lightsItsPinAndOffDarkensIt(void) {
    led.start();

    led.on();
    TEST_ASSERT_TRUE(fakePins.isHigh[LED_PIN]);
    led.off();

    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
}

void test_LED_writesItsPinOnlyWhenItChanges(void) {
    led.start();

    led.on();
    led.on();
    led.off();
    led.off();

    TEST_ASSERT_EQUAL_size_t(3, fakePins.numWrites[LED_PIN]);
}

void test_LED_blink_switchesEveryQuarterSecond(void) {
    led.start();
    led.blink();

    led.tick(0);
    TEST_ASSERT_TRUE(fakePins.isHigh[LED_PIN]);
    led.tick(249999);
    TEST_ASSERT_TRUE(fakePins.isHigh[LED_PIN]);
    led.tick(250000);
    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
    led.tick(499999);
    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
    led.tick(500000);

    TEST_ASSERT_TRUE(fakePins.isHigh[LED_PIN]);
}

void test_LED_on_stopsBlinking(void) {
    led.start();
    led.blink();
    led.tick(0);

    led.on();
    led.tick(250000);

    TEST_ASSERT_TRUE(fakePins.isHigh[LED_PIN]);
}

void test_LED_off_stopsBlinking(void) {
    led.start();
    led.blink();
    led.tick(250000);

    led.off();
    led.tick(500000);

    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
}

void test_LED_init_stopsBlinking(void) {
    led.start();
    led.blink();
    led.tick(0);

    initLED();
    led.start();
    led.tick(0);

    TEST_ASSERT_FALSE(fakePins.isHigh[LED_PIN]);
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_LED_start_configuresItsPinAndTurnsItOff);
    RUN_TEST(test_LED_on_lightsItsPinAndOffDarkensIt);
    RUN_TEST(test_LED_writesItsPinOnlyWhenItChanges);
    RUN_TEST(test_LED_blink_switchesEveryQuarterSecond);
    RUN_TEST(test_LED_on_stopsBlinking);
    RUN_TEST(test_LED_off_stopsBlinking);
    RUN_TEST(test_LED_init_stopsBlinking);

    return UNITY_END();
}
