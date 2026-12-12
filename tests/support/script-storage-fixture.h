// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstring> // memcpy, strlen
#include <string_view> // string_view
#include <unity.h>
#include "assert-enum.h"
#include "grouped-sector-flash-driver.hpp"
#include "mock-flash-driver.hpp"
#include "script-partition-reader.h"
#include "script-runner.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/callback.hpp"

constexpr size_t SCRIPT_PARTITION_SECTORS = 2;

using ScriptFlash = Tread::GroupedSectorFlashDriver<Tread::MockFlashDriver, 8>;
using ScriptStorage =
    Tread::LeveledStorage<ScriptFlash, 0, SCRIPT_PARTITION_SECTORS>;

static_assert(StoredScript::MAX_RECORD_SIZE == ScriptStorage::maxDataSize);

struct FakeScriptRunner {
    char names[256] = {};
    size_t namesLength = 0;
    char lastSource[StoredScript::MAX_RECORD_SIZE + 1] = {};

    void clear() {
        namesLength = 0;
        names[0] = '\0';
        lastSource[0] = '\0';
    }

    bool run(const char* source, size_t size, const char* name) {
        TEST_ASSERT_EQUAL_CHAR('\0', source[size]);
        TEST_ASSERT_LESS_THAN_size_t(sizeof(lastSource), size);

        if (namesLength > 0) {
            appendName("; ");
        }
        appendName(name);
        memcpy(lastSource, source, size);
        lastSource[size] = '\0';
        return !std::string_view(source, size).starts_with("throw");
    }

    void appendName(const char* text) {
        size_t size = strlen(text);
        TEST_ASSERT_LESS_THAN_size_t(sizeof(names), namesLength + size);

        memcpy(names + namesLength, text, size);
        namesLength += size;
        names[namesLength] = '\0';
    }

    ScriptRunner runner() {
        return ScriptRunner{utils::bind<&FakeScriptRunner::run>(this)};
    }
};

inline Tread::MockFlashDriver flash;
inline ScriptFlash scriptFlash;
inline ScriptStorage storage;
inline StoredScript storedScript;
inline FakeScriptRunner fakeRunner;

inline Tread::Status readStorage(uint8_t* data, size_t maxSize,
    size_t* bytesRead) {
    return storage.read(data, maxSize, bytesRead);
}

inline bool hasDamagedNewerRecord(void) {
    return storage.state.hasDamagedNewerRecord;
}

inline void initScriptStorage(void) {
    flash.init(SCRIPT_PARTITION_SECTORS * ScriptFlash::Geometry.sectorSize);
    scriptFlash.init(&flash);
    ASSERT_EQUAL_ENUM(Tread::Status::Success, storage.init(&scriptFlash));
    storedScript.init(ScriptPartitionReader{utils::bind<readStorage>(),
        utils::bind<hasDamagedNewerRecord>()});
    fakeRunner.clear();
}

inline void storeRecord(const uint8_t* record, size_t size) {
    ASSERT_EQUAL_ENUM(Tread::Status::Success, storage.write(record, size));
}

inline void storeScript(const char* source) {
    static uint8_t record[StoredScript::MAX_RECORD_SIZE];
    size_t length = strlen(source);
    record[0] = StoredScript::FORMAT_VERSION;
    memcpy(record + 1, source, length);
    storeRecord(record, length + 1);
}
