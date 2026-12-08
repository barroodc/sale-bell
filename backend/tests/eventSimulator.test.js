import test from "node:test";
import assert from "node:assert/strict";
import { mockEvents } from "../fixtures/mockEvents.js";
import { simulateMarketplaceEvents } from "../src/services/eventSimulator.js";

test("separates valid and invalid events", () => {
    const result = simulateMarketplaceEvents(mockEvents);

    assert.equal(result.validEvents.length, 5);
    assert.equal(result.invalidEvents.length, 1);
});

test("handles an empty array", () => {
    const result = simulateMarketplaceEvents([]);

    assert.deepEqual(result.validEvents, []);
    assert.deepEqual(result.invalidEvents, []);
});

test("standardizes missing optional properties", () => {
    const result = simulateMarketplaceEvents([
        {
            id: "evt-test",
            platform: "vinted",
            type: "message",
            timestamp: "2026-12-03T14:00:00Z"
        }
    ]);

    assert.equal(result.validEvents.length, 1);
    assert.equal(result.validEvents[0].itemName, null);
    assert.equal(result.validEvents[0].amount, null);
    assert.equal(result.validEvents[0].currency, null);
});