// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // uint64_t
#include <cstring> // size_t, strlen
#include <unity.h>
#include "js-engine.h"
#include "js-log.h"
#include "js-stdlib.h"

inline JSEngine<65536> js;

inline uint64_t readStoppedClock(void) {
    return 0;
}

inline void evalScript(const char* src, size_t size,
    const char* name = "unknown") {
    JSValue result = js.eval(src, size, name);
    TEST_ASSERT_FALSE_MESSAGE(JS_IsException(result), jsLog_text());
}

inline void evalScript(const char* src) {
    evalScript(src, strlen(src));
}

inline void assertGlobalString(const char* name, const char* expected) {
    JSValue value = JS_GetPropertyStr(js.ctx, JS_GetGlobalObject(js.ctx), name);
    JSCStringBuf buf;
    const char* actual = JS_ToCString(js.ctx, value, &buf);
    TEST_ASSERT_NOT_NULL(actual);
    TEST_ASSERT_EQUAL_STRING(expected, actual);
}
