// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <string_view> // string_view
#include "pico.h"
#include "hardware/flash.h"
#include "built-in-script.h"
#include "clock.h"
#include "console.h"
#include "grouped-sector-flash-driver.hpp"
#include "js-engine.h"
#include "js-midi.h"
#include "js-stdlib.h"
#include "midi-stream.h"
#include "rp-pico-flash-driver.hpp"
#include "script-console.h"
#include "script-loader.h"
#include "script-outputs.h"
#include "script-partition-reader.h"
#include "script-partition-writer.h"
#include "script-runner.h"
#include "script-startup.h"
#include "stored-script.h"
#include "tread.hpp"
#include "utils/callback.hpp"

struct ScriptHost {
    static constexpr size_t HEAP_SIZE = 131072;
    static constexpr size_t SECTORS_PER_GROUP = 8;
    static constexpr size_t NUM_SECTORS = 2;

    using Flash = Tread::GroupedSectorFlashDriver<Tread::RPPicoFlashDriver,
        SECTORS_PER_GROUP>;

    static constexpr size_t START_SECTOR =
        PICO_FLASH_SIZE_BYTES / Flash::Geometry.sectorSize - NUM_SECTORS;

    using Storage = Tread::LeveledStorage<Flash, START_SECTOR, NUM_SECTORS>;

    static_assert(StoredScript::MAX_RECORD_SIZE == Storage::maxDataSize,
        "The stored script's buffer must match the largest record in the script partition.");

    JSEngine<HEAP_SIZE> engine;
    Tread::RPPicoFlashDriver flash;
    Flash groupedFlash;
    Storage storage;
    StoredScript storedScript;
    ScriptStartup startup;
    ScriptLoader loader;

    ScriptHost() = default;
    ScriptHost(const ScriptHost&) = delete;

    void init(Clock clock, Console& console, ScriptOutputs outputs,
        MidiStream replies) {
        ScriptConsole scriptConsole{utils::bind<&Console::write>(&console)};
        engine.init(clock, outputs, scriptConsole);
        flash.init();
        groupedFlash.init(&flash);
        storedScript.init(ScriptPartitionReader{
            utils::bind<&Storage::read>(&storage),
            utils::bind<&ScriptHost::hasDamagedNewerRecord>(this)});
        ScriptRunner runner{utils::bind<&ScriptHost::runScript>(this)};
        startup.init(storedScript, runner, scriptConsole,
            std::string_view(BUILT_IN_SCRIPT, sizeof(BUILT_IN_SCRIPT) - 1),
            BUILT_IN_SCRIPT_NAME);
        loader.init(storedScript,
            ScriptPartitionWriter{utils::bind<&Storage::write>(&storage)},
            runner, startup, replies);
    }

    [[nodiscard]] StoredScriptStatus start() {
        return startup.run(storage.init(&groupedFlash));
    }

    bool hasDamagedNewerRecord() const {
        return storage.state.hasDamagedNewerRecord;
    }

    [[nodiscard]] bool runScript(const char* source, size_t size,
        const char* name) {
        return !JS_IsException(engine.run(source, size, name));
    }

    void receiveMessage(const char* input, const uint8_t* message,
        size_t size) {
        double timeStamp =
            (double) engine.environment.clock.now() / 1000.0;
        JSValue args[] = {
            JSMidi::messageEvent(engine.ctx, message, size, timeStamp, input)
        };

        engine.applyFn("onMIDI", args);
    }
};
