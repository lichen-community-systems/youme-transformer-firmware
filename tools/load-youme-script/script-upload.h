// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstddef> // size_t
#include <cstdint> // uint8_t, uint32_t
#include <optional> // optional, nullopt
#include "script-protocol.h"
#include "tread.hpp"
#include "utils/result.hpp"

struct ScriptUpload {
    enum class Stage {
        Begin,
        Data,
        End,
        Done
    };

    const uint8_t* source = nullptr;
    size_t sourceSize = 0;
    Stage stage = Stage::Begin;
    size_t numSourceBytesSent = 0;
    uint8_t lastCommand = 0;

    // The source must outlive the upload.
    void init(const uint8_t* scriptSource, size_t size) {
        source = scriptSource;
        sourceSize = size;
        stage = Stage::Begin;
        numSourceBytesSent = 0;
        lastCommand = 0;
    }

    // The message must have room for ScriptProtocol::MAX_MESSAGE_SIZE bytes.
    [[nodiscard]] size_t nextRequest(uint8_t* message) {
        switch (stage) {
            case Stage::Begin:
                stage = sourceSize > 0 ? Stage::Data : Stage::End;
                lastCommand = ScriptProtocol::BEGIN;
                return buildBegin(message);
            case Stage::Data:
                lastCommand = ScriptProtocol::DATA;
                return extractData(message);
            case Stage::End:
                stage = Stage::Done;
                lastCommand = ScriptProtocol::END;
                return buildEnd(message);
            case Stage::Done:
                break;
        }

        return 0;
    }

    size_t buildBegin(uint8_t* message) const {
        uint8_t length[4];
        ScriptProtocol::writeUint32((uint32_t) sourceSize, length);
        return ScriptProtocol::buildMessage(ScriptProtocol::BEGIN, length,
            sizeof(length), message);
    }

    [[nodiscard]] size_t extractData(uint8_t* message) {
        size_t size = sourceSize - numSourceBytesSent;
        if (size > ScriptProtocol::MAX_PAYLOAD_SIZE) {
            size = ScriptProtocol::MAX_PAYLOAD_SIZE;
        }

        size_t messageSize = ScriptProtocol::buildMessage(ScriptProtocol::DATA,
            source + numSourceBytesSent, size, message);
        numSourceBytesSent += size;
        if (numSourceBytesSent == sourceSize) {
            stage = Stage::End;
        }

        return messageSize;
    }

    size_t buildEnd(uint8_t* message) const {
        uint8_t checksum[4];
        ScriptProtocol::writeUint32(Tread::calculateCRC32(source, sourceSize),
            checksum);
        return ScriptProtocol::buildMessage(ScriptProtocol::END, checksum,
            sizeof(checksum), message);
    }

    std::optional<uint8_t> statusOf(const uint8_t* reply, size_t size) const {
        uint8_t payload[ScriptProtocol::MAX_PAYLOAD_SIZE];
        utils::Result<ScriptProtocol::Message, ScriptProtocol::ReadStatus>
            message = ScriptProtocol::readMessage(reply, size, payload);
        if (message.status != ScriptProtocol::ReadStatus::Ok ||
            message.value->command != lastCommand ||
            message.value->payloadSize != 1) {
            return std::nullopt;
        }

        return payload[0];
    }
};
