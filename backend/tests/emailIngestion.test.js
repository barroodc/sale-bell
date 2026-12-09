import test from "node:test";
import assert from "node:assert/strict";
import { mockEmails } from "../fixtures/mockEmails.js";
import { parseEmailBody } from "../src/services/emailParser.js";
import { emailToMarketplaceEvent } from "../src/services/emailEventConverter.js";
import { validateMarketplaceEvent } from "../src/services/eventValidator.js";

test("extracts fields from an email body", () => {
    const result = parseEmailBody(mockEmails[0].body);

    assert.equal(result.marketplace, "eBay");
    assert.equal(result["sale price"], "$65.00");
    assert.equal(result.currency, "USD");
});

test("removes trailing whitespace", () => {
    const result = parseEmailBody(mockEmails[1].body);

    assert.equal(result.marketplace, "Poshmark");
});

test("rejects invalid email bodies", () => {
    for (const body of [null, undefined, 123, "", "   "]) {
        assert.equal(parseEmailBody(body), null);
    }
});

test("ignores malformed lines", () => {
    const result = parseEmailBody(
        "Marketplace: eBay\nInvalid line\n: Empty key"
    );

    assert.deepEqual(result, {
        marketplace: "eBay"
    });
});

test("preserves colons inside field values", () => {
    const result = parseEmailBody("Item: Jacket: Blue");

    assert.equal(result.item, "Jacket: Blue");
});

test("converts an email into a standardized event", () => {
    const result = emailToMarketplaceEvent(mockEmails[0]);

    assert.deepEqual(result, {
        id: "email-test-001",
        platform: "ebay",
        type: "sale",
        itemName: "Vintage Leather Jacket",
        amount: 65,
        currency: "USD",
        timestamp: mockEmails[0].receivedAt
    });
});

test("accepts supported marketplace emails", () => {
    for (const email of mockEmails.slice(0, 2)) {
        const event = emailToMarketplaceEvent(email);

        assert.equal(validateMarketplaceEvent(event), true);
    }
});

test("rejects unsupported marketplaces during validation", () => {
    const event = emailToMarketplaceEvent(mockEmails[2]);

    assert.equal(event.platform, "amazon");
    assert.equal(validateMarketplaceEvent(event), false);
});

test("rejects invalid email objects", () => {
    for (const email of [null, undefined, [], {}, 123]) {
        assert.equal(emailToMarketplaceEvent(email), null);
    }
});

test("rejects malformed sale prices", () => {
    const email = {
        ...mockEmails[0],
        body: mockEmails[0].body.replace("$65.00", "invalid")
    };

    assert.equal(emailToMarketplaceEvent(email), null);
});

test("rejects missing required fields", () => {
    const email = {
        ...mockEmails[0],
        body: mockEmails[0].body.replace("Currency: USD", "")
    };

    assert.equal(emailToMarketplaceEvent(email), null);
});