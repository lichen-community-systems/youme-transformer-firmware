// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdio> // snprintf
#include <cstring> // strlen
#include <optional> // nullopt
#include <string_view> // string_view
#include "script-console.h"
#include "script-runner.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/result.hpp"

enum class StoredScriptStatus {
    RUNNING,
    ABSENT,
    UNREADABLE,
    FAILED_TO_LOAD,
    DAMAGED,
    RUNNING_OLDER
};

struct ScriptStartup {
    using StoredSource = utils::Result<std::string_view, Tread::Status>;

    static constexpr char STORED_SCRIPT_NAME[] = "stored.js";

    StoredScript* storedScript = nullptr;
    ScriptRunner runner = {};
    ScriptConsole console = {};
    std::string_view builtInSource;
    const char* builtInName = "";

    ScriptStartup() = default;
    ScriptStartup(const ScriptStartup&) = delete;

    void init(StoredScript& script, ScriptRunner scriptRunner,
        ScriptConsole startupConsole, std::string_view builtInScriptSource,
        const char* builtInScriptName) {
        storedScript = &script;
        runner = scriptRunner;
        console = startupConsole;
        builtInSource = builtInScriptSource;
        builtInName = builtInScriptName;
    }

    static bool isFailure(StoredScriptStatus status) {
        return status == StoredScriptStatus::UNREADABLE ||
            status == StoredScriptStatus::FAILED_TO_LOAD ||
            status == StoredScriptStatus::DAMAGED;
    }

    [[nodiscard]] StoredScriptStatus run(Tread::Status storageStatus) {
        StoredSource source = readStoredSource(storageStatus);
        StoredScriptStatus status = runStoredScript(source);
        if (!isStoredScriptRunning(status)) {
            runner.run(builtInSource.data(), builtInSource.size(),
                builtInName);
        }

        report(status, source.status);

        return status;
    }

    static bool isStoredScriptRunning(StoredScriptStatus status) {
        return status == StoredScriptStatus::RUNNING ||
            status == StoredScriptStatus::RUNNING_OLDER;
    }

    [[nodiscard]] StoredSource readStoredSource(Tread::Status storageStatus) {
        if (storageStatus != Tread::Status::Success) {
            return {std::nullopt, storageStatus};
        }

        return storedScript->readSource();
    }

    [[nodiscard]] StoredScriptStatus runStoredScript(
        const StoredSource& source) {
        if (!source.value && storedScript->hasDamagedNewerScript()) {
            return StoredScriptStatus::DAMAGED;
        }

        if (isNoScriptStored(source)) {
            return StoredScriptStatus::ABSENT;
        }

        if (!source.value) {
            return StoredScriptStatus::UNREADABLE;
        }

        if (!runner.run(source.value->data(), source.value->size(),
            STORED_SCRIPT_NAME)) {
            return StoredScriptStatus::FAILED_TO_LOAD;
        }

        if (storedScript->hasDamagedNewerScript()) {
            return StoredScriptStatus::RUNNING_OLDER;
        }

        return StoredScriptStatus::RUNNING;
    }

    static bool isNoScriptStored(const StoredSource& source) {
        return !source.value && (source.status == Tread::Status::Success ||
            source.status == Tread::Status::NoData);
    }

    void report(StoredScriptStatus status, Tread::Status storageStatus) {
        switch (status) {
            case StoredScriptStatus::UNREADABLE: {
                char message[128];
                snprintf(message, sizeof(message), "Couldn't read the script "
                    "partition (status %d). Using the built-in script "
                    "instead.\r\n", (int) storageStatus);
                writeToConsole(message);
                break;
            }
            case StoredScriptStatus::FAILED_TO_LOAD:
                writeToConsole("The stored script failed to load. Using the "
                    "built-in script instead.\r\n");
                break;
            case StoredScriptStatus::DAMAGED:
                writeToConsole("The stored script is damaged. Using the "
                    "built-in script instead.\r\n");
                break;
            case StoredScriptStatus::RUNNING_OLDER:
                writeToConsole("The newest stored script is damaged, so an "
                    "older one is running.\r\n");
                break;
            case StoredScriptStatus::RUNNING:
            case StoredScriptStatus::ABSENT:
                break;
        }
    }

    void writeToConsole(const char* text) {
        console.write(text, strlen(text));
    }
};
