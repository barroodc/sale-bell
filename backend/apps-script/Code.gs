function verifyTestInbox() {
    const response = Gmail.Users.Labels.list("me");
    const labels = response.labels || [];

    const testLabel = labels.find(
        label => label.name === "SaleBell-Test"
    );

    if (!testLabel) {
        throw new Error("Sale Bell test label not found");
    }

    const result = Gmail.Users.Messages.list("me", {
        labelIds: [testLabel.id],
        maxResults: 10
    });

    const messages = result.messages || [];

    console.log("Sale Bell test inbox found");
    console.log("Test messages found: " + messages.length);
}

function extractPlainText(part) {

    if (!part) {
        return null;
    }

    if (part.mimeType === "text/plain" &&
        !part.filename &&
        part.body &&
        part.body.data) {

        const data = part.body.data;

        let bytes;

        if (typeof data === "string") {

            console.log("Email body received as string");

            let encoded = data.trim();

            while (encoded.length % 4 !== 0) {
                encoded += "=";
            }

            bytes = Utilities.base64DecodeWebSafe(encoded);

        } else {

            console.log("Email body received as non-string data");

            bytes = data;
        }

        const text = Utilities.newBlob(bytes)
            .getDataAsString("UTF-8");

        console.log("Email body decoded successfully");

        return text;
    }

    for (const child of part.parts || []) {

        const text = extractPlainText(child);

        if (text !== null) {
            return text;
        }
    }

    return null;
}

function publishEmailEvent(event, live = false) {

    if (!validateMarketplaceEvent(event)) {
        throw new Error("Cannot publish invalid event");
    }

    // Real events and demo events must never cross feeds.
    const isReal = event.source === "marketplace-email";
    if (live !== isReal) {
        throw new Error("Event source does not match publishing mode");
    }
    if (live && event.type !== "message" &&
        (!Number.isFinite(event.amount) || event.amount < 0 ||
         event.amount > 1000000 || event.currency !== "USD")) {
        throw new Error("Invalid live sale or offer amount");
    }

    const properties =
        PropertiesService.getScriptProperties();

    const username = properties.getProperty(
        "ADAFRUIT_IO_USERNAME"
    );

    const apiKey = properties.getProperty(
        "ADAFRUIT_IO_KEY"
    );

    const feedKey = properties.getProperty(
        live ? "ADAFRUIT_IO_LIVE_FEED_KEY" : "ADAFRUIT_IO_FEED_KEY"
    );

    if ((live && feedKey !== "sale-bell-live-events") ||
        (!live && feedKey === "sale-bell-live-events")) {
        throw new Error("Feed configuration does not match publishing mode");
    }

    if (!username || !apiKey || !feedKey) {
        throw new Error("Missing Adafruit IO configuration");
    }

    const url =
        `https://io.adafruit.com/api/v2/` +
        `${encodeURIComponent(username)}/feeds/` +
        `${encodeURIComponent(feedKey)}/data`;

    const response = UrlFetchApp.fetch(url, {
        method: "post",
        contentType: "application/json",
        headers: {
            "X-AIO-Key": apiKey
        },
        payload: JSON.stringify({
            value: JSON.stringify(event)
        }),
        muteHttpExceptions: true,
        followRedirects: false
    });

    const status = response.getResponseCode();

    if (status < 200 || status >= 300) {
        throw new Error("Publishing failed: HTTP " + status);
    }

    console.log("Email event published successfully");
}

function processTestInbox() {

    const lock = LockService.getScriptLock();

    if (!lock.tryLock(1000)) {
        return;
    }

    try {
        const properties =
            PropertiesService.getScriptProperties();

        const response = Gmail.Users.Labels.list("me");
        const labels = response.labels || [];

        const testLabel = labels.find(
            label => label.name === "SaleBell-Test"
        );

        if (!testLabel) {
            throw new Error("Test label not found");
        }

        const result = Gmail.Users.Messages.list("me", {
            labelIds: [testLabel.id],
            maxResults: 20
        });

        const messages = result.messages || [];

        let publishedCount = 0;
        let skippedCount = 0;

        for (const message of messages) {

            const processedKey =
                "processed_email_" + message.id;

            // Skip previously published emails
            if (properties.getProperty(processedKey)) {
                skippedCount++;
                continue;
            }

            const fullMessage = Gmail.Users.Messages.get(
                "me",
                message.id,
                { format: "full" }
            );

            const headers =
                fullMessage.payload.headers || [];

            const subjectHeader = headers.find(
                header =>
                    header.name.toLowerCase() === "subject"
            );

            const subject = subjectHeader
                ? subjectHeader.value
                : "";

            // Only process our controlled test emails
            if (!subject.startsWith("[Sale Bell Test]")) {
                skippedCount++;
                continue;
            }

            const email = {
                id: fullMessage.id,
                subject: subject,
                body: extractPlainText(fullMessage.payload),
                receivedAt: new Date(
                    Number(fullMessage.internalDate)
                ).toISOString()
            };

            const event = emailToMarketplaceEvent(email);

            if (!event ||
                event.type !== "sale" ||
                event.currency !== "USD" ||
                !validateMarketplaceEvent(event)) {

                console.log("Email rejected");
                continue;
            }

            publishEmailEvent(event);

            // Remember successfully published emails
            properties.setProperty(processedKey, "true");

            publishedCount++;
        }

        console.log("Published events: " + publishedCount);
        console.log("Skipped emails: " + skippedCount);

    } finally {
        lock.releaseLock();
    }
}

function inspectLiveInbox() {

    const liveLabels = [
        "SaleBell-Live-Poshmark",
        "SaleBell-Live-Depop",
        "SaleBell-Live-Vinted",
        "SaleBell-Live-eBay"
    ];

    const labels =
        Gmail.Users.Labels.list("me").labels || [];

    for (const labelName of liveLabels) {

        const label = labels.find(
            item => item.name === labelName
        );

        if (!label) {
            console.log(labelName + ": NOT FOUND");
            continue;
        }

        const result = Gmail.Users.Messages.list(
            "me",
            {
                labelIds: [label.id],
                maxResults: 20
            }
        );

        const messages = result.messages || [];

        console.log(
            labelName + ": " +
            messages.length + " messages" +
            (result.nextPageToken ? " (more available)" : "")
        );
    }

    console.log("Live inbox inspection complete");
}
// Genuine marketplace ingestion. The original controlled test inbox remains
// separate and uses the demo feed. No live publishing is enabled by default.
const SALEBELL_LIVE_LABELS = {
    "SaleBell-Live-Poshmark": "poshmark",
    "SaleBell-Live-Depop": "depop",
    "SaleBell-Live-Vinted": "vinted",
    "SaleBell-Live-eBay": "ebay"
};
const SALEBELL_SAMPLE_LABEL = "SaleBell-Samples";
const SALEBELL_LIVE_PREFIX = "sale_bell_live_email_";
const SALEBELL_LIVE_OVERLAP_MS = 24 * 60 * 60 * 1000;
const SALEBELL_LIVE_PUBLISH_LIMIT = 10;
const SALEBELL_MAX_RUN_MS = 4 * 60 * 1000;

function marketplaceLabelMap() {
    const response = Gmail.Users.Labels.list("me");
    return new Map((response.labels || []).map(label => [label.name, label.id]));
}

function marketplaceHeader(message, name) {
    const headers = (message.payload && message.payload.headers) || [];
    const header = headers.find(item => item.name.toLowerCase() === name.toLowerCase());
    return header ? header.value : "";
}

// HTML is read locally as text; never load images, links or remote resources.
function marketplaceHtmlToText(html) {
    const entities = { amp: "&", lt: "<", gt: ">", quot: '"', apos: "'", nbsp: " ",
        rsquo: "'", lsquo: "'", rdquo: '"', ldquo: '"', ndash: "-", mdash: "-" };
    return html
        .replace(/<!--[\s\S]*?-->/g, " ")
        .replace(/<(script|style|head)\b[^>]*>[\s\S]*?<\/\1\s*>/gi, " ")
        .replace(/<br\s*\/?\s*>/gi, "\n")
        .replace(/<\/?(?:div|p|tr|li|h[1-6]|blockquote|section|article|hr)\b[^>]*>/gi, "\n")
        .replace(/<\/?(?:td|th)\b[^>]*>/gi, " ")
        .replace(/<[^>]*>/g, "")
        .replace(/&(#x[0-9a-f]+|#\d+|[a-z][a-z0-9]+);/gi, (whole, key) => {
            if (key[0] === "#") {
                const code = key[1].toLowerCase() === "x"
                    ? parseInt(key.slice(2), 16) : parseInt(key.slice(1), 10);
                return code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : " ";
            }
            return Object.prototype.hasOwnProperty.call(entities, key.toLowerCase())
                ? entities[key.toLowerCase()] : whole;
        })
        .replace(/\r\n?/g, "\n")
        .split("\n").map(line => line.trim()).join("\n");
}

function marketplaceDecodePart(part, messageId) {
    if (!part.body) return "";
    let data = part.body.data;
    if (!data && part.body.attachmentId) {
        const attachment = Gmail.Users.Messages.Attachments.get(
            "me", messageId, part.body.attachmentId
        );
        data = attachment.data;
    }
    if (!data) return "";
    if (typeof data === "string") {
        let encoded = data.trim();
        while (encoded.length % 4 !== 0) encoded += "=";
        data = Utilities.base64DecodeWebSafe(encoded);
    }
    return Utilities.newBlob(data).getDataAsString("UTF-8");
}

function marketplaceBodyVariants(message) {
    const plain = [];
    const html = [];
    function visit(part) {
        if (!part || part.filename) return;
        if (part.mimeType === "text/plain") {
            const text = marketplaceDecodePart(part, message.id);
            if (text.trim()) plain.push(text);
        } else if (part.mimeType === "text/html") {
            const text = marketplaceHtmlToText(marketplaceDecodePart(part, message.id));
            if (text.trim()) html.push(text);
        } else {
            // Do not interpret files or nested attached emails as notifications.
            if (part.mimeType === "message/rfc822") return;
            for (const child of part.parts || []) visit(child);
        }
    }
    visit(message.payload);
    const variants = [];
    if (plain.length) variants.push(plain.join("\n"));
    if (html.length) variants.push(html.join("\n"));
    return variants;
}

function parseGmailMarketplaceMessage(message, trustedForwarder, allowNestedForward = false) {
    if (!message || !message.id || !message.payload ||
        (message.labelIds || []).some(label => label === "SPAM" || label === "TRASH")) return null;

    const internalDate = Number(message.internalDate);
    if (!Number.isFinite(internalDate) || internalDate <= 0) return null;
    const sender = marketplaceHeader(message, "From");
    const sentAt = Date.parse(marketplaceHeader(message, "Date"));
    // Original sent time prevents forwarded old notifications from becoming
    // today's sales. An implausible or missing Date falls back to receipt time.
    const timestamp = Number.isFinite(sentAt) && sentAt <= internalDate + 300000
        ? sentAt : internalDate;

    const forwarder = mailboxAddress(trustedForwarder);
    const email = {
        id: message.id,
        from: sender,
        subject: marketplaceHeader(message, "Subject"),
        receivedAt: new Date(timestamp).toISOString(),
        trustedForwarder: !!forwarder && mailboxAddress(sender) === forwarder,
        allowNestedForward: allowNestedForward === true
    };

    for (const body of marketplaceBodyVariants(message)) {
        const event = emailToMarketplaceEvent({ ...email, body });
        if (event && event.source === "marketplace-email" && validateMarketplaceEvent(event)) {
            return event;
        }
    }
    return null;
}

function collectMarketplaceSamples() {
    const labelId = marketplaceLabelMap().get(SALEBELL_SAMPLE_LABEL);
    if (!labelId) throw new Error("Create the SaleBell-Samples Gmail label and label the forwarded examples.");

    const trustedForwarder = PropertiesService.getScriptProperties()
        .getProperty("SALEBELL_TRUSTED_FORWARDER") || "";
    const events = [];
    let scanned = 0;
    let rejected = 0;
    let pageToken;
    do {
        const params = { labelIds: [labelId], maxResults: 100, includeSpamTrash: false };
        if (pageToken) params.pageToken = pageToken;
        const result = Gmail.Users.Messages.list("me", params);
        for (const row of result.messages || []) {
            if (scanned >= 100) break;
            scanned++;
            const message = Gmail.Users.Messages.get("me", row.id, { format: "full" });
            const event = parseGmailMarketplaceMessage(message, trustedForwarder, true);
            if (!event) {
                rejected++;
                // Do not print sender, subject, buyer or body to the execution log.
                console.log("Sample " + scanned + ": rejected or unsupported");
                continue;
            }
            events.push(event);
            console.log("Sample " + scanned + ": " + event.platform + " " + event.type +
                (event.amount === null ? "" : " $" + event.amount.toFixed(2)));
        }
        pageToken = result.nextPageToken;
    } while (pageToken && scanned < 100);
    if (pageToken && scanned >= 100) console.log("Sample scan capped at 100 emails");
    return { events, scanned, rejected };
}

// Manual verification: no publishes, no processed markers, no live changes.
function dryRunMarketplaceSamples() {
    const result = collectMarketplaceSamples();
    console.log("Sample messages scanned: " + result.scanned);
    console.log("Recognized marketplace events: " + result.events.length);
    console.log("Rejected or unsupported: " + result.rejected);
    console.log("Dry run complete: 0 events published");
}

// Manually test one recognized sample of each type on the DEMO feed only.
// Keep customer listing titles and identities out of the test events.
function publishMarketplaceSamplesToDemo() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) throw new Error("Another Sale Bell task is running");
    try {
        const result = collectMarketplaceSamples();
        const types = ["sale", "offer", "message"];
        let count = 0;
        for (const type of types) {
            const sample = result.events.find(event => event.type === type);
            if (!sample) {
                console.log("No recognized sample for " + type);
                continue;
            }
            const event = {
                ...sample,
                id: "demo-email-sample-" + sample.id,
                itemName: "Marketplace " + type + " test",
                timestamp: new Date().toISOString(),
                source: "marketplace-email-test"
            };
            publishEmailEvent(event, false);
            count++;
        }
        console.log("Demo sample events published: " + count);
    } finally {
        lock.releaseLock();
    }
}

// Run manually only after consent, labels, direct/forwarded test messages,
// and the separate live feed have all been verified. Never backfill history.
function enableLiveMarketplaceIngestion() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) throw new Error("Another Sale Bell task is running");
    try {
        const props = PropertiesService.getScriptProperties();
        if (!props.getProperty("ADAFRUIT_IO_USERNAME") ||
            !props.getProperty("ADAFRUIT_IO_KEY") ||
            props.getProperty("ADAFRUIT_IO_LIVE_FEED_KEY") !== "sale-bell-live-events") {
            throw new Error("Configure the separate sale-bell-live-events feed first");
        }
        const labels = marketplaceLabelMap();
        for (const label of Object.keys(SALEBELL_LIVE_LABELS)) {
            if (!labels.has(label)) throw new Error("Missing Gmail label: " + label);
        }
        const existing = props.getProperty("SALEBELL_LIVE_START_AT");
        if (existing && !Number.isFinite(Date.parse(existing))) throw new Error("Invalid live start time");
        if (!existing) props.setProperty("SALEBELL_LIVE_START_AT", new Date().toISOString());
        props.setProperty("SALEBELL_LIVE_ENABLED", "true");
        console.log("Live ingestion enabled from " + props.getProperty("SALEBELL_LIVE_START_AT"));
        console.log("No events published. Run processLiveInbox or configure a time-driven trigger.");
    } finally {
        lock.releaseLock();
    }
}

function pauseLiveMarketplaceIngestion() {
    PropertiesService.getScriptProperties().setProperty("SALEBELL_LIVE_ENABLED", "false");
    console.log("Live ingestion paused; start time and deduplication retained");
}

// Read only explicitly labeled messages received since activation. Advance the
// checkpoint only after a complete successful scan. Failures retry unchanged
// Gmail event IDs, so firmware recovery can also deduplicate a retried send.
function processLiveInbox() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) return;
    try {
        const props = PropertiesService.getScriptProperties();
        if (props.getProperty("SALEBELL_LIVE_ENABLED") !== "true") {
            console.log("Live ingestion is disabled");
            return;
        }
        const start = Date.parse(props.getProperty("SALEBELL_LIVE_START_AT") || "");
        if (!Number.isFinite(start)) throw new Error("Live start time is missing or invalid");
        if (props.getProperty("ADAFRUIT_IO_LIVE_FEED_KEY") !== "sale-bell-live-events") {
            throw new Error("Live feed configuration is invalid");
        }
        const started = Date.now();
        const previous = Date.parse(props.getProperty("SALEBELL_LIVE_LAST_SCAN") || "");
        const scanStart = Number.isFinite(previous)
            ? Math.max(start, previous - SALEBELL_LIVE_OVERLAP_MS) : start;
        const trustedForwarder = props.getProperty("SALEBELL_TRUSTED_FORWARDER") || "";
        const labels = marketplaceLabelMap();
        for (const label of Object.keys(SALEBELL_LIVE_LABELS)) {
            if (!labels.has(label)) throw new Error("Missing live Gmail label: " + label);
        }

        const known = props.getProperties();
        let published = 0;
        let skipped = 0;
        let rejected = 0;
        let completed = true;

        scan:
        for (const [label, platform] of Object.entries(SALEBELL_LIVE_LABELS)) {
            let pageToken;
            do {
                const params = {
                    labelIds: [labels.get(label)],
                    q: "after:" + (Math.floor(scanStart / 1000) - 1),
                    maxResults: 100,
                    includeSpamTrash: false
                };
                if (pageToken) params.pageToken = pageToken;
                const result = Gmail.Users.Messages.list("me", params);
                for (const row of result.messages || []) {
                    if (published >= SALEBELL_LIVE_PUBLISH_LIMIT ||
                        Date.now() - started >= SALEBELL_MAX_RUN_MS ||
                        props.getProperty("SALEBELL_LIVE_ENABLED") !== "true") {
                        completed = false;
                        break scan;
                    }
                    const key = SALEBELL_LIVE_PREFIX + row.id;
                    if (known[key]) {
                        skipped++;
                        continue;
                    }
                    const message = Gmail.Users.Messages.get("me", row.id, { format: "full" });
                    const received = Number(message.internalDate);
                    if (!Number.isFinite(received) || received < scanStart) {
                        skipped++;
                        continue;
                    }
                    const event = parseGmailMarketplaceMessage(message, trustedForwarder);
                    if (!event) {
                        rejected++;
                        // Recognized as unsupported for this scan; do not retry
                        // every minute unless the operator explicitly resets it.
                        props.setProperty(key, String(received));
                        known[key] = String(received);
                        continue;
                    }
                    if (event.platform !== platform) {
                        // Wrong label: leave unmarked so the correct label can process it.
                        rejected++;
                        continue;
                    }
                    const eventTime = Date.parse(event.timestamp);
                    if (!Number.isFinite(eventTime) || eventTime < start ||
                        eventTime > received + 300000) {
                        skipped++;
                        props.setProperty(key, String(received));
                        known[key] = String(received);
                        continue;
                    }
                    publishEmailEvent(event, true);
                    props.setProperty(key, String(received));
                    known[key] = String(received);
                    published++;
                }
                pageToken = result.nextPageToken;
            } while (pageToken);
        }

        if (completed) {
            props.setProperty("SALEBELL_LIVE_LAST_SCAN", new Date(started).toISOString());
            // Retain markers within the next overlap window. Older messages
            // cannot be selected by subsequent scans with this checkpoint.
            const pruneBefore = Math.max(start, started - SALEBELL_LIVE_OVERLAP_MS);
            for (const [key, value] of Object.entries(known)) {
                if (key.startsWith(SALEBELL_LIVE_PREFIX) && Number(value) < pruneBefore) {
                    props.deleteProperty(key);
                }
            }
        }
        console.log("Live events published: " + published);
        console.log("Skipped emails: " + skipped);
        console.log("Rejected or unsupported: " + rejected);
        console.log(completed ? "Live inbox scan complete" : "Live inbox scan will resume next run");
    } finally {
        lock.releaseLock();
    }
}
