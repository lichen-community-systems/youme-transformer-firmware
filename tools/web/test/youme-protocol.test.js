// Copyright 2026 Lichen Community Systems Worker Cooperative Canada
// SPDX-License-Identifier: BSD-3-Clause

import { test } from "node:test";
import assert from "node:assert/strict";
import {
    buildMessage, Command, crc32, pack, readMessage, ScriptUpload, Status, unpack
} from "../site/youme-protocol.js";

const SOURCE = new TextEncoder().encode("var a;");

test("pack puts each group of up to 7 bytes after a header byte", () => {
    assert.deepEqual(
        pack(Uint8Array.of(0x80, 0x01, 0xFF, 0x7F, 0x00, 0x81, 0x40, 0x88, 0x09)),
        Uint8Array.of(0x25, 0x00, 0x01, 0x7F, 0x7F, 0x00, 0x01, 0x40, 0x01, 0x08, 0x09));
    assert.deepEqual(pack(Uint8Array.of(0x06, 0x00, 0x00, 0x00)),
        Uint8Array.of(0x00, 0x06, 0x00, 0x00, 0x00));
});

test("unpack restores packed bytes", () => {
    assert.deepEqual(
        unpack(Uint8Array.of(0x25, 0x00, 0x01, 0x7F, 0x7F, 0x00, 0x01, 0x40, 0x01, 0x08, 0x09)),
        Uint8Array.of(0x80, 0x01, 0xFF, 0x7F, 0x00, 0x81, 0x40, 0x88, 0x09));
});

test("unpack rejects 8-bit bytes and groups without bytes", () => {
    assert.equal(unpack(Uint8Array.of(0x00, 0x80)), null);
    assert.equal(
        unpack(Uint8Array.of(0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x00)),
        null);
});

test("crc32 matches zlib", () => {
    const encoder = new TextEncoder();
    assert.equal(crc32(encoder.encode("123456789")), 0xCBF43926);
    assert.equal(crc32(encoder.encode("var a;")), 0xFC7D8CB7);
    assert.equal(crc32(new Uint8Array()), 0);
});

test("buildMessage wraps a command and its packed payload", () => {
    assert.deepEqual(
        buildMessage(Command.DATA, new TextEncoder().encode("var a;")),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x76, 0x61, 0x72, 0x20, 0x61, 0x3B, 0xF7));
});

test("readMessage returns a message's command and unpacked payload", () => {
    assert.deepEqual(
        readMessage(Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0xF7)),
        {command: Command.END, payload: Uint8Array.of(0x00)});
});

test("readMessage rejects messages that the board didn't send", () => {
    const forAnotherDevice = Uint8Array.of(0xF0, 0x7D, 0x01, 0x02, 0x03, 0x04, 0xF7);
    const otherVersion = Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x02, 0x03, 0x00, 0x00, 0xF7);
    const incomplete = Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00);
    const invalidPayload = Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0xF7);
    const noteOn = Uint8Array.of(0x90, 0x3C, 0x40);

    for (const message of [forAnotherDevice, otherVersion, incomplete, invalidPayload, noteOn]) {
        assert.equal(readMessage(message), null);
    }
});

test("ScriptUpload sends the length, the source, and its checksum", () => {
    const upload = new ScriptUpload(SOURCE);

    assert.deepEqual(upload.nextRequest(),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x06, 0x00, 0x00, 0x00, 0xF7));
    assert.deepEqual(upload.nextRequest(),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x76, 0x61, 0x72, 0x20, 0x61, 0x3B, 0xF7));
    assert.deepEqual(upload.nextRequest(),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x0B, 0x37, 0x0C, 0x7D, 0x7C, 0xF7));
    assert.equal(upload.nextRequest(), null);
});

test("ScriptUpload sends the source in data requests of up to 256 bytes", () => {
    const source = Uint8Array.from({length: 300}, (_, i) => 0x61 + i % 26);
    const upload = new ScriptUpload(source);
    upload.nextRequest();

    assert.deepEqual(readMessage(upload.nextRequest()),
        {command: Command.DATA, payload: source.subarray(0, 256)});
    assert.deepEqual(readMessage(upload.nextRequest()),
        {command: Command.DATA, payload: source.subarray(256)});
});

test("ScriptUpload sends no data for an empty source", () => {
    const upload = new ScriptUpload(new Uint8Array());

    assert.deepEqual(upload.nextRequest(),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF7));
    assert.deepEqual(upload.nextRequest(),
        Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF7));
    assert.equal(upload.nextRequest(), null);
});

test("ScriptUpload reads the status of the reply to its last request", () => {
    const upload = new ScriptUpload(SOURCE);
    upload.nextRequest();

    assert.equal(
        upload.statusOf(Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0x00, 0x03, 0xF7)),
        Status.TOO_LARGE);
});

test("ScriptUpload ignores messages that don't reply to its last request", () => {
    const upload = new ScriptUpload(SOURCE);
    upload.nextRequest();
    const replyToData = Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x02, 0x00, 0x00, 0xF7);
    const withoutStatus = Uint8Array.of(0xF0, 0x7D, 0x59, 0x4D, 0x01, 0x01, 0xF7);
    const noteOn = Uint8Array.of(0x90, 0x3C, 0x40);

    for (const message of [replyToData, withoutStatus, noteOn]) {
        assert.equal(upload.statusOf(message), null);
    }
});
