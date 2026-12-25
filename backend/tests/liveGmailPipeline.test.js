import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";
import crypto from "node:crypto";

const scripts = ["emailParser.gs", "emailEventConverter.gs", "eventValidator.gs", "Code.gs", "History.gs"];
const liveLabels = ["SaleBell-Live-Poshmark", "SaleBell-Live-Depop", "SaleBell-Live-Vinted", "SaleBell-Live-eBay"];
const sampleLabel = "SaleBell-Samples";
const historyLabel = "SaleBell-History";
const allLabels = [...liveLabels, sampleLabel, historyLabel];
const after = Date.now() - 60000;
const before = after - 60000;
const encode = value => Buffer.from(value).toString("base64url");
const saleSubject = "You made the sale for Sample Jacket";
const saleBody = "Great news—your item has sold!\nSold: $24.00\nShipping: $5.50";

function message(id, label, options = {}) {
    const time = options.time ?? after + 1000;
    return { id, internalDate: String(time), labelIds: [label], payload: {
        mimeType: options.mime || "text/plain",
        headers: [
            { name: "From", value: options.from || "notice@ebay.com" },
            { name: "Subject", value: options.subject || saleSubject },
            { name: "Date", value: new Date(options.sentAt ?? time).toUTCString() },
            ...(options.messageId ? [{ name: "Message-ID", value: options.messageId }] : [])
        ],
        body: { data: encode(options.body || saleBody) }
    } };
}

function mockedPipeline(initialMessages = [], initial = {}) {
    const props = {
        ADAFRUIT_IO_USERNAME: "synthetic-user",
        ADAFRUIT_IO_KEY: "synthetic-key",
        ADAFRUIT_IO_FEED_KEY: "sale-bell-events",
        ADAFRUIT_IO_LIVE_FEED_KEY: "sale-bell-live-events",
        ...initial
    };
    const store = {
        getProperty: key => props[key] ?? null,
        setProperty: (key, value) => { props[key] = value; },
        setProperties: values => { Object.assign(props, values); },
        deleteProperty: key => { delete props[key]; },
        getProperties: () => ({ ...props })
    };
    const calls = [];
    const messages = [...initialMessages];
    const logs = [];
    const queries = [];
    const sleeps = [];
    let httpStatus = 200;
    let held = false;
    const context = vm.createContext({
        console: { log: (...values) => logs.push(values.join(" ")) },
        LockService: { getScriptLock: () => ({
            tryLock: () => { if (held) return false; held = true; return true; },
            releaseLock: () => { held = false; }
        }) },
        PropertiesService: { getScriptProperties: () => store },
        Gmail: { Users: {
            Labels: { list: () => ({ labels: allLabels.map(name => ({ id: name, name })) }) },
            Messages: {
                list: (_user, params) => {
                    queries.push(params);
                    const rows = messages.filter(m => m.labelIds.includes(params.labelIds[0]))
                        .map(m => ({ id: m.id }));
                    const offset = Number(params.pageToken || 0);
                    const max = params.maxResults || 100;
                    return { messages: rows.slice(offset, offset + max),
                        nextPageToken: offset + max < rows.length ? String(offset + max) : undefined };
                },
                get: (_user, id) => messages.find(m => m.id === id),
                Attachments: { get: () => ({ data: encode(saleBody) }) }
            }
        } },
        Utilities: {
            base64DecodeWebSafe: text => [...Buffer.from(text, "base64url")],
            newBlob: bytes => ({ getDataAsString: () => Buffer.from(bytes).toString("utf8") }),
            DigestAlgorithm: { SHA_256: "sha256" },
            Charset: { UTF_8: "UTF-8" },
            computeDigest: (algorithm, value) => [...crypto.createHash(algorithm).update(value).digest()],
            sleep: ms => sleeps.push(ms)
        },
        UrlFetchApp: { fetch: (url, options) => {
            calls.push({ url, event: JSON.parse(JSON.parse(options.payload).value) });
            return { getResponseCode: () => httpStatus };
        } }
    });
    for (const file of scripts) {
        vm.runInContext(fs.readFileSync(new URL("../apps-script/" + file, import.meta.url), "utf8"), context);
    }
    return { context, props, calls, logs, queries, messages, sleeps, setHttp: status => { httpStatus = status; } };
}

const armed = {
    SALEBELL_LIVE_ENABLED: "true",
    SALEBELL_LIVE_START_AT: new Date(after).toISOString()
};

test("sample dry run never publishes or changes live state", () => {
    const m = message("sample-sale", sampleLabel);
    const p = mockedPipeline([m]);
    p.context.dryRunMarketplaceSamples();
    assert.equal(p.calls.length, 0);
    assert.equal(p.props.SALEBELL_LIVE_ENABLED, undefined);
    assert.ok(p.logs.includes("Recognized marketplace events: 1"));
    assert.ok(p.logs.includes("Dry run complete: 0 events published"));
});

test("sample testing publishes anonymized events to demo only", () => {
    const m = message("sample-sale", sampleLabel);
    const p = mockedPipeline([m]);
    p.context.publishMarketplaceSamplesToDemo();
    assert.equal(p.calls.length, 1);
    assert.ok(p.calls[0].url.includes("/feeds/sale-bell-events/data"));
    assert.equal(p.calls[0].event.source, "marketplace-email-test");
    assert.equal(p.calls[0].event.itemName, "Marketplace sale test");
    assert.equal(p.calls[0].event.amount, 24);
    assert.equal(p.props.SALEBELL_LIVE_ENABLED, undefined);
});

test("live scanning is disabled until explicitly enabled", () => {
    const p = mockedPipeline([message("live", liveLabels[3])]);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 0);
    p.context.enableLiveMarketplaceIngestion();
    assert.equal(p.props.SALEBELL_LIVE_ENABLED, "true");
    assert.ok(p.props.SALEBELL_LIVE_START_AT);
    assert.equal(p.calls.length, 0);
});

test("live ingestion rejects history and publishes to separate live feed once", () => {
    const p = mockedPipeline([
        message("old", liveLabels[3], { time: before }),
        message("recent-old-forward", liveLabels[3], { sentAt: before }),
        message("live", liveLabels[3]),
        message("unlabeled", "INBOX")
    ], armed);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 1);
    assert.ok(p.calls[0].url.includes("/feeds/sale-bell-live-events/data"));
    assert.equal(p.calls[0].event.source, "marketplace-email");
    assert.equal(p.calls[0].event.id, "email-live");
    assert.ok(p.props.SALEBELL_LIVE_LAST_SCAN);
    assert.ok(p.queries.some(q => q.q && q.q.startsWith("after:")));
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 1);
});

test("HTTP failure leaves event unmarked and retries with same event ID", () => {
    const p = mockedPipeline([message("retry", liveLabels[3])], armed);
    p.setHttp(429);
    assert.throws(() => p.context.processLiveInbox(), /HTTP 429/);
    assert.equal(p.props.sale_bell_live_email_retry, undefined);
    assert.equal(p.props.SALEBELL_LIVE_LAST_SCAN, undefined);
    p.setHttp(200);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 2);
    assert.equal(p.calls[0].event.id, p.calls[1].event.id);
    assert.ok(p.props.sale_bell_live_email_retry);
});

test("wrong label and spam are not published", () => {
    const m = message("spam", liveLabels[3]);
    m.labelIds.push("SPAM");
    const p = mockedPipeline([m, message("wrong", liveLabels[0])], armed);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 0);
});

test("HTML fallback reads valid sale without fetching external resources", () => {
    const m = message("html", sampleLabel, {
        mime: "text/html",
        body: "<html><head><style>sold: $999.00</style></head><body>" +
            "<h1>Great news&mdash;your item has sold!</h1><table><tr><td>Sold:</td>" +
            "<td>$24.00</td></tr><tr><td>Shipping:</td><td>$5.50</td></tr></table></body></html>"
    });
    const p = mockedPipeline([m]);
    const event = p.context.parseGmailMarketplaceMessage(m, "");
    assert.equal(event.amount, 24);
    assert.equal(p.calls.length, 0);
});

test("alternative HTML and external text attachment can be decoded", () => {
    const m = message("multipart", sampleLabel);
    m.payload.mimeType = "multipart/alternative";
    m.payload.body = {};
    m.payload.parts = [
        { mimeType: "text/plain", body: { data: encode("Generic email summary") } },
        { mimeType: "text/html", body: { data: encode("<div>Great news—your item has sold!</div><p>Sold: $24.00</p>") } }
    ];
    const p = mockedPipeline([m]);
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "").amount, 24);
    m.payload.parts = [{ mimeType: "text/plain", body: { attachmentId: "test-body" } }];
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "").amount, 24);
});

test("forwarded historical sample needs exact authorized sender and original date", () => {
    const m = message("forwarded", sampleLabel, {
        from: "Forwarder <forwarder@example.invalid>", subject: "Fwd: " + saleSubject,
        body: "Begin forwarded message:\nFrom: eBay <notice@ebay.com>\n" +
            "Date: December 20, 2026 at 10:30:00 AM EST\nSubject: " + saleSubject + "\n\n" + saleBody
    });
    const p = mockedPipeline([m]);
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "wrong@example.invalid"), null);
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "invalid-config"), null);
    const event = p.context.parseGmailMarketplaceMessage(m, "forwarder@example.invalid");
    assert.equal(event.timestamp, "2026-12-20T15:30:00.000Z");
    assert.equal(event.amount, 24);
});

test("publication rejects source/feed mismatch and pause stops live publishing", () => {
    const p = mockedPipeline([message("live", liveLabels[3])], armed);
    const event = p.context.parseGmailMarketplaceMessage(p.messages[0], "");
    assert.throws(() => p.context.publishEmailEvent(event, false), /source does not match/);
    assert.throws(() => p.context.publishEmailEvent({ ...event, source: "test" }, true), /source does not match/);
    p.context.pauseLiveMarketplaceIngestion();
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 0);
});

test("bounded batches resume on later invocations without skipping older events", () => {
    const messages = Array.from({ length: 12 }, (_, i) => message("event-" + i, liveLabels[3]));
    const p = mockedPipeline(messages, armed);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 10);
    assert.equal(p.props.SALEBELL_LIVE_LAST_SCAN, undefined);
    p.context.processLiveInbox();
    assert.equal(p.calls.length, 12);
    assert.equal(new Set(p.calls.map(x => x.event.id)).size, 12);
    assert.ok(p.props.SALEBELL_LIVE_LAST_SCAN);
});

test("double-forwarded samples work only in the authorized sample workflow", () => {
    const m = message("double-forward", sampleLabel, {
        from: "Personal mailbox <personal@example.invalid>",
        subject: "Fwd: Fwd: " + saleSubject,
        body: "---------- Forwarded message ---------\n" +
            "From: First forwarder <first@example.invalid>\n" +
            "Date: Fri, Dec 25, 2026 at 12:30 AM EST\n" +
            "Subject: Fwd: " + saleSubject + "\n\n" +
            "Begin forwarded message:\n" +
            "From: eBay <notice@ebay.com>\n" +
            "Date: December 20, 2026 at 10:30:00 AM EST\n" +
            "Subject: " + saleSubject + "\n\n" + saleBody
    });
    const p = mockedPipeline([m], { SALEBELL_TRUSTED_FORWARDER: "personal@example.invalid" });
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid"), null);
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "wrong@example.invalid", true), null);
    const event = p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid", true);
    assert.equal(event.timestamp, "2026-12-20T15:30:00.000Z");
    assert.equal(event.amount, 24);
    p.context.dryRunMarketplaceSamples();
    assert.ok(p.logs.includes("Recognized marketplace events: 1"));
    assert.equal(p.calls.length, 0);
});

test("double-forwarded eBay return message with extensive HTML whitespace", () => {
    const subject = "Return 1234567890: You have a message";
    const m = message("return-message", sampleLabel, {
        from: "Personal mailbox <personal@example.invalid>",
        subject: "Fwd: " + subject,
        body: "---------- Forwarded message ---------\n" +
            "From: First forwarder <first@example.invalid>\n" +
            "Date: Fri, Dec 25, 2026 at 12:30 AM EST\n" +
            "Subject: Fwd: " + subject + "\n\n" +
            "Begin forwarded message:\n\n\n" +
            "From: eBay <notice@ebay.com>\n" +
            "Date: November 16, 2026 at 5:34:07 PM EST\n" +
            "To: recipient@example.invalid\n" +
            "Subject: " + subject + "\n".repeat(70) +
            "You received a message\n\nA buyer sent you a message about their return request."
    });
    const p = mockedPipeline([m], { SALEBELL_TRUSTED_FORWARDER: "personal@example.invalid" });
    const event = p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid", true);
    assert.equal(event.platform, "ebay");
    assert.equal(event.type, "message");
    assert.equal(event.amount, null);
    assert.equal(event.timestamp, "2026-11-16T22:34:07.000Z");
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid"), null);
    assert.equal(p.calls.length, 0);
});

test("Vinted message body Subject label is not a second forwarded header", () => {
    const subject = "You have a new message";
    const m = message("vinted-message", sampleLabel, {
        from: "Personal mailbox <personal@example.invalid>",
        subject: "Fwd: " + subject,
        body: "---------- Forwarded message ---------\n" +
            "From: First forwarder <first@example.invalid>\n" +
            "Date: Fri, Dec 25, 2026 at 12:30 AM EST\n" +
            "Subject: Fwd: " + subject + "\n\n" +
            "Begin forwarded message:\n\n\n" +
            "From: Team Vinted <no-reply@vinted.com>\n" +
            "Date: May 16, 2026 at 3:57:37 PM EDT\n" +
            "To: recipient@example.invalid\n" +
            "Subject: " + subject + "\n" +
            "Reply-To: Team Vinted <no-reply@vinted.com>" +
            "\n".repeat(24) + "Subject:\n\n\nExample support message" +
            "\n".repeat(24) + "You've received a message from support_vinted."
    });
    const p = mockedPipeline([m], { SALEBELL_TRUSTED_FORWARDER: "personal@example.invalid" });
    const event = p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid", true);
    assert.equal(event.platform, "vinted");
    assert.equal(event.type, "message");
    assert.equal(event.itemName, "Marketplace message");
    assert.equal(event.amount, null);
    assert.equal(event.timestamp, "2026-05-16T19:57:37.000Z");
    assert.equal(p.calls.length, 0);
});

test("conflicting consecutive forwarded subject headers remain rejected", () => {
    const m = message("conflicting-subject", sampleLabel, {
        from: "Personal mailbox <personal@example.invalid>",
        subject: "Fwd: " + saleSubject,
        body: "Begin forwarded message:\n" +
            "From: eBay <notice@ebay.com>\n" +
            "Date: December 20, 2026 at 10:30:00 AM EST\n" +
            "Subject: " + saleSubject + "\n" +
            "Subject: A different notification\n\n" +
            saleBody
    });
    const p = mockedPipeline([m]);
    assert.equal(p.context.parseGmailMarketplaceMessage(m, "personal@example.invalid", true), null);
    assert.equal(p.calls.length, 0);
});

test("history demo preview does not publish, then approved import preserves old timestamps and is silent", () => {
    const m = message("old-sample", sampleLabel, {time: before});
    const p = mockedPipeline([m], {SALEBELL_HISTORY_MODE: "DEMO"});
    assert.throws(() => p.context.publishHistoricalImport(), /preview/);
    p.context.previewHistoricalImport();
    assert.equal(p.calls.length, 0);
    assert.ok(p.logs.includes("Historical preview: COMPLETE"));
    assert.throws(() => p.context.publishHistoricalImport(), /APPROVED/);
    p.props.SALEBELL_HISTORY_APPROVED = "true";
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 1);
    const {url, event} = p.calls[0];
    assert.ok(url.endsWith("/sale-bell-events/data"));
    assert.equal(event.source, "marketplace-email-test");
    assert.equal(event.historical, true);
    assert.equal(event.type, "sale");
    assert.equal(event.amount, 24);
    assert.equal(event.itemName, "Historical sale test");
    assert.equal(event.timestamp, new Date(new Date(before).toUTCString()).toISOString());
    assert.equal(p.props.SALEBELL_HISTORY_APPROVED, "false");
    assert.equal(p.sleeps[0], 4500);
    p.props.SALEBELL_HISTORY_APPROVED = "true";
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 1);
});

test("live history accepts only original labeled pre-cutoff messages and deduplicates original Message-ID", () => {
    const old = message("old-one", historyLabel, { time: before, messageId: "<one@example.invalid>" });
    const copy = message("old-copy", historyLabel, { time: before, messageId: "<one@example.invalid>" });
    const newer = message("newer", historyLabel, { time: after + 10000 });
    const forwarded = message("forward", historyLabel, {
        time: before, from: "forwarder@example.invalid", subject: "Fwd: " + saleSubject,
        body: "Begin forwarded message:\nFrom: eBay <notice@ebay.com>\nDate: December 20, 2026 at 10:30:00 AM EST\nSubject: " + saleSubject + "\n\n" + saleBody
    });
    const wrongLabel = message("unlabeled", sampleLabel, {time: before});
    const p = mockedPipeline([old, copy, newer, forwarded, wrongLabel], {
        SALEBELL_HISTORY_MODE: "LIVE",
        SALEBELL_HISTORY_CUTOFF: new Date(after).toISOString(),
        SALEBELL_HISTORY_APPROVED: "true",
        SALEBELL_TRUSTED_FORWARDER: "forwarder@example.invalid"
    });
    p.context.previewHistoricalImport();
    assert.ok(p.logs.includes("Unique sales: 1 ($24.00)"));
    assert.ok(p.logs.includes("Repeated notification IDs: 1"));
    assert.ok(p.logs.includes("Unsupported or outside cutoff: 2"));
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 1);
    assert.ok(p.calls[0].url.endsWith("/sale-bell-live-events/data"));
    assert.equal(p.calls[0].event.source, "marketplace-email");
    assert.equal(p.calls[0].event.historical, true);
    assert.equal(p.calls[0].event.itemName, "Sample Jacket");
});

test("historical import retries rate-limited writes with the same ID and timestamp", () => {
    const p = mockedPipeline([message("retry-history", sampleLabel)], { SALEBELL_HISTORY_MODE: "DEMO" });
    p.context.previewHistoricalImport();
    p.props.SALEBELL_HISTORY_APPROVED = "true";
    p.setHttp(429);
    assert.throws(() => p.context.publishHistoricalImport(), /HTTP 429/);
    p.setHttp(200);
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 2);
    assert.equal(p.calls[0].event.id, p.calls[1].event.id);
    assert.equal(p.calls[0].event.timestamp, p.calls[1].event.timestamp);
    assert.ok(p.logs.includes("Historical import: COMPLETE"));
});

test("history approval is bound to the previewed events and fixed cutoff", () => {
    const p = mockedPipeline([message("old-approved", historyLabel, {time: before})], {
        SALEBELL_HISTORY_MODE: "LIVE",
        SALEBELL_HISTORY_CUTOFF: new Date(after).toISOString(),
        SALEBELL_HISTORY_APPROVED: "true"
    });
    p.context.previewHistoricalImport();
    p.props.SALEBELL_HISTORY_CUTOFF = new Date(after + 1000).toISOString();
    assert.throws(() => p.context.publishHistoricalImport(), /configuration changed/i);
    p.props.SALEBELL_HISTORY_CUTOFF = new Date(after).toISOString();
    p.messages.unshift(message("new-labeled", historyLabel, {time: before}));
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 0);
    assert.ok(p.logs.includes("Historical import: BLOCKED"));
});

test("historical import resumes without republishing successfully completed events", () => {
    const messages = Array.from({length: 33}, (_,i) =>
        message("history-" + i, sampleLabel, {time: before}));
    const p = mockedPipeline(messages, { SALEBELL_HISTORY_MODE: "DEMO" });
    p.context.previewHistoricalImport();
    p.props.SALEBELL_HISTORY_APPROVED = "true";
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 30);
    p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 33);
    assert.equal(new Set(p.calls.map(call => call.event.id)).size, 33);
    assert.ok(p.logs.includes("Historical import: COMPLETE"));
});

test("live historical importer cannot run in the armed receiving project", () => {
    const p = mockedPipeline([], {
        ...armed, SALEBELL_HISTORY_MODE: "LIVE",
        SALEBELL_HISTORY_CUTOFF: new Date(after).toISOString()
    });
    assert.throws(() => p.context.previewHistoricalImport(), /separate historical project/);
});

test("conflicting copies of a historical notification block publication", () => {
    const p = mockedPipeline([
        message("copy-one", historyLabel, {time: before, messageId: "<same@example.invalid>"}),
        message("copy-two", historyLabel, {time: before, messageId: "<same@example.invalid>",
            body: "Great news, your item has sold!\nSold: $99.00"})
    ], {
        SALEBELL_HISTORY_MODE: "LIVE", SALEBELL_HISTORY_CUTOFF: new Date(after).toISOString(),
        SALEBELL_HISTORY_APPROVED: "true"
    });
    p.context.previewHistoricalImport();
    assert.ok(p.logs.includes("Historical preview: BLOCKED"));
    assert.throws(() => p.context.publishHistoricalImport(), /preview/);
    assert.equal(p.calls.length, 0);
});

test("history preview and import persist a cursor across multiple Gmail pages", () => {
    const messages = Array.from({length: 160}, (_,i) =>
        message("page-history-" + i, sampleLabel, {time: before}));
    const p = mockedPipeline(messages, { SALEBELL_HISTORY_MODE: "DEMO" });
    p.context.previewHistoricalImport();
    assert.ok(p.logs.includes("Historical preview: MORE TO PROCESS"));
    p.context.previewHistoricalImport();
    assert.ok(p.logs.includes("Unique sales: 160 ($3840.00)"));
    assert.ok(p.logs.includes("Historical preview: COMPLETE"));
    p.props.SALEBELL_HISTORY_APPROVED = "true";
    for (let i=0; i<6; i++) p.context.publishHistoricalImport();
    assert.equal(p.calls.length, 160);
    assert.equal(new Set(p.calls.map(call => call.event.id)).size, 160);
    assert.ok(p.logs.includes("Historical import: COMPLETE"));
});

test("historical import rejects missing or implausible original dates rather than inventing sales dates", () => {
    const missing = message("missing-date", historyLabel, {time: before});
    missing.payload.headers = missing.payload.headers.filter(header => header.name !== "Date");
    const future = message("future-date", historyLabel, {time: before, sentAt: before + 600000});
    const p = mockedPipeline([missing, future], {
        SALEBELL_HISTORY_MODE: "LIVE", SALEBELL_HISTORY_CUTOFF: new Date(after).toISOString()
    });
    p.context.previewHistoricalImport();
    assert.ok(p.logs.includes("Unique sales: 0 ($0.00)"));
    assert.ok(p.logs.includes("Unsupported or outside cutoff: 2"));
    assert.equal(p.calls.length, 0);
});
