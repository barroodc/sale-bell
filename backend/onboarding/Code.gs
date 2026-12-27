// Standalone single-account onboarding project. Deploy separately from the receiver.
// Private helpers below reuse the verified marketplace parsing and publishing code.
    function parseEmailBody_(body) {

    if (typeof body !== "string") {
        return null;
    }
    if (body.trim().length === 0) {
        return null;
    }

    const extractedInformation = {};

    const individualLines= body.split("\n");

    for (const line of individualLines) {
        const colonIndex = line.indexOf(":");

        if (colonIndex === -1) continue;

        const textBeforeColon = line.slice(0, colonIndex);

        const key = textBeforeColon.trim().toLowerCase();

        if (key.length === 0) continue;

        const textAfterColon = line.slice(colonIndex + 1);

        const value = textAfterColon.trim();

        extractedInformation[key] = value;
    }
    return extractedInformation;
}
// Genuine notification parsing. The original field parser above is retained
// for explicitly marked synthetic test emails.
const MARKETPLACE_DOMAINS = {
    "poshmark.com": "poshmark",
    "depop.com": "depop",
    "vinted.com": "vinted",
    "ebay.com": "ebay"
};
const MONEY_PATTERN = "(?:US\\s*)?\\$\\s*(?:\\d{1,3}(?:,\\d{3})+|\\d+)(?:\\.\\d{2})?(?!\\d|[.,]\\d)(?!\\s*(?:CAD|AUD|NZD|HKD|SGD|MXN|EUR|GBP)\\b)";

function mailboxAddress_(value) {
    if (typeof value !== "string") return "";
    const match = value.trim().match(/(?:<([^<>]+)>|^([^<>]+)$)$/);
    const address = match ? (match[1] || match[2]).trim().toLowerCase() : "";
    return /^[a-z0-9.!#$%&'*+/=?^_~-]+@[a-z0-9.-]+\.[a-z]{2,}$/.test(address)
        ? address : "";
}

function marketplaceForSender_(from) {
    const address = mailboxAddress_(from);
    if (!address) return null;
    const domain = address.split("@")[1];
    for (const root of Object.keys(MARKETPLACE_DOMAINS)) {
        if (domain === root || domain.endsWith("." + root)) return MARKETPLACE_DOMAINS[root];
    }
    return null;
}

function normalizeText_(value) {
    return typeof value === "string"
        ? value.normalize("NFKC").replace(/[‘’]/g, "'").replace(/[“”]/g, '"')
            .replace(/[\u200B-\u200D\uFEFF]/g, "").replace(/\s+/g, " ").trim()
        : "";
}

function cleanItem_(value, fallback) {
    const item = normalizeText_(value)
        .replace(/\[(?:https?:\/\/|mailto:)[^\]]+\]/gi, "")
        .replace(/https?:\/\/\S+/gi, "")
        .replace(/^[\s"'*]+|[\s"'*]+$/g, "").trim();
    // Limit what reaches the LCD and do not transmit URLs or message text.
    return item ? item.slice(0, 180) : fallback;
}

function toMoney_(value) {
    const normalized = normalizeText_(value);
    if (!new RegExp("^" + MONEY_PATTERN + "$", "i").test(normalized)) return null;
    const amount = Number(normalized.replace(/[^\d.]/g, ""));
    return Number.isFinite(amount) && amount >= 0 && amount <= 1000000 ? amount : null;
}

// Repeated identical labels are normal in marketplace emails. Conflicting
// amounts are ambiguous and must be rejected rather than guessed.
function labeledMoney_(body, labelPattern) {
    const matches = [...body.matchAll(new RegExp(labelPattern + "\\s*:?\\s*(" + MONEY_PATTERN + ")", "gi"))];
    const amounts = [...new Set(matches.map(match => toMoney_(match[1])))];
    return amounts.length === 1 && amounts[0] !== null ? amounts[0] : null;
}

function oneMoney_(section) {
    const matches = [...section.matchAll(new RegExp("(?<![A-Za-z0-9$])(" + MONEY_PATTERN + ")", "gi"))];
    const amounts = [...new Set(matches.map(match => toMoney_(match[1])))];
    return amounts.length === 1 && amounts[0] !== null ? amounts[0] : null;
}

function originalNotification_(email) {
    if (typeof email.body !== "string" || typeof email.subject !== "string") return null;
    const directlyFromMarketplace = marketplaceForSender_(email.from);
    if (directlyFromMarketplace && !/^\s*(?:fwd?|re):/i.test(email.subject)) {
        return { platform: directlyFromMarketplace, subject: email.subject, body: email.body,
            timestamp: email.receivedAt };
    }

    // The ingestion layer sets this flag only for a configured, exact
    // forwarding address. Never infer trust from the quoted From line.
    if (email.trustedForwarder !== true) return null;
    let body = email.body.replace(/\r\n?/g, "\n").replace(/^[ \t]*(?:>[ \t]*)+/gm, "");
    // A second forwarding envelope is allowed only in the explicitly marked
    // sample workflow. The production path still accepts a single forward.
    const limit = email.allowNestedForward === true ? 2 : 1;
    for (let depth = 0; depth < limit; depth++) {
        const envelope = readForwardedEnvelope_(body);
        if (!envelope) return null;
        const platform = marketplaceForSender_(envelope.from);
        if (platform && !/^\s*(?:fwd?|re):/i.test(envelope.subject)) {
            return { platform, subject: envelope.subject, body: envelope.body,
                timestamp: envelope.timestamp };
        }
        if (!mailboxAddress_(envelope.from) || !/^\s*fwd?:/i.test(envelope.subject)) return null;
        body = envelope.body;
    }
    return null;
}

function readForwardedEnvelope_(body) {
    const marker = body.match(/^[ \t]*(?:-{2,}\s*Forwarded message\s*-{2,}|Begin forwarded message\s*:)\s*$/im);
    if (!marker) return null;
    const lines = body.slice(marker.index + marker[0].length).split("\n");
    const headers = {};
    let currentHeader = null;
    let i = 0;
    let blankLine = true;
    for (; i < lines.length && i < 40; i++) {
        const line = lines[i];
        if (!line.trim()) {
            // HTML email conversion can insert many blank lines after the
            // forwarded headers. Once the required headers exist, two
            // consecutive empty lines mark the start of the actual email.
            if (blankLine && headers.from && headers.subject &&
                (headers.date || headers.sent)) break;
            blankLine = true;
            continue;
        }
        const header = line.match(/^(From|Date|Sent|To|Cc|Subject|Reply-To|Message-ID):\s*(.*)$/i);
        if (header) {
            currentHeader = header[1].toLowerCase();
            if (headers[currentHeader]) return null;
            headers[currentHeader] = header[2];
            blankLine = false;
        } else if (/^[ \t]/.test(line) && currentHeader && !blankLine) {
            headers[currentHeader] += " " + line.trim();
        } else {
            break;
        }
    }
    if (i >= 40) return null;
    const date = Date.parse((headers.date || headers.sent || "").replace(/\s+at\s+/i, " "));
    if (!headers.from || !headers.subject || !Number.isFinite(date)) return null;
    return { from: headers.from, subject: headers.subject,
        body: lines.slice(i).join("\n"), timestamp: new Date(date).toISOString() };
}

// Poshmark also sends order summaries without an Item Price label. Require
// the same title in the sale heading and an unambiguous single-item order row,
// before Your Earnings. Never infer the price from earnings, tax or shipping.
function poshmarkOrderRowAmount_(body, item) {
    const title = item.toLowerCase();
    if (!body.toLowerCase().includes("you just sold " + title + " on poshmark.")) return null;
    const section = body.match(/\bOrder Date\b\s*:?\s*[A-Za-z]+\s+\d{1,2},\s+\d{4}\b([\s\S]{0,1500}?)\bYour Earnings\b/i);
    if (!section) return null;
    const row = section[1].trim();
    const index = row.toLowerCase().indexOf(title);
    if (index < 0 || row.toLowerCase().indexOf(title, index + title.length) !== -1 ||
        !/^\s*(?:Tracking Number\s*:?\s*[A-Za-z0-9-]+)?\s*$/i.test(row.slice(0, index))) return null;
    // A single amount may appear before or after the size. Reject any
    // unexpected text, extra prices or non-USD amounts in the order row.
    const tail = row.slice(index + item.length);
    if (!/^\s/.test(tail)) return null;
    const size = "Size\\s*:\\s*\\w(?:[\\w .+/-]{0,38}\\w)?";
    const match = tail.trim().match(new RegExp("^(?:" + size + "\\s+)?(" + MONEY_PATTERN +
        ")(?:\\s+" + size + ")?$", "i"));
    return match ? toMoney_(match[1]) : null;
}

function poshmarkNotification_(subject, body) {
    const sale = subject.match(/^(.+?)\s+just sold to\s+@\S+\s+on Poshmark!?$/i);
    if (sale && /\byou just sold\b/i.test(body)) {
        const item = sale[1].replace(/^"(.+)"$/, "$1").trim();
        if (!item) return null;
        // Item Price is the gross merchandise price, not Your Earnings.
        const section = body.match(/\bItem\s+Price\b\s*:?([\s\S]{0,1200}?)(?=\bYour Earnings\b|$)/i);
        const amount = section ? oneMoney_(section[1]) : poshmarkOrderRowAmount_(body, item);
        return amount === null ? null : { type: "sale", itemName: cleanItem_(item, "Poshmark item"), amount };
    }

    const offer = subject.match(/^New (?:buyer )?(?:counter\s*offer|offer) on (?:your\s+)?(.+?)\s+from\s+@\S+$/i);
    if (offer && /\b(?:made a (?:new buyer )?(?:counter\s*offer|offer)|new buyer (?:counter\s*offer|offer))\b/i.test(body)) {
        const amount = labeledMoney_(body, "\\bNew Offer\\b");
        return amount === null ? null : { type: "offer", itemName: cleanItem_(offer[1], "Poshmark item"), amount };
    }

    if (/^New message from\s+@\S+$/i.test(subject) && /\bhas sent you a message\b/i.test(body)) {
        const item = body.match(/\bhas sent you a message about your recent sale\s+(.+?)\.(?=\s|$)/i);
        return { type: "message", itemName: cleanItem_(item && item[1], "Marketplace message"), amount: null };
    }
    return null;
}

function depopNotification_(subject, body) {
    const sale = /^(?:Your USPS shipping label and sale confirmation for\b|You've made a sale on Depop!)/i.test(subject);
    if (sale && /\bYou've made a sale!/i.test(body)) {
        const amount = labeledMoney_(body, "\\bItem price\\b");
        if (amount === null) return null;
        const item = body.match(new RegExp("\\bSale details\\s*:?\\s*(.{1,240}?)\\s+(" + MONEY_PATTERN + ")", "i"));
        return { type: "sale", itemName: cleanItem_(item && item[1], "Depop item"), amount };
    }

    // Depop offer emails may omit the listing title. Preserve the amount
    // and show a generic item label rather than inventing a listing name.
    const ordinary = /\bYou've got an offer\b/i.test(body) &&
        /\bjust made you an offer of\b/i.test(body);
    const counter = /\bhas sent you a counter\s*offer\b/i.test(subject) &&
        /\b(?:just sent you a new offer of|has sent you a counter\s*offer of)\b/i.test(body);
    if (ordinary || counter) {
        const amount = labeledMoney_(body, ordinary ? "\\bjust made you an offer of\\b"
            : "\\b(?:just sent you a new offer of|has sent you a counter\\s*offer of)\\b");
        return amount === null ? null : { type: "offer", itemName: "Depop item", amount };
    }
    // Depop's app-only direct messages are not supported by this parser.
    return null;
}

function vintedNotification_(subject, body) {
    if (/^You sold an item on Vinted!?$/i.test(subject)) {
        const sale = body.match(new RegExp("\\bhas bought\\s+(.{1,280}?)\\s+(" + MONEY_PATTERN + ")\\s+We will transfer the buyer's payment", "i"));
        if (!sale) return null;
        const amount = toMoney_(sale[2]);
        return amount === null ? null : { type: "sale", itemName: cleanItem_(sale[1], "Vinted item"), amount };
    }
    const offer = body.match(/\bjust offered to buy\s+(.+?)\s+for a lower price\b/i);
    if (offer) {
        const amount = labeledMoney_(body, "\\bNew offer\\b");
        return amount === null ? null : { type: "offer", itemName: cleanItem_(offer[1], "Vinted item"), amount };
    }
    if (/^You have a new message!?$/i.test(subject) && /\bYou've received a message from\b/i.test(body)) {
        // The message preview is not needed for the bell.
        return { type: "message", itemName: "Marketplace message", amount: null };
    }
    return null;
}

function ebayNotification_(subject, body) {
    const sale = subject.match(/^You made the sale for\s+(.+)$/i);
    if (sale && /\byour item has sold!/i.test(body)) {
        const amount = labeledMoney_(body, "\\bSold");
        return amount === null ? null : { type: "sale", itemName: cleanItem_(sale[1], "eBay item"), amount };
    }

    const offered = subject.match(new RegExp("(?:^|\\b)You have a new offer:\\s*(" + MONEY_PATTERN + ")\\s+for\\s+(.+)$", "i"));
    const counter = subject.match(new RegExp("\\bBuyer made a counteroffer:\\s*(" + MONEY_PATTERN + ")\\s+for\\s+(.+)$", "i"));
    const match = counter || offered;
    if (match) {
        const amount = labeledMoney_(body, counter ? "\\bCounteroffer" : "\\bOffer");
        if (amount === null || amount !== toMoney_(match[1])) return null;
        return { type: "offer", itemName: cleanItem_(match[2].replace(/\s*\(\d+\)\s*$/, ""), "eBay item"), amount };
    }

    const message = subject.match(/^.+?\s+sent a message about\s+(.+)$/i);
    const returnMessage = /^Return\s+\S+:\s*You have a message$/i.test(subject);
    if ((message || returnMessage) && /\b(?:New message from|You received a message|sent you a message about)\b/i.test(body)) {
        return { type: "message", itemName: message
            ? cleanItem_(message[1].replace(/\s*#\d+\s*$/, ""), "Marketplace message")
            : "Marketplace message", amount: null };
    }
    return null;
}

function parseMarketplaceNotification_(email) {
    if (!email || typeof email !== "object") return null;
    const original = originalNotification_(email);
    if (!original || !Number.isFinite(Date.parse(original.timestamp))) return null;
    const subject = normalizeText_(original.subject);
    const body = normalizeText_(original.body);
    if (!subject || !body) return null;
    const handlers = {
        poshmark: poshmarkNotification_,
        depop: depopNotification_,
        vinted: vintedNotification_,
        ebay: ebayNotification_
    };
    const result = handlers[original.platform](subject, body);
    if (!result) return null;
    return { platform: original.platform, ...result,
        currency: result.amount === null ? null : "USD", timestamp: original.timestamp,
        source: "marketplace-email" };
}



    function emailToMarketplaceEvent_(email) {

    if (email === null || typeof email !== "object" || Array.isArray(email)) {
        return null;
    }

    if (typeof email.id !== "string" || email.id.trim().length === 0 || typeof email.receivedAt !== "string" ||
        email.receivedAt.trim().length === 0) {
        return null;
    }

    // Synthetic test fixtures are deliberately distinct from real notifications.
    if (typeof email.subject !== "string" || !email.subject.startsWith("[Sale Bell Test]")) {
        const parsed = parseMarketplaceNotification_(email);
        return parsed ? { id: "email-" + email.id, ...parsed } : null;
    }

    const parsedInformation = parseEmailBody_(email.body);

    if (parsedInformation === null) {
        return null;
    }

    const requiredFields = [
        "marketplace",
        "event",
        "item",
        "sale price",
        "currency"
    ];

    for (const field of requiredFields) {
        if (typeof parsedInformation[field] !== "string" ||
            parsedInformation[field].trim().length === 0) {
            return null;
        }
    }

    const price = parsedInformation["sale price"];

    if (!/^\$\d+\.\d{2}$/.test(price)) {
        return null;
    }

    const amount = Number(price.slice(1));

    if (!Number.isFinite(amount)) {
        return null;
    }

    return {
        id: "email-" + email.id,
        platform: parsedInformation.marketplace.toLowerCase(),
        type: parsedInformation.event.toLowerCase(),
        itemName: parsedInformation.item,
        amount: amount,
        currency: parsedInformation.currency.toUpperCase(),
        timestamp: email.receivedAt
    };
}


    function validateMarketplaceEvent_(event) {
    if (event === null || typeof event !== "object") {
        return false;
    }

    const {id, platform, type, itemName, amount, currency, timestamp} = event;

    const allowedPlatforms = ["poshmark", "depop", "vinted", "ebay"];
    const allowedTypes = ["sale", "offer", "message"];

    if (typeof id !== "string" || id.trim() === "") {
        return false;
    }

    if (!allowedPlatforms.includes(platform)) {
        return false;
    }

    if (!allowedTypes.includes(type)) {
        return false;
    }

    if (!(typeof itemName === "string" || itemName === null)) {
        return false;
    }

    if (!((Number.isFinite(amount) && amount >= 0) || amount === null)) {
        return false;
    }

    if (!(currency === "USD" || currency === null)) {
        return false;
    }

    if (typeof timestamp !== "string" || timestamp.trim() === "") {
        return false;
    }

    return true;
}


function marketplaceHeader_(message, name) {
    const headers = (message.payload && message.payload.headers) || [];
    const header = headers.find(item => item.name.toLowerCase() === name.toLowerCase());
    return header ? header.value : "";
}

// HTML is read locally as text; never load images, links or remote resources.
function marketplaceHtmlToText_(html) {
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

function marketplaceDecodePart_(part, messageId) {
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

function marketplaceBodyVariants_(message) {
    const plain = [];
    const html = [];
    function visit_(part) {
        if (!part || part.filename) return;
        if (part.mimeType === "text/plain") {
            const text = marketplaceDecodePart_(part, message.id);
            if (text.trim()) plain.push(text);
        } else if (part.mimeType === "text/html") {
            const text = marketplaceHtmlToText_(marketplaceDecodePart_(part, message.id));
            if (text.trim()) html.push(text);
        } else {
            // Do not interpret files or nested attached emails as notifications.
            if (part.mimeType === "message/rfc822") return;
            for (const child of part.parts || []) visit_(child);
        }
    }
    visit_(message.payload);
    const variants = [];
    if (plain.length) variants.push(plain.join("\n"));
    if (html.length) variants.push(html.join("\n"));
    return variants;
}

function parseGmailMarketplaceMessage_(message, trustedForwarder, allowNestedForward = false) {
    if (!message || !message.id || !message.payload ||
        (message.labelIds || []).some(label => label === "SPAM" || label === "TRASH")) return null;

    const internalDate = Number(message.internalDate);
    if (!Number.isFinite(internalDate) || internalDate <= 0) return null;
    const sender = marketplaceHeader_(message, "From");
    const sentAt = Date.parse(marketplaceHeader_(message, "Date"));
    // Original sent time prevents forwarded old notifications from becoming
    // today's sales. An implausible or missing Date falls back to receipt time.
    const timestamp = Number.isFinite(sentAt) && sentAt <= internalDate + 300000
        ? sentAt : internalDate;

    const forwarder = mailboxAddress_(trustedForwarder);
    const email = {
        id: message.id,
        from: sender,
        subject: marketplaceHeader_(message, "Subject"),
        receivedAt: new Date(timestamp).toISOString(),
        trustedForwarder: !!forwarder && mailboxAddress_(sender) === forwarder,
        allowNestedForward: allowNestedForward === true
    };

    for (const body of marketplaceBodyVariants_(message)) {
        const event = emailToMarketplaceEvent_({ ...email, body });
        if (event && event.source === "marketplace-email" && validateMarketplaceEvent_(event)) {
            return event;
        }
    }
    return null;
}



function publishEmailEvent_(event, live = false) {

    if (!validateMarketplaceEvent_(event)) {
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



// One approved account, one dedicated live feed. Never deploy the existing
// receiver as a web app; its operator functions are not browser endpoints.
const SB_SETUP_KEY = "sb_direct_setup_v1";
const SB_PREVIEW_MAX = 1500;
const SB_CANDIDATE_MAX = 5000;
const SB_PAGE_SIZE = 50;
const SB_PREVIEW_BATCH = 100;
const SB_SEND_BATCH = 12;
const SB_BATCH_MS = 120000;
const SB_SEND_INTERVAL = 65000;
const SB_OVERLAP = 86400000;
// Each deployment is permanently limited to one marketplace group.
const SB_GROUPS = {
    RESALE: {platforms:["poshmark","depop","vinted"],
        query:"{from:poshmark.com from:depop.com from:vinted.com}"},
    EBAY: {platforms:["ebay"], query:"from:ebay.com"}
};
function setupGroup_(props) {
    const group = props.getProperty("SALEBELL_ALLOWED_GROUP");
    if (!Object.prototype.hasOwnProperty.call(SB_GROUPS, group)) {
        throw new Error("Set SALEBELL_ALLOWED_GROUP to RESALE or EBAY.");
    }
    return group;
}

function setupProperties_() {
    return PropertiesService.getScriptProperties();
}

function authorizeSetup_() {
    const props = setupProperties_();
    const allowed = mailboxAddress_(props.getProperty("SALEBELL_ALLOWED_ACCOUNT") || "");
    const active = mailboxAddress_(Session.getActiveUser().getEmail());
    const effective = mailboxAddress_(Session.getEffectiveUser().getEmail());
    // Require identity from both execution context and mailbox profile. In
    // particular a deployment mistakenly running as its owner fails closed.
    if (!allowed || !active || active !== allowed || effective !== allowed) {
        throw new Error("This setup link is not available for the signed-in Google account.");
    }
    setupGroup_(props);
    const auth = ScriptApp.getAuthorizationInfo(ScriptApp.AuthMode.FULL);
    if (auth.getAuthorizationStatus() === ScriptApp.AuthorizationStatus.REQUIRED) {
        throw new Error("Grant the requested read-only Gmail and automation permissions to continue.");
    }
    const profile = Gmail.Users.getProfile("me");
    if (mailboxAddress_(profile.emailAddress) !== allowed) {
        throw new Error("The Gmail account does not match the approved account.");
    }
    if (!props.getProperty("ADAFRUIT_IO_USERNAME") ||
        !props.getProperty("ADAFRUIT_IO_KEY") ||
        props.getProperty("ADAFRUIT_IO_LIVE_FEED_KEY") !== "sale-bell-live-events") {
        throw new Error("The Sale Bell live feed is not configured. Ask the device owner.");
    }
    return props;
}

// Triggers have an effective user but no guaranteed active user. The mailbox
// profile and configured email still must match before reading messages.
function authorizeTrigger_() {
    const props = setupProperties_();
    const allowed = mailboxAddress_(props.getProperty("SALEBELL_ALLOWED_ACCOUNT") || "");
    const effective = mailboxAddress_(Session.getEffectiveUser().getEmail());
    setupGroup_(props);
    if (!allowed || effective !== allowed ||
        mailboxAddress_(Gmail.Users.getProfile("me").emailAddress) !== allowed ||
        !props.getProperty("ADAFRUIT_IO_USERNAME") ||
        !props.getProperty("ADAFRUIT_IO_KEY") ||
        props.getProperty("ADAFRUIT_IO_LIVE_FEED_KEY") !== "sale-bell-live-events") {
        throw new Error("Setup authorization or live feed configuration is unavailable.");
    }
    return props;
}

function setupRead_(props) {
    const group = setupGroup_(props);
    const raw = props.getProperty(SB_SETUP_KEY);
    if (!raw) return {phase: "idle", group};
    const state = JSON.parse(raw);
    if (state.account !== mailboxAddress_(props.getProperty("SALEBELL_ALLOWED_ACCOUNT") || "")) {
        throw new Error("This project was initialized for a different account. Create a separate project.");
    }
    if (state.group !== group) {
        throw new Error("This project was initialized for a different marketplace group. Keep the original group.");
    }
    return state;
}
function setupWrite_(props, state, extra = {}) {
    props.setProperties({[SB_SETUP_KEY]: JSON.stringify(state), ...extra});
}
function setupStatus_(state) {
    return {
        phase: state.phase,
        group: state.group,
        paused: state.phase === "paused",
        preview: state.preview ? {
            scanned: state.preview.scanned, sale: state.preview.sale,
            offer: state.preview.offer, message: state.preview.message,
            gross: state.preview.cents / 100, rejected: state.preview.rejected,
            duplicates: state.preview.duplicates,
            earliest: state.preview.earliest, latest: state.preview.latest
        } : null,
        repair: state.repair ? {
            phase:state.repair.phase, scanned:state.repair.scanned, existing:state.repair.existing,
            accepted:state.repair.accepted, gross:state.repair.cents / 100,
            month:state.repair.month, monthSales:state.repair.monthSales,
            monthGross:state.repair.monthCents / 100,
            earliest:state.repair.earliest, latest:state.repair.latest,
            processed:state.repair.processed, published:state.repair.published,
            skipped:state.repair.skipped, issue:state.repair.issue
        } : null,
        imported: state.imported || 0,
        live: state.liveCount || 0,
        issue: state.issue || "",
        cutoff: state.cutoff ? new Date(state.cutoff).toISOString() : "",
        updated: state.updated || ""
    };
}
function setupEnsureTrigger_() {
    const triggers = ScriptApp.getProjectTriggers().filter(t => t.getHandlerFunction() === "onboardingWorker_");
    if (triggers.length === 0) {
        ScriptApp.newTrigger("onboardingWorker_").timeBased().everyMinutes(1).create();
    }
    for (const duplicate of triggers.slice(1)) ScriptApp.deleteTrigger(duplicate);
}
function setupStopTrigger_() {
    for (const t of ScriptApp.getProjectTriggers()) {
        if (t.getHandlerFunction() === "onboardingWorker_") ScriptApp.deleteTrigger(t);
    }
}
function setupLock_(work) {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) throw new Error("A batch is running. Try again shortly.");
    try { return work(); } finally { lock.releaseLock(); }
}
function setupHash_(value) {
    return [...Utilities.computeDigest(Utilities.DigestAlgorithm.SHA_256, value, Utilities.Charset.UTF_8)]
        .map(byte => (byte & 255).toString(16).padStart(2, "0")).join("");
}

function setupDirectEvent_(message, cutoff, history, group) {
    // Only original marketplace notifications, never quoted messages.
    if (!message || !message.payload ||
        (message.labelIds || []).some(label => ["SENT", "DRAFT", "SPAM", "TRASH"].includes(label)) ||
        !SB_GROUPS[group].platforms.includes(marketplaceForSender_(marketplaceHeader_(message, "From"))) ||
        /^\s*(?:fwd?|re):/i.test(marketplaceHeader_(message, "Subject"))) return null;
    const receipt = Number(message.internalDate);
    if (!Number.isFinite(receipt) || receipt <= 0 ||
        (history ? receipt >= cutoff : receipt < cutoff)) return null;
    const event = parseGmailMarketplaceMessage_(message, "", false);
    if (!event || !SB_GROUPS[group].platforms.includes(event.platform)) return null;
    const timestamp = Date.parse(event.timestamp);
    const original = Date.parse(marketplaceHeader_(message, "Date"));
    if (!Number.isFinite(timestamp) || timestamp < Date.UTC(2000, 0, 1) ||
        timestamp > Date.now() || (history && (!Number.isFinite(original) || timestamp !== original))) return null;
    // Use an identical identity on both historical and live paths. This
    // also prevents repeated delivery of the same RFC Message-ID.
    const messageId = marketplaceHeader_(message, "Message-ID").trim();
    const identity = messageId ? "rfc822:" + messageId : "gmail:" + message.id;
    return {
        ...event,
        id: "direct-" + setupHash_(event.platform + "|" + identity).slice(0, 40),
        historical: history || timestamp < cutoff
    };
}
function setupCursor_() {
    return {started: false, next: "", ids: [], index: 0, done: false};
}
function setupCandidate_(props, state, cursor, query) {
    while (cursor.index >= cursor.ids.length) {
        if (cursor.started && !cursor.next) {
            cursor.done = true;
            setupWrite_(props, state);
            return null;
        }
        const params = {q: query, maxResults: SB_PAGE_SIZE, includeSpamTrash: false};
        if (cursor.next) params.pageToken = cursor.next;
        const result = Gmail.Users.Messages.list("me", params);
        const next = result.nextPageToken || "";
        if (next && next === cursor.next) throw new Error("Gmail pagination did not advance");
        cursor.started = true;
        cursor.next = next;
        cursor.ids = (result.messages || []).map(row => row.id);
        cursor.index = 0;
        setupWrite_(props, state);
    }
    return cursor.ids[cursor.index];
}
function setupPreviewQuery_(cutoff, group) {
    return SB_GROUPS[group].query + " before:" + (Math.floor(cutoff / 1000) + 1);
}
function setupLiveQuery_(start, end, group) {
    return SB_GROUPS[group].query + " after:" + (Math.floor(start / 1000) - 1) +
        " before:" + (Math.floor(end / 1000) + 1);
}
function setupCount_(s, event) {
    s[event.type]++;
    if (event.type === "sale") s.cents += Math.round(event.amount * 100);
    if (!s.earliest || event.timestamp < s.earliest) s.earliest = event.timestamp;
    if (!s.latest || event.timestamp > s.latest) s.latest = event.timestamp;
}
function setupBegin_() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        let state = setupRead_(props);
        if (state.phase === "idle") {
            state = {
                account: mailboxAddress_(props.getProperty("SALEBELL_ALLOWED_ACCOUNT")),
                group: setupGroup_(props),
                phase: "preview", cutoff: Date.now(), nextSend: 0, imported: 0, liveCount: 0,
                preview: {cursor: setupCursor_(), scanned: 0, accepted: 0, rejected: 0,
                    duplicates: 0, sale: 0, offer: 0, message: 0, cents: 0, earliest: "", latest: ""},
                issue: ""
            };
            setupWrite_(props, state);
        }
        if (state.phase === "preview") setupEnsureTrigger_();
        return setupStatus_(state);
    });
}
function setupPreview_(props, state, started) {
    const s = state.preview;
    for (let n = 0; n < SB_PREVIEW_BATCH && Date.now() - started < SB_BATCH_MS; n++) {
        const id = setupCandidate_(props, state, s.cursor, setupPreviewQuery_(state.cutoff, state.group));
        if (!id) { state.phase = "review"; break; }
        if (s.scanned >= SB_CANDIDATE_MAX) {
            state.phase = "blocked"; state.issue = "Historical scan exceeds the initial safety limit. Contact the device owner."; break;
        }
        const m = Gmail.Users.Messages.get("me", id, {format: "full"});
        const event = setupDirectEvent_(m, state.cutoff, true, state.group);
        const extra = {};
        s.scanned++;
        s.cursor.index++;
        if (!event) {
            s.rejected++;
        } else {
            const key = "sb_approved_" + event.id;
            const digest = setupHash_(JSON.stringify(event));
            const previous = props.getProperty(key);
            if (previous) {
                if (previous !== digest) {
                    state.phase = "blocked"; state.issue = "Conflicting copies of a notification. Contact the device owner.";
                } else s.duplicates++;
            } else if (s.accepted >= SB_PREVIEW_MAX) {
                state.phase = "blocked"; state.issue = "More than 1,500 recognized historical notifications. Contact the device owner.";
            } else {
                // Freeze a queue of exact reviewed message IDs and content
                // hashes. Publication does not depend on a second Gmail search.
                extra[key] = digest;
                extra["sb_queue_" + s.accepted] = JSON.stringify([id, event.id]);
                s.accepted++;
                setupCount_(s, event);
            }
        }
        setupWrite_(props, state, extra);
        if (state.phase === "blocked") break;
    }
}
function setupApprove_() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        const state = setupRead_(props);
        if (state.phase !== "review") throw new Error("Complete and review the historical preview first.");
        state.phase = "import";
        state.issue = "";
        setupWrite_(props, state);
        setupEnsureTrigger_();
        return setupStatus_(state);
    });
}
function setupImport_(props, state, started) {
    if (Date.now() < state.nextSend) return;
    for (let sent = 0; sent < SB_SEND_BATCH && state.imported < state.preview.accepted &&
         Date.now() - started < SB_BATCH_MS; sent++) {
        const queue = JSON.parse(props.getProperty("sb_queue_" + state.imported) || "null");
        if (!queue) {
            state.phase = "blocked"; state.issue = "Approved import queue is incomplete."; return;
        }
        let m;
        try { m = Gmail.Users.Messages.get("me", queue[0], {format: "full"}); }
        catch (_) {
            state.issue = "A reviewed message is unavailable. Retry or contact the device owner.";
            return;
        }
        const event = setupDirectEvent_(m, state.cutoff, true, state.group);
        if (!event || event.id !== queue[1] || setupHash_(JSON.stringify(event)) !== props.getProperty("sb_approved_" + event.id)) {
            state.phase = "blocked"; state.issue = "A reviewed notification changed. No unreviewed data was published."; return;
        }
        // A burst contains at most 12 requests; consecutive batches are
        // separated by at least 65 seconds, even on a failed HTTP request.
        state.nextSend = Date.now() + SB_SEND_INTERVAL;
        setupWrite_(props, state);
        publishEmailEvent_(event, true);
        state.imported++;
        setupWrite_(props, state);
    }
    if (state.imported === state.preview.accepted) {
        state.phase = "live";
        state.liveWatermark = state.cutoff;
        state.liveCursor = null;
    }
}
function setupLive_(props, state, started) {
    if (Date.now() < state.nextSend) return;
    if (!state.liveCursor) {
        state.liveCursor = {start: Math.max(state.cutoff, state.liveWatermark - SB_OVERLAP),
            end: Date.now(), cursor: setupCursor_()};
        setupWrite_(props, state);
    }
    const scan = state.liveCursor;
    const query = setupLiveQuery_(scan.start, scan.end, state.group);
    let sent = 0;
    for (let n = 0; n < SB_PREVIEW_BATCH && sent < SB_SEND_BATCH && Date.now() - started < SB_BATCH_MS; n++) {
        const id = setupCandidate_(props, state, scan.cursor, query);
        if (!id) {
            state.liveWatermark = scan.end;
            state.liveCursor = null;
            // Old receipt IDs outside the overlap can no longer reappear.
            // Approved history hashes remain to dedupe copies crossing cutoff.
            const older = Math.max(state.cutoff, state.liveWatermark - SB_OVERLAP);
            for (const [key, val] of Object.entries(props.getProperties())) {
                if (key.startsWith("sb_received_") && Number(val) < older) props.deleteProperty(key);
            }
            break;
        }
        const messageKey = "sb_received_" + id;
        if (props.getProperty(messageKey)) { scan.cursor.index++; setupWrite_(props, state); continue; }
        const m = Gmail.Users.Messages.get("me", id, {format: "full"});
        const receipt = Number(m.internalDate);
        if (!(receipt >= scan.start && receipt <= scan.end)) {
            scan.cursor.index++; setupWrite_(props, state); continue;
        }
        const event = setupDirectEvent_(m, state.cutoff, false, state.group);
        if (event) {
            // History hashes prevent the same original message from being
            // replayed as new activity. Live event IDs dedupe on the Tab5.
            if (!props.getProperty("sb_approved_" + event.id)) {
                state.nextSend = Date.now() + SB_SEND_INTERVAL;
                setupWrite_(props, state);
                publishEmailEvent_(event, true);
                state.liveCount++;
                sent++;
            }
        }
        scan.cursor.index++;
        setupWrite_(props, state, {[messageKey]: String(receipt)});
    }
}
// One-time, opt-in repair of missing pre-activation Poshmark sales.
// Do not reset original history, live watermarks, or either account.
const SB_POSH_REPAIR_MAX = 400;

function setupRepairCloudIds_(props) {
    const username = props.getProperty("ADAFRUIT_IO_USERNAME");
    const url = "https://io.adafruit.com/api/v2/" + encodeURIComponent(username) +
        "/feeds/sale-bell-live-events/data?limit=1000";
    const response = UrlFetchApp.fetch(url, {
        method: "get", headers: {"X-AIO-Key": props.getProperty("ADAFRUIT_IO_KEY")},
        muteHttpExceptions: true, followRedirects: false
    });
    if (response.getResponseCode() !== 200) throw new Error("Cloud verification unavailable");
    const rows = JSON.parse(response.getContentText());
    const headers = Object.fromEntries(Object.entries(response.getAllHeaders())
        .map(([key, value]) => [key.toLowerCase(), String(value)]));
    // Do not assume a truncated feed is complete. This targeted repair is
    // deliberately bounded to a feed smaller than one full API page.
    const total = headers["x-pagination-total"];
    if (!Array.isArray(rows) || !/^\d+$/.test(total || "") ||
        Number(total) !== rows.length || rows.length >= 1000) {
        throw new Error("Complete cloud verification unavailable");
    }
    const ids = new Set();
    for (const row of rows) {
        const event = JSON.parse(row.value);
        if (!event || typeof event.id !== "string" || !event.id) {
            throw new Error("Cloud record cannot be verified");
        }
        ids.add(event.id);
    }
    return ids;
}

function setupRepairEvent_(message, state) {
    const event = setupDirectEvent_(message, state.cutoff, true, state.group);
    return event && event.platform === "poshmark" && event.type === "sale" ? event : null;
}

function setupRepairPreview_(props, state, started) {
    const r = state.repair;
    const cloud = setupRepairCloudIds_(props);
    const query = "from:poshmark.com before:" + (Math.floor(state.cutoff / 1000) + 1);
    for (let n = 0; n < SB_PREVIEW_BATCH && Date.now() - started < SB_BATCH_MS; n++) {
        const id = setupCandidate_(props, state, r.cursor, query);
        if (!id) { r.phase = "review"; break; }
        if (r.scanned >= SB_CANDIDATE_MAX) {
            r.phase = "blocked"; r.issue = "Repair scan limit reached. Nothing will be published."; break;
        }
        const m = Gmail.Users.Messages.get("me", id, {format: "full"});
        const event = setupRepairEvent_(m, state);
        const extra = {};
        r.scanned++;
        r.cursor.index++;
        if (event) {
            const digest = setupHash_(JSON.stringify(event));
            const key = "sb_posh_repair_seen_" + event.id;
            const previous = props.getProperty(key);
            if (previous && previous !== digest) {
                r.phase = "blocked"; r.issue = "Conflicting sale notifications. Nothing will be published.";
            } else if (previous || props.getProperty("sb_approved_" + event.id) || cloud.has(event.id)) {
                r.existing++;
            } else if (r.accepted >= SB_POSH_REPAIR_MAX) {
                r.phase = "blocked"; r.issue = "Repair exceeds the safe sale limit. Nothing will be published.";
            } else {
                extra[key] = digest;
                extra["sb_posh_repair_queue_" + r.accepted] = JSON.stringify([id, event.id, digest]);
                r.accepted++;
                r.cents += Math.round(event.amount * 100);
                if (Utilities.formatDate(new Date(event.timestamp), "America/New_York", "yyyy-MM") === r.month) {
                    r.monthSales++;
                    r.monthCents += Math.round(event.amount * 100);
                }
                if (!r.earliest || event.timestamp < r.earliest) r.earliest = event.timestamp;
                if (!r.latest || event.timestamp > r.latest) r.latest = event.timestamp;
            }
        }
        setupWrite_(props, state, extra);
        if (r.phase === "blocked") break;
    }
}

function setupRepairImport_(props, state, started) {
    const r = state.repair;
    if (Date.now() < state.nextSend) return;
    const cloud = setupRepairCloudIds_(props);
    for (let n = 0; n < SB_SEND_BATCH && r.processed < r.accepted &&
         Date.now() - started < SB_BATCH_MS; n++) {
        const queue = JSON.parse(props.getProperty("sb_posh_repair_queue_" + r.processed) || "null");
        if (!queue) {
            r.phase = "blocked"; r.issue = "Reviewed repair queue is incomplete."; return;
        }
        const m = Gmail.Users.Messages.get("me", queue[0], {format: "full"});
        const event = setupRepairEvent_(m, state);
        if (!event || event.id !== queue[1] || setupHash_(JSON.stringify(event)) !== queue[2]) {
            r.phase = "blocked"; r.issue = "A reviewed sale changed. No unreviewed sale was published."; return;
        }
        const approved = "sb_approved_" + event.id;
        if (props.getProperty(approved) || cloud.has(event.id)) {
            // Also handles an interrupted POST whose response was lost.
            r.skipped++;
        } else {
            state.nextSend = Date.now() + SB_SEND_INTERVAL;
            setupWrite_(props, state);
            publishEmailEvent_(event, true);
            cloud.add(event.id);
            r.published++;
        }
        r.processed++;
        // Durable history identity prevents future live scans replaying it.
        setupWrite_(props, state, {[approved]: queue[2]});
    }
    if (r.processed === r.accepted) r.phase = "complete";
}

function setupRepairWorker_(props, state, started) {
    const r = state.repair;
    if (state.group !== "RESALE" || !r || Date.now() - started >= SB_BATCH_MS) return;
    if (!["preview", "import"].includes(r.phase)) return;
    r.issue = "";
    try {
        if (r.phase === "preview") setupRepairPreview_(props, state, started);
        else setupRepairImport_(props, state, started);
        setupWrite_(props, state);
    } catch (_) {
        // Keep the ordinary account live even if the repair needs to retry.
        // Reload the last persisted cursor; never advance after a failed POST.
        const saved = setupRead_(props);
        saved.repair.issue = "Repair verification or publication temporarily unavailable. Retrying safely; live alerts remain enabled.";
        setupWrite_(props, saved);
        Object.assign(state, saved);
    }
}

function beginPoshmarkRepair() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        const state = setupRead_(props);
        if (state.phase !== "live" || state.group !== "RESALE") {
            throw new Error("An active resale account is required.");
        }
        if (!state.repair) {
            state.repair = {phase:"preview", cursor:setupCursor_(), scanned:0, existing:0,
                accepted:0, cents:0,
                month:Utilities.formatDate(new Date(state.cutoff), "America/New_York", "yyyy-MM"),
                monthSales:0, monthCents:0,
                earliest:"", latest:"", processed:0, published:0, skipped:0, issue:""};
            setupWrite_(props, state);
        }
        setupEnsureTrigger_();
        return setupStatus_(state);
    });
}

function approvePoshmarkRepair() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        const state = setupRead_(props);
        if (state.phase !== "live" || state.group !== "RESALE" ||
            !state.repair || state.repair.phase !== "review") {
            throw new Error("Complete and review the Poshmark repair preview first.");
        }
        state.repair.phase = state.repair.accepted ? "import" : "complete";
        setupWrite_(props, state);
        setupEnsureTrigger_();
        return setupStatus_(state);
    });
}

function onboardingWorker_() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) return;
    try {
        const props = authorizeTrigger_();
        const state = setupRead_(props);
        if (!["preview", "import", "live"].includes(state.phase)) return;
        const started = Date.now();
        state.issue = "";
        try {
            if (state.phase === "preview") setupPreview_(props, state, started);
            else if (state.phase === "import") setupImport_(props, state, started);
            else {
                setupLive_(props, state, started);
                setupRepairWorker_(props, state, started);
            }
            state.updated = new Date().toISOString();
            setupWrite_(props, state);
            if (state.phase === "review" || state.phase === "blocked") setupStopTrigger_();
        } catch (_) {
            // Never expose raw Gmail response bodies or credentials to the UI.
            const saved = setupRead_(props);
            saved.issue = "Temporary sync error. The next batch will retry without changing the event IDs.";
            saved.updated = new Date().toISOString();
            setupWrite_(props, saved);
        }
    } finally { lock.releaseLock(); }
}
function getSetupStatus() {
    return setupStatus_(setupRead_(authorizeSetup_()));
}
function beginSetup() { return setupBegin_(); }
function approveSetup() { return setupApprove_(); }
function pauseSetup() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        const state = setupRead_(props);
        if (["preview", "import", "live"].includes(state.phase)) {
            state.resumePhase = state.phase; state.phase = "paused";
            setupWrite_(props, state);
            setupStopTrigger_();
        }
        return setupStatus_(state);
    });
}
function resumeSetup() {
    return setupLock_(() => {
        const props = authorizeSetup_();
        const state = setupRead_(props);
        if (state.phase === "paused" && ["preview", "import", "live"].includes(state.resumePhase)) {
            state.phase = state.resumePhase; state.issue = "";
            setupWrite_(props, state);
        }
        if (["preview", "import", "live"].includes(state.phase)) setupEnsureTrigger_();
        return setupStatus_(state);
    });
}
function doGet() {
    try { authorizeSetup_(); }
    catch (_) {
        return HtmlService.createHtmlOutput(
            "<h2>Sale Bell setup is unavailable</h2><p>Sign in to the approved Gmail account and ensure you granted the required permissions. If this persists, ask the device owner.</p>"
        ).setTitle("The Sale Bell");
    }
    return HtmlService.createHtmlOutputFromFile("Setup").setTitle("The Sale Bell")
        .addMetaTag("viewport", "width=device-width, initial-scale=1");
}
