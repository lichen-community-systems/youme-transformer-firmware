// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include "utils/callback.hpp"

struct ScriptRunner {
    // Micro QuickJS requires the source to be followed by a NUL byte.
    utils::Callback<bool(const char* source, size_t size, const char* name)>
        run;
};
