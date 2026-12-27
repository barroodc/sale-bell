import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";
import { emailToMarketplaceEvent } from "../src/services/emailEventConverter.js";
import { validateMarketplaceEvent } from "../src/services/eventValidator.js";

// Synthetic examples mirror notification layouts, never customer data.
const date = "2026-12-25T14:00:00.000Z";
const samples = [
    ["poshmark", "sale", "Rose Dress", 24, "notice@poshmark.com",
        '"Rose Dress" just sold to @buyer on Poshmark!',
        'Great news - you just sold "Rose Dress" on Poshmark.\nItem Price\nRose Dress $24.00\nSize: M\nYour Earnings (minus fee and taxes) $19.20'],
    ["poshmark", "sale", "Blue Vest", 45.50, "notice@poshmark.com",
        '"Blue Vest" just sold to @buyer on Poshmark!',
        'You just sold "Blue Vest" on Poshmark.\nItem Price Blue Vest $45.50\nYour Earnings $36.40'],
    ["poshmark", "offer", "Silk Top", 40, "notice@poshmark.com",
        "New buyer offer on Silk Top from @buyer",
        "You have a new buyer offer!\n@buyer made a new buyer offer on Silk Top.\nListing Price $65\nNew Offer $40\nYour Earnings $32"],
    ["poshmark", "offer", "Velvet Blouse", 16, "notice@poshmark.com",
        "New buyer offer on Velvet Blouse from @buyer2",
        "You have a new buyer offer!\nListing Price $35\nNew Offer $16\nYour Earnings $12.80"],
    ["poshmark", "offer", "Floral Top", 9, "notice@poshmark.com",
        "New buyer counteroffer on Floral Top from @buyer",
        "You have a new buyer counteroffer!\nListing Price $15\nNew Offer $9\nYour Earnings $6.05"],
    ["poshmark", "offer", "Knit Vest", 10, "notice@poshmark.com",
        'New counteroffer on your "Knit Vest" from @buyer',
        '@buyer made a counteroffer on your "Knit Vest" in response to your offer.\nListing Price: $22\nNew Offer: $10\nYour Earnings: $7.05'],
    ["poshmark", "message", "Black Dress", null, "notice@poshmark.com",
        "New message from @buyer",
        "Order Number test\nHi example,\n@buyer has sent you a message about your recent sale Black Dress."],
    ["depop", "sale", "Depop item", 13, "notice@alerts.depop.com",
        "Your USPS shipping label and sale confirmation for @buyer.",
        "You’ve made a sale!\nNow it’s time to ship.\nPleated skirt $13.00\nPayment details\nItem price $13.00\nPayment processing fee -$0.99\nWhat you’ll receive $12.01"],
    ["depop", "sale", "Delicate Floral Top", 6, "notice@alerts.depop.com",
        "You've made a sale on Depop! Here's your USPS shipping label for @buyer",
        "You've made a sale!\nSale details\nDelicate Floral Top $6.00\nSize: S\nPayment details\nItem price $6.00\nPayment processing fee -$0.70\nWhat you'll receive $5.30"],
    ["depop", "offer", "Depop item", 21.60, "notice@alerts.depop.com",
        "You've got an offer",
        "You've got an offer\nHey @seller,\n@buyer just made you an offer of $21.60"],
    ["depop", "offer", "Depop item", 42.50, "notice@alerts.depop.com",
        "You have an offer",
        "You’ve got an offer\n@buyer just made you an offer of $42.50."],
    ["depop", "offer", "Depop item", 40, "notice@alerts.depop.com",
        "@buyer has sent you a counter offer",
        "What's your move?\n@buyer just sent you a new offer of $40\nYou have 24 hours to accept, counter or decline."],
    ["depop", "offer", "Depop item", 15, "notice@alerts.depop.com",
        "@seller has sent you a counter offer",
        "Make it yours\n@seller has sent you a counter offer of $15.\nBuy it or make a counter offer within 24 hours."],
    ["vinted", "sale", "Pink Skirt", 22.50, "notice@vinted.com",
        "You sold an item on Vinted",
        "Hello seller,\nbuyer has bought\nPink Skirt\n$22.50\nWe will transfer the buyer's payment to your Vinted Wallet once the order is completed."],
    ["vinted", "sale", "Blue Bustier", 65, "notice@vinted.com",
        "You sold an item on Vinted",
        "buyer has bought Blue Bustier $65.00\nWe will transfer the buyer's payment to your Vinted Wallet after completion."],
    ["vinted", "offer", "Brown Sweater", 4, "notice@vinted.com",
        "A new offer",
        "buyer just offered to buy Brown Sweater for a lower price.\nNew offer:\n$4.00 instead of $5.00"],
    ["vinted", "offer", "Cozy Sweater", 13.60, "notice@vinted.com",
        "New offer",
        "buyer just offered to buy Cozy Sweater for a lower price.\n$13.60\nNew offer: $13.60 instead of $17.00"],
    ["vinted", "message", "Marketplace message", null, "notice@vinted.com",
        "You have a new message",
        "Subject:\nprivate message omitted\nYou've received a message from support_vinted.\nView and reply"],
    ["ebay", "sale", "Red Tunic...", 14, "notice@ebay.com",
        "You made the sale for Red Tunic...",
        "Great news—your item has sold!\nRed Tunic\nSold: $14.00\nShipping: $5.93\nOrder: TEST"],
    ["ebay", "sale", "Woven Tank...", 9.50, "notice@ebay.com",
        "You made the sale for Woven Tank...",
        "Great news—your item has sold!\nSold: $9.50\nShipping: $6.45"],
    ["ebay", "offer", "White Handbag...", 28, "notice@ebay.com",
        "You have a new offer: $28.00 for White Handbag... (123456789)",
        "Good news, you’ve got an offer!\nOffer: $28.00\nBuy It Now: $30.00\nOffer: $28.00"],
    ["ebay", "offer", "Striped Shirt...", 23, "notice@ebay.com",
        "You have a new offer: $23.00 for Striped Shirt... (123456789)",
        "Offer: $23.00\nBuy It Now: $25.00\nOffer: $23.00"],
    ["ebay", "offer", "Polka Dot Top...", 5, "notice@ebay.com",
        "Counteroffer received: for (123456789), Buyer made a counteroffer: $5.00 for Polka Dot Top... (123456789)",
        "Counteroffer: $5.00\nBuy It Now: $22.00\nCounteroffer: $5.00"],
    ["ebay", "message", "Marketplace message", null, "notice@ebay.com",
        "Return 123456789: You have a message",
        "You received a message\nBuyer sent you a message about their return request:\nprivate message omitted"],
    ["ebay", "message", "Hawaiian Shirt", null, "notice@members.ebay.com",
        "buyer sent a message about Hawaiian Shirt #123456789",
        "New message from: buyer\nprivate message omitted"],
];

function sampleEmail(sample, index = 0) {
    return { id: "test-real-" + index, from: sample[4], subject: sample[5],
        body: sample[6], receivedAt: date };
}

for (const [i, sample] of samples.entries()) {
    const [platform, type, itemName, amount] = sample;
    test("real format " + (i + 1) + ": " + platform + " " + type, () => {
        const event = emailToMarketplaceEvent(sampleEmail(sample, i));
        assert.deepEqual(event, { id: "email-test-real-" + i, platform, type, itemName,
            amount, currency: amount === null ? null : "USD", timestamp: date,
            source: "marketplace-email" });
        assert.equal(validateMarketplaceEvent(event), true);
    });
}

test("trusted forward uses original marketplace and original notification date", () => {
    const email = sampleEmail(samples[0]);
    email.body = "Begin forwarded message:\nFrom: Poshmark <notice@poshmark.com>\n" +
        "Date: December 20, 2026 at 10:30:00 AM EST\nTo: test@example.invalid\n" +
        "Subject: " + email.subject + "\n\n" + email.body;
    email.subject = "Fwd: " + email.subject;
    email.from = "forwarder@example.invalid";
    assert.equal(emailToMarketplaceEvent(email), null);
    email.trustedForwarder = true;
    const event = emailToMarketplaceEvent(email);
    assert.equal(event.timestamp, "2026-12-20T15:30:00.000Z");
    assert.equal(event.amount, 24);
});

test("rejects lookalike sender domain and arbitrary quoted notification", () => {
    const email = sampleEmail(samples[0]);
    for (const from of ["notice@poshmark.com.evil.invalid", "notice@fakeposhmark.com",
        "Poshmark <notice@unknown.invalid>", null]) {
        assert.equal(emailToMarketplaceEvent({ ...email, from }), null);
    }
});

test("rejects unrecognized email and purchase confirmation", () => {
    const email = sampleEmail(samples[0]);
    assert.equal(emailToMarketplaceEvent({ ...email, subject: "Your purchase confirmation" }), null);
    assert.equal(emailToMarketplaceEvent({ ...email, subject: "Your listing has a like" }), null);
});

test("rejects missing or conflicting item prices, never uses earnings", () => {
    const email = sampleEmail(samples[0]);
    assert.equal(emailToMarketplaceEvent({ ...email, body: email.body.replace("$24.00", "") }), null);
    const depop = sampleEmail(samples[8]);
    assert.equal(emailToMarketplaceEvent({ ...depop, body: depop.body + "\nItem price $15.00" }), null);
    const ebay = sampleEmail(samples[20]);
    assert.equal(emailToMarketplaceEvent({ ...ebay, body: ebay.body.replaceAll("$28.00", "$25.00") }), null);
});

test("rejects explicit non-USD and malformed price", () => {
    const email = sampleEmail(samples[18]);
    for (const value of ["C$14.00", "$14.00 CAD", "$14.0", "-$14.00", "€14.00"]) {
        assert.equal(emailToMarketplaceEvent({ ...email, body: email.body.replace("$14.00", value) }), null);
    }
});

test("Depop app messages are not guessed from email body", () => {
    const email = sampleEmail(samples[7]);
    assert.equal(emailToMarketplaceEvent({ ...email, subject: "New message", body: "You got a message!" }), null);
});

test("message event does not copy the private message preview", () => {
    const event = emailToMarketplaceEvent(sampleEmail(samples[17]));
    assert.equal(event.amount, null);
    assert.equal(event.currency, null);
    assert.equal(event.itemName, "Marketplace message");
    assert.equal(JSON.stringify(event).includes("private message omitted"), false);
});

test("Apps Script parser and converter match Node implementation on every sample", () => {
    const context = vm.createContext({});
    for (const f of ["emailParser.gs", "emailEventConverter.gs", "eventValidator.gs"]) {
        vm.runInContext(fs.readFileSync(new URL("../apps-script/" + f, import.meta.url), "utf8"), context);
    }
    for (const [i, sample] of samples.entries()) {
        const email = sampleEmail(sample, i);
        const result = context.emailToMarketplaceEvent(email);
        assert.deepEqual(JSON.parse(JSON.stringify(result)), emailToMarketplaceEvent(email));
        assert.equal(context.validateMarketplaceEvent(result), true);
    }
});

// Sanitized reproduction of the Poshmark order-summary layout.
const orderTitle = "Sample Orange and Brown Blouse Women's S";
const orderRow = orderTitle + " Size: S $13.00";
const orderEmail = {
    id: "order-summary", from: "notice@poshmark.com",
    subject: orderTitle + " just sold to @buyer on Poshmark!",
    receivedAt: date,
    body: "You just sold " + orderTitle + " on Poshmark. Please package your sale. " +
        "Order Date December 22, 2026 Tracking Number 123456789 " + orderRow +
        " Your Earnings (minus fee and taxes) $10.05 Tax $1.04"
};

test("Poshmark recognizes unquoted subject and unlabeled merchandise price", () => {
    const ctx = vm.createContext({});
    vm.runInContext(fs.readFileSync(new URL("../apps-script/emailParser.gs", import.meta.url), "utf8"), ctx);
    for (const row of [orderRow, orderTitle + " $13.00 Size: S", orderTitle + " $13.00"]) {
        const email = {...orderEmail, body: orderEmail.body.replace(orderRow, row)};
        const event = emailToMarketplaceEvent(email);
        assert.equal(event.amount, 13);
        assert.equal(event.itemName, orderTitle);
        assert.equal(event.timestamp, date);
        assert.equal(ctx.parseMarketplaceNotification(email).amount, 13);
    }
});

test("Poshmark unlabeled price refuses missing, ambiguous, foreign and negative amounts", () => {
    for (const row of [
        orderTitle + " Size: S",
        orderTitle + " Size: S $13.00 $15.00",
        orderTitle + " Size: S C$13.00",
        orderTitle + " Size: S $13.00 CAD",
        orderTitle + " Size: S -$13.00",
        orderTitle + " Size: S - $13.00",
        "Different Blouse Size: S $13.00",
        orderTitle + " Size: S $13.0"
    ]) {
        assert.equal(emailToMarketplaceEvent({...orderEmail,
            body: orderEmail.body.replace(orderRow, row)}), null, row);
    }
    assert.equal(emailToMarketplaceEvent({...orderEmail, body: orderEmail.body.replace("Order Date", "Ship Date")}), null);
    assert.equal(emailToMarketplaceEvent({...orderEmail, body: orderEmail.body.replace("Your Earnings", "Payment")}), null);
    assert.equal(emailToMarketplaceEvent({...orderEmail, subject: "Your purchase confirmation"}), null);
    assert.equal(emailToMarketplaceEvent({...orderEmail, from: "notice@fakeposhmark.com"}), null);
});
