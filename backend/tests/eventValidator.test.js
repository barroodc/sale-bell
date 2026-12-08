import test from "node:test";
import assert from "node:assert/strict";
import { validateMarketplaceEvent } from "../src/services/eventValidator.js";

const validEvent = {
    id: "evt-001",
    platform: "poshmark",
    type: "sale",
    itemName: "Vintage Denim Jacket",
    amount: 45,
    currency: "USD",
    timestamp: "2026-12-03T14:00:00Z"
};

const invalidEvent = {
    ...validEvent,
    platform: "amazon"
};

const negativeAmount = {
    ...validEvent,
    amount: -50
};

const amountIsZero = {
    ...validEvent,
    amount: 0
};

const idIsAnEmptyString = {
    ...validEvent,
    id: ""
};

const timeStampIsANumber = {
    ...validEvent,
    timestamp: 1796306400000
}


test("accepts events from all supported platforms", () => {
    const platforms = ["poshmark", "depop", "vinted", "ebay"];

    for (const platform of platforms) {
        const eventWithPlatform = {
            ...validEvent,
            platform
        };

        const result = validateMarketplaceEvent(eventWithPlatform);

        assert.equal(result, true, `Failed to validate platform: ${platform}`);
    }


});

test("rejects an unsupported platform", () => {
    const result = validateMarketplaceEvent(invalidEvent);

    assert.equal(result, false);
});

test("rejects a negative amount", () => {
    const result = validateMarketplaceEvent(negativeAmount);

    assert.equal(result, false);
});

test("accepts 0 as an amount", () => {
    const result = validateMarketplaceEvent(amountIsZero);

    assert.equal(result, true);
});

test("rejects an empty string in the id field", () => {
    const result = validateMarketplaceEvent(idIsAnEmptyString);

    assert.equal(result, false);
});

test("timestamp is a number", () => {
    const result = validateMarketplaceEvent(timeStampIsANumber);

    assert.equal(result, false);
});

test("entire event is null", () => {
    const result = validateMarketplaceEvent(null);

    assert.equal(result, false);
});