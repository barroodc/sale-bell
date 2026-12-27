    export function parseEmailBody(body) {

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

function mailboxAddress(value) {
    if (typeof value !== "string") return "";
    const match = value.trim().match(/(?:<([^<>]+)>|^([^<>]+)$)$/);
    const address = match ? (match[1] || match[2]).trim().toLowerCase() : "";
    return /^[a-z0-9.!#$%&'*+/=?^_~-]+@[a-z0-9.-]+\.[a-z]{2,}$/.test(address)
        ? address : "";
}

function marketplaceForSender(from) {
    const address = mailboxAddress(from);
    if (!address) return null;
    const domain = address.split("@")[1];
    for (const root of Object.keys(MARKETPLACE_DOMAINS)) {
        if (domain === root || domain.endsWith("." + root)) return MARKETPLACE_DOMAINS[root];
    }
    return null;
}

function normalizeText(value) {
    return typeof value === "string"
        ? value.normalize("NFKC").replace(/[‘’]/g, "'").replace(/[“”]/g, '"')
            .replace(/[\u200B-\u200D\uFEFF]/g, "").replace(/\s+/g, " ").trim()
        : "";
}

function cleanItem(value, fallback) {
    const item = normalizeText(value)
        .replace(/\[(?:https?:\/\/|mailto:)[^\]]+\]/gi, "")
        .replace(/https?:\/\/\S+/gi, "")
        .replace(/^[\s"'*]+|[\s"'*]+$/g, "").trim();
    // Limit what reaches the LCD and do not transmit URLs or message text.
    return item ? item.slice(0, 180) : fallback;
}

function toMoney(value) {
    const normalized = normalizeText(value);
    if (!new RegExp("^" + MONEY_PATTERN + "$", "i").test(normalized)) return null;
    const amount = Number(normalized.replace(/[^\d.]/g, ""));
    return Number.isFinite(amount) && amount >= 0 && amount <= 1000000 ? amount : null;
}

// Repeated identical labels are normal in marketplace emails. Conflicting
// amounts are ambiguous and must be rejected rather than guessed.
function labeledMoney(body, labelPattern) {
    const matches = [...body.matchAll(new RegExp(labelPattern + "\\s*:?\\s*(" + MONEY_PATTERN + ")", "gi"))];
    const amounts = [...new Set(matches.map(match => toMoney(match[1])))];
    return amounts.length === 1 && amounts[0] !== null ? amounts[0] : null;
}

function oneMoney(section) {
    const matches = [...section.matchAll(new RegExp("(?<![A-Za-z0-9$])(" + MONEY_PATTERN + ")", "gi"))];
    const amounts = [...new Set(matches.map(match => toMoney(match[1])))];
    return amounts.length === 1 && amounts[0] !== null ? amounts[0] : null;
}

function originalNotification(email) {
    if (typeof email.body !== "string" || typeof email.subject !== "string") return null;
    const directlyFromMarketplace = marketplaceForSender(email.from);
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
        const envelope = readForwardedEnvelope(body);
        if (!envelope) return null;
        const platform = marketplaceForSender(envelope.from);
        if (platform && !/^\s*(?:fwd?|re):/i.test(envelope.subject)) {
            return { platform, subject: envelope.subject, body: envelope.body,
                timestamp: envelope.timestamp };
        }
        if (!mailboxAddress(envelope.from) || !/^\s*fwd?:/i.test(envelope.subject)) return null;
        body = envelope.body;
    }
    return null;
}

function readForwardedEnvelope(body) {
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
function poshmarkOrderRowAmount(body, item) {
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
    return match ? toMoney(match[1]) : null;
}

function poshmarkNotification(subject, body) {
    const sale = subject.match(/^(.+?)\s+just sold to\s+@\S+\s+on Poshmark!?$/i);
    if (sale && /\byou just sold\b/i.test(body)) {
        const item = sale[1].replace(/^"(.+)"$/, "$1").trim();
        if (!item) return null;
        // Item Price is the gross merchandise price, not Your Earnings.
        const section = body.match(/\bItem\s+Price\b\s*:?([\s\S]{0,1200}?)(?=\bYour Earnings\b|$)/i);
        const amount = section ? oneMoney(section[1]) : poshmarkOrderRowAmount(body, item);
        return amount === null ? null : { type: "sale", itemName: cleanItem(item, "Poshmark item"), amount };
    }

    const offer = subject.match(/^New (?:buyer )?(?:counter\s*offer|offer) on (?:your\s+)?(.+?)\s+from\s+@\S+$/i);
    if (offer && /\b(?:made a (?:new buyer )?(?:counter\s*offer|offer)|new buyer (?:counter\s*offer|offer))\b/i.test(body)) {
        const amount = labeledMoney(body, "\\bNew Offer\\b");
        return amount === null ? null : { type: "offer", itemName: cleanItem(offer[1], "Poshmark item"), amount };
    }

    if (/^New message from\s+@\S+$/i.test(subject) && /\bhas sent you a message\b/i.test(body)) {
        const item = body.match(/\bhas sent you a message about your recent sale\s+(.+?)\.(?=\s|$)/i);
        return { type: "message", itemName: cleanItem(item && item[1], "Marketplace message"), amount: null };
    }
    return null;
}

function depopNotification(subject, body) {
    const sale = /^(?:Your USPS shipping label and sale confirmation for\b|You've made a sale on Depop!)/i.test(subject);
    if (sale && /\bYou've made a sale!/i.test(body)) {
        const amount = labeledMoney(body, "\\bItem price\\b");
        if (amount === null) return null;
        const item = body.match(new RegExp("\\bSale details\\s*:?\\s*(.{1,240}?)\\s+(" + MONEY_PATTERN + ")", "i"));
        return { type: "sale", itemName: cleanItem(item && item[1], "Depop item"), amount };
    }

    // Depop offer emails may omit the listing title. Preserve the amount
    // and show a generic item label rather than inventing a listing name.
    const ordinary = /\bYou've got an offer\b/i.test(body) &&
        /\bjust made you an offer of\b/i.test(body);
    const counter = /\bhas sent you a counter\s*offer\b/i.test(subject) &&
        /\b(?:just sent you a new offer of|has sent you a counter\s*offer of)\b/i.test(body);
    if (ordinary || counter) {
        const amount = labeledMoney(body, ordinary ? "\\bjust made you an offer of\\b"
            : "\\b(?:just sent you a new offer of|has sent you a counter\\s*offer of)\\b");
        return amount === null ? null : { type: "offer", itemName: "Depop item", amount };
    }
    // Depop's app-only direct messages are not supported by this parser.
    return null;
}

function vintedNotification(subject, body) {
    if (/^You sold an item on Vinted!?$/i.test(subject)) {
        const sale = body.match(new RegExp("\\bhas bought\\s+(.{1,280}?)\\s+(" + MONEY_PATTERN + ")\\s+We will transfer the buyer's payment", "i"));
        if (!sale) return null;
        const amount = toMoney(sale[2]);
        return amount === null ? null : { type: "sale", itemName: cleanItem(sale[1], "Vinted item"), amount };
    }
    const offer = body.match(/\bjust offered to buy\s+(.+?)\s+for a lower price\b/i);
    if (offer) {
        const amount = labeledMoney(body, "\\bNew offer\\b");
        return amount === null ? null : { type: "offer", itemName: cleanItem(offer[1], "Vinted item"), amount };
    }
    if (/^You have a new message!?$/i.test(subject) && /\bYou've received a message from\b/i.test(body)) {
        // The message preview is not needed for the bell.
        return { type: "message", itemName: "Marketplace message", amount: null };
    }
    return null;
}

function ebayNotification(subject, body) {
    const sale = subject.match(/^You made the sale for\s+(.+)$/i);
    if (sale && /\byour item has sold!/i.test(body)) {
        const amount = labeledMoney(body, "\\bSold");
        return amount === null ? null : { type: "sale", itemName: cleanItem(sale[1], "eBay item"), amount };
    }

    const offered = subject.match(new RegExp("(?:^|\\b)You have a new offer:\\s*(" + MONEY_PATTERN + ")\\s+for\\s+(.+)$", "i"));
    const counter = subject.match(new RegExp("\\bBuyer made a counteroffer:\\s*(" + MONEY_PATTERN + ")\\s+for\\s+(.+)$", "i"));
    const match = counter || offered;
    if (match) {
        const amount = labeledMoney(body, counter ? "\\bCounteroffer" : "\\bOffer");
        if (amount === null || amount !== toMoney(match[1])) return null;
        return { type: "offer", itemName: cleanItem(match[2].replace(/\s*\(\d+\)\s*$/, ""), "eBay item"), amount };
    }

    const message = subject.match(/^.+?\s+sent a message about\s+(.+)$/i);
    const returnMessage = /^Return\s+\S+:\s*You have a message$/i.test(subject);
    if ((message || returnMessage) && /\b(?:New message from|You received a message|sent you a message about)\b/i.test(body)) {
        return { type: "message", itemName: message
            ? cleanItem(message[1].replace(/\s*#\d+\s*$/, ""), "Marketplace message")
            : "Marketplace message", amount: null };
    }
    return null;
}

export function parseMarketplaceNotification(email) {
    if (!email || typeof email !== "object") return null;
    const original = originalNotification(email);
    if (!original || !Number.isFinite(Date.parse(original.timestamp))) return null;
    const subject = normalizeText(original.subject);
    const body = normalizeText(original.body);
    if (!subject || !body) return null;
    const handlers = {
        poshmark: poshmarkNotification,
        depop: depopNotification,
        vinted: vintedNotification,
        ebay: ebayNotification
    };
    const result = handlers[original.platform](subject, body);
    if (!result) return null;
    return { platform: original.platform, ...result,
        currency: result.amount === null ? null : "USD", timestamp: original.timestamp,
        source: "marketplace-email" };
}
