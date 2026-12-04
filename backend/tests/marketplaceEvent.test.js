import test from "node:test";
import assert from "node:assert/strict";
import { createMarketplaceEvent } from "../src/models/marketplaceEvent.js";

test("missing amount defaults to null", () => {
    const event = createMarketplaceEvent({
        id: "evt-001",
        platform: "vinted",
        type: "message",
        timestamp: "2026-12-03T14:00:00Z"
    });

    assert.equal(event.amount, null);
});

test("missing itemName defaults to null", () => {
    const event = createMarketplaceEvent({
        id: "evt-002",
        platform: "poshmark",
        type: "message",
        timestamp: "2026-12-03T14:00:00Z"
    });
    assert.equal(event.itemName, null);
});

test("missing currency defaults to null", () => {
    const event = createMarketplaceEvent({
        id: "evt-003",
        platform: "depop",
        type: "message",
        timestamp: "2026-12-03T14:00:00Z"
    });
    assert.equal(event.currency, null);
});