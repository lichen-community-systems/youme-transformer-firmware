// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

export const GROUP_SIZE = 7;
const CRC32_POLYNOMIAL = 0xEDB88320;
const START_OF_EXCLUSIVE = 0xF0;
const END_OF_EXCLUSIVE = 0xF7;
const HEADER = [START_OF_EXCLUSIVE, 0x7D, 0x59, 0x4D, 0x01];
export const MAX_PAYLOAD_SIZE = 256;

export const Status = Object.freeze({
    SUCCESS: 0x00,
    UNSUPPORTED: 0x01,
    OUT_OF_ORDER: 0x02,
    TOO_LARGE: 0x03,
    CHECKSUM_MISMATCH: 0x04,
    LOAD_FAILED: 0x05,
    WRITE_FAILED: 0x06
});

const Stage = Object.freeze({
    BEGIN: "begin",
    DATA: "data",
    END: "end",
    DONE: "done"
});

export const Command = Object.freeze({
    BEGIN: 0x01,
    DATA: 0x02,
    END: 0x03
});

export const COMMAND_NAMES = Object.freeze({
    [Command.BEGIN]: "begin",
    [Command.DATA]: "data",
    [Command.END]: "end"
});

export function pack(bytes) {
    const packed = [];
    for (let start = 0; start < bytes.length; start += GROUP_SIZE) {
        const group = bytes.subarray(start, start + GROUP_SIZE);
        let header = 0;
        group.forEach((byte, i) => {
            header |= (byte >> 7) << i;
        });
        packed.push(header, ...Array.from(group, (byte) => byte & 0x7F));
    }

    return Uint8Array.from(packed);
}

export function unpack(packed) {
    if (packed.some((byte) => byte > 0x7F)) {
        return null;
    }

    const bytes = [];
    for (let start = 0; start < packed.length; start += GROUP_SIZE + 1) {
        const header = packed[start];
        const group = packed.subarray(start + 1, start + 1 + GROUP_SIZE);
        if (group.length === 0) {
            return null;
        }

        group.forEach((byte, i) => {
            bytes.push(byte | (((header >> i) & 1) << 7));
        });
    }

    return Uint8Array.from(bytes);
}

export function crc32(bytes) {
    let crc = 0xFFFFFFFF;
    for (const byte of bytes) {
        crc ^= byte;
        for (let bit = 0; bit < 8; bit++) {
            crc = (crc >>> 1) ^ (crc & 1 ? CRC32_POLYNOMIAL : 0);
        }
    }

    return (crc ^ 0xFFFFFFFF) >>> 0;
}

export function buildMessage(command, payload) {
    return Uint8Array.of(...HEADER, command, ...pack(payload), END_OF_EXCLUSIVE);
}

export function readMessage(message) {
    if (!isFromYouMe(message)) {
        return null;
    }

    const payload = unpack(message.subarray(HEADER.length + 1, message.length - 1));
    return payload ? {command: message[HEADER.length], payload} : null;
}

function isFromYouMe(message) {
    return message.length >= HEADER.length + 2 &&
        message[message.length - 1] === END_OF_EXCLUSIVE &&
        HEADER.every((byte, i) => message[i] === byte);
}

export function uint32Bytes(value) {
    return Uint8Array.of(value & 0xFF, (value >>> 8) & 0xFF,
        (value >>> 16) & 0xFF, (value >>> 24) & 0xFF);
}

export class ScriptUpload {
    constructor(source) {
        this.source = source;
        this.stage = Stage.BEGIN;
        this.numSourceBytesSent = 0;
        this.lastCommand = null;
    }

    nextRequest() {
        switch (this.stage) {
            case Stage.BEGIN:
                this.stage = this.source.length > 0 ? Stage.DATA : Stage.END;
                this.lastCommand = Command.BEGIN;
                return buildMessage(Command.BEGIN, uint32Bytes(this.source.length));
            case Stage.DATA:
                this.lastCommand = Command.DATA;
                return this.extractData();
            case Stage.END:
                this.stage = Stage.DONE;
                this.lastCommand = Command.END;
                return buildMessage(Command.END, uint32Bytes(crc32(this.source)));
            default:
                return null;
        }
    }

    extractData() {
        const data = this.source.subarray(this.numSourceBytesSent,
            this.numSourceBytesSent + MAX_PAYLOAD_SIZE);
        this.numSourceBytesSent += data.length;
        if (this.numSourceBytesSent === this.source.length) {
            this.stage = Stage.END;
        }

        return buildMessage(Command.DATA, data);
    }

    statusOf(reply) {
        const message = readMessage(reply);
        if (!message || message.command !== this.lastCommand ||
            message.payload.length !== 1) {
            return null;
        }

        return message.payload[0];
    }
}
