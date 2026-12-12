// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#include <chrono> // milliseconds, steady_clock
#include <cstddef> // size_t
#include <cstdint> // uint8_t
#include <cstdio> // fprintf, fputs, printf, stderr
#include <fstream> // ifstream
#include <ios> // ios
#include <iterator> // istreambuf_iterator
#include <optional> // optional, nullopt
#include <string> // string
#include <thread> // sleep_for
#include <vector> // vector
#include "RtMidi.h"
#include "load-options.h"
#include "script-protocol.h"
#include "script-upload.h"

constexpr std::chrono::milliseconds REPLY_TIMEOUT{5000};
constexpr std::chrono::milliseconds POLL_INTERVAL{1};
constexpr char USAGE[] =
    "Usage: load-youme-script.sh [--port NAME] SCRIPT\n"
    "       load-youme-script.sh [--port NAME] --clear\n";

static std::optional<std::string> readSource(const Options& options) {
    if (options.clear) {
        return std::string();
    }

    std::ifstream file(*options.scriptPath, std::ios::binary);
    if (!file) {
        fprintf(stderr, "Couldn't open %s.\n", options.scriptPath->c_str());
        return std::nullopt;
    }

    return std::string(std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>());
}

static std::optional<unsigned int> findPort(RtMidi& midi,
    const std::string& name) {
    std::vector<unsigned int> matches;
    for (unsigned int i = 0; i < midi.getPortCount(); i++) {
        if (midi.getPortName(i).find(name) != std::string::npos) {
            matches.push_back(i);
        }
    }

    if (matches.size() == 1) {
        return matches[0];
    }

    if (matches.empty()) {
        fprintf(stderr, "No MIDI port's name contains \"%s\".\n",
            name.c_str());
    } else {
        fprintf(stderr, "More than one MIDI port's name contains \"%s\". "
            "Choose one with --port:\n", name.c_str());
        for (unsigned int port : matches) {
            fprintf(stderr, "  %s\n", midi.getPortName(port).c_str());
        }
    }

    return std::nullopt;
}

static const char* commandName(uint8_t command) {
    switch (command) {
        case ScriptProtocol::BEGIN:
            return "begin";
        case ScriptProtocol::DATA:
            return "data";
        case ScriptProtocol::END:
            return "end";
    }

    return "request";
}

static const char* statusName(uint8_t status) {
    switch (status) {
        case ScriptProtocol::SUCCESS:
            return "success";
        case ScriptProtocol::UNSUPPORTED:
            return "unsupported version, command, or payload";
        case ScriptProtocol::OUT_OF_ORDER:
            return "request out of order";
        case ScriptProtocol::TOO_LARGE:
            return "script too large";
        case ScriptProtocol::CHECKSUM_MISMATCH:
            return "checksum mismatch";
        case ScriptProtocol::LOAD_FAILED:
            return "script failed to load";
        case ScriptProtocol::WRITE_FAILED:
            return "flash write failed";
    }

    return "unknown status";
}

static std::optional<uint8_t> waitForStatus(RtMidiIn& input,
    const ScriptUpload& upload) {
    std::chrono::steady_clock::time_point deadline =
        std::chrono::steady_clock::now() + REPLY_TIMEOUT;
    std::vector<unsigned char> message;
    while (std::chrono::steady_clock::now() < deadline) {
        input.getMessage(&message);
        if (message.empty()) {
            std::this_thread::sleep_for(POLL_INTERVAL);
            continue;
        }

        std::optional<uint8_t> status =
            upload.statusOf(message.data(), message.size());
        if (status) {
            return status;
        }
    }

    return std::nullopt;
}

static bool sendRequests(ScriptUpload& upload, RtMidiOut& output,
    RtMidiIn& input) {
    uint8_t request[ScriptProtocol::MAX_MESSAGE_SIZE];
    while (size_t size = upload.nextRequest(request)) {
        output.sendMessage(request, size);
        std::optional<uint8_t> status = waitForStatus(input, upload);
        if (!status) {
            fprintf(stderr, "%s: no reply\n", commandName(upload.lastCommand));
            return false;
        }

        printf("%s: %s\n", commandName(upload.lastCommand),
            statusName(*status));
        if (*status != ScriptProtocol::SUCCESS) {
            return false;
        }
    }

    return true;
}

// Prevent RtMidi's default behaviour of connecting to JACK
// when no other API has ports.
static RtMidi::Api platformApi() {
    std::vector<RtMidi::Api> apis;
    RtMidi::getCompiledApi(apis);
    for (RtMidi::Api api : apis) {
        if (api != RtMidi::UNIX_JACK && api != RtMidi::RTMIDI_DUMMY) {
            return api;
        }
    }

    return RtMidi::UNSPECIFIED;
}

static bool sendScript(const Options& options, const std::string& source) {
    RtMidiIn input(platformApi());
    std::optional<unsigned int> inputPort = findPort(input, options.portName);
    if (!inputPort) {
        return false;
    }

    RtMidiOut output(platformApi());
    std::optional<unsigned int> outputPort = findPort(output, options.portName);
    if (!outputPort) {
        return false;
    }

    input.openPort(*inputPort);
    input.ignoreTypes(false, true, true);
    output.openPort(*outputPort);

    ScriptUpload upload;
    upload.init(reinterpret_cast<const uint8_t*>(source.data()), source.size());
    return sendRequests(upload, output, input);
}

int main(int argc, char** argv) {
    std::optional<Options> options = parseOptions(argc, argv);
    if (!options) {
        fputs(USAGE, stderr);
        return 2;
    }

    std::optional<std::string> source = readSource(*options);
    if (!source) {
        return 1;
    }

    try {
        return sendScript(*options, *source) ? 0 : 1;
    } catch (const RtMidiError& error) {
        fprintf(stderr, "%s\n", error.getMessage().c_str());
        return 1;
    }
}
