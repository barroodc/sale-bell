import test from "node:test";
import assert from "node:assert/strict";
import { removeDuplicateEvents } from "../src/services/eventDeduplicator.js";

const event = {
    id: "evt-001",
    platform: "poshmark",
    type: "sale",
    itemName: "Vintage Denim Jacket",
    amount: 45,
    currency: "USD",
    timestamp: "2026-12-03T14:00:00Z"
};

const differentPlatformEvent = {
    ...event,
    platform: "depop"
};

test("detects a duplicate event", () => {
    const result = removeDuplicateEvents([event, event]);

    assert.equal(result.uniqueEvents.length, 1);
    assert.equal(result.duplicateEvents.length, 1);
});

test("empty array", () => {
    const result = removeDuplicateEvents([]);

    assert.equal(result.uniqueEvents.length, 0);
    assert.equal(result.duplicateEvents.length, 0);
});

test("array containing one event", () => {
    const result = removeDuplicateEvents([event]);

    assert.equal(result.uniqueEvents.length, 1);
    assert.equal(result.duplicateEvents.length, 0);
});

test("two events with the same ID but different platforms", () => {
    const result = removeDuplicateEvents([event, differentPlatformEvent]);

    assert.equal(result.uniqueEvents.length, 2);
    assert.equal(result.duplicateEvents.length, 0);
});