// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint> // int32_t
#include <unity.h>

#define ASSERT_EQUAL_ENUM(expected, actual) \
    TEST_ASSERT_EQUAL_INT32((int32_t) (expected), (int32_t) (actual))
