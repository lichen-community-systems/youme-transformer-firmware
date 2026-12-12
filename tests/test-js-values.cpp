// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <cstdint> // uint32_t, uint8_t
#include <cstring> // strlen
#include <unity.h>
#include "clock.h"
#include "js-fixture.h"
#include "js-log.h"
#include "js-stdlib.h"
#include "js-values.h"
#include "utils/callback.hpp"

void setUp(void) {
    jsLog_clear();
    js.init(Clock{utils::bind<readStoppedClock>()});
}

void tearDown(void) {}

static void setGlobal(const char* name, JSValue value) {
    TEST_ASSERT_FALSE(JS_IsException(value));
    JS_SetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), name, value);
}

static JSValue valueOf(const char* src) {
    JSValue value = js.eval(src, strlen(src), "test", JS_EVAL_RETVAL);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(value), jsLog_text());
    return value;
}

static bool isArrayLike(const char* src) {
    return JSValues::isArrayLike(js.ctx, valueOf(src));
}

// value must not be an object, because creating the new object can move it.
static bool setPropertyOfNewGlobalObject(const char* key, JSValue value) {
    JSGCRef objRef;
    JSValue* obj = JS_PushGCRef(js.ctx, &objRef);
    *obj = JS_NewObject(js.ctx);

    bool succeeded = JSValues::setProperty(js.ctx, obj, key, value);
    setGlobal("obj", JS_PopGCRef(js.ctx, &objRef));

    return succeeded;
}

static uint32_t arrayLength(const char* src) {
    return JSValues::arrayLength(js.ctx, valueOf(src));
}

void test_JSValues_newUint8ArrayCopiesBytes(void) {
    const uint8_t bytes[] = {0x00, 0x7F, 0xFF};

    setGlobal("array", JSValues::newUint8Array(js.ctx, bytes, sizeof(bytes)));

    evalScript("globalThis.result = [array instanceof Uint8Array, "
        "array.length, array[0], array[1], array[2]].join(' ');");
    assertGlobalString("result", "true 3 0 127 255");
}

void test_JSValues_newUint8ArrayCreatesEmptyArray(void) {
    setGlobal("array", JSValues::newUint8Array(js.ctx, nullptr, 0));

    evalScript("globalThis.result = [array instanceof Uint8Array, "
        "array.length].join(' ');");
    assertGlobalString("result", "true 0");
}

void test_JSValues_isArrayLikeAcceptsArraysAndTypedArrays(void) {
    TEST_ASSERT_TRUE(isArrayLike("[1, 2]"));
    TEST_ASSERT_TRUE(isArrayLike("new Uint8ClampedArray(2)"));
    TEST_ASSERT_TRUE(isArrayLike("new Float64Array(2)"));
}

void test_JSValues_isArrayLikeRejectsOtherValues(void) {
    TEST_ASSERT_FALSE(isArrayLike("144"));
    TEST_ASSERT_FALSE(isArrayLike("'abc'"));
    TEST_ASSERT_FALSE(isArrayLike("({length: 2})"));
    TEST_ASSERT_FALSE(isArrayLike("null"));
}

void test_JSValues_arrayLengthReturnsLength(void) {
    TEST_ASSERT_EQUAL_UINT32(3, arrayLength("[1, 2, 3]"));
    TEST_ASSERT_EQUAL_UINT32(5, arrayLength("new Uint8Array(5)"));
    TEST_ASSERT_EQUAL_UINT32(0, arrayLength("[]"));
}

void test_JSValues_setPropertySetsProperty(void) {
    bool succeeded = setPropertyOfNewGlobalObject("answer",
        JS_NewInt32(js.ctx, 42));

    TEST_ASSERT_TRUE(succeeded);
    evalScript("globalThis.result = String(obj.answer);");
    assertGlobalString("result", "42");
}

void test_JSValues_setPropertyRejectsException(void) {
    bool succeeded = setPropertyOfNewGlobalObject("answer", JS_EXCEPTION);

    TEST_ASSERT_FALSE(succeeded);
    evalScript("globalThis.result = String('answer' in obj);");
    assertGlobalString("result", "false");
}

void test_JSValues_constructCallsConstructorWithArgument(void) {
    setGlobal("array", JSValues::construct(js.ctx, "Int16Array",
        JS_NewInt32(js.ctx, 4)));

    evalScript("globalThis.result = [array instanceof Int16Array, "
        "array.length].join(' ');");
    assertGlobalString("result", "true 4");
}

void test_JSValues_constructRejectsMissingConstructor(void) {
    JSValue result = JSValues::construct(js.ctx, "Missing",
        JS_NewInt32(js.ctx, 4));

    TEST_ASSERT_TRUE(JS_IsException(result));
}

int main(void) {
    UNITY_BEGIN();

    RUN_TEST(test_JSValues_newUint8ArrayCopiesBytes);
    RUN_TEST(test_JSValues_newUint8ArrayCreatesEmptyArray);
    RUN_TEST(test_JSValues_isArrayLikeAcceptsArraysAndTypedArrays);
    RUN_TEST(test_JSValues_isArrayLikeRejectsOtherValues);
    RUN_TEST(test_JSValues_arrayLengthReturnsLength);
    RUN_TEST(test_JSValues_setPropertySetsProperty);
    RUN_TEST(test_JSValues_setPropertyRejectsException);
    RUN_TEST(test_JSValues_constructCallsConstructorWithArgument);
    RUN_TEST(test_JSValues_constructRejectsMissingConstructor);

    return UNITY_END();
}
