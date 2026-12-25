// One-time historical import. Live alerts remain a separate workflow.
// Only explicitly labeled mail is read. No messages or labels are modified.
const SB_HISTORY_MAX_EVENTS = 1500;
const SB_HISTORY_MAX_CANDIDATES = 5000;
const SB_HISTORY_PAGE_SIZE = 50;
const SB_HISTORY_PREVIEW_BATCH = 150;
const SB_HISTORY_PUBLISH_BATCH = 30;
const SB_HISTORY_INTERVAL_MS = 4500;
const SB_HISTORY_RUN_MS = 220000;

function historyConfig() {
    const props = PropertiesService.getScriptProperties();
    const mode = props.getProperty("SALEBELL_HISTORY_MODE");
    if (mode !== "DEMO" && mode !== "LIVE") {
        throw new Error("Set SALEBELL_HISTORY_MODE to DEMO or LIVE");
    }
    const label = mode === "DEMO" ? "SaleBell-Samples" : "SaleBell-History";
    const labelId = marketplaceLabelMap().get(label);
    if (!labelId) throw new Error("Missing Gmail label: " + label);
    let cutoff = null;
    if (mode === "LIVE") {
        const raw = props.getProperty("SALEBELL_HISTORY_CUTOFF");
        cutoff = Date.parse(raw || "");
        if (!Number.isFinite(cutoff) || cutoff > Date.now() ||
            new Date(cutoff).toISOString() !== raw) {
            throw new Error("Set SALEBELL_HISTORY_CUTOFF to the receiving project's exact live start time (UTC ISO)");
        }
        // Do not use this importer to rescan a running receiving project.
        if (props.getProperty("SALEBELL_LIVE_ENABLED") === "true") {
            throw new Error("Use a separate historical project in the original mailbox");
        }
    }
    return {
        props, mode, labelId, cutoff,
        prefix: "sb_history_v1_" + mode.toLowerCase() + "_",
        config: JSON.stringify([mode, labelId, cutoff]),
        trusted: props.getProperty("SALEBELL_TRUSTED_FORWARDER") || ""
    };
}

function historyHash(value) {
    const bytes = Utilities.computeDigest(
        Utilities.DigestAlgorithm.SHA_256, value, Utilities.Charset.UTF_8
    );
    return [...bytes].map(byte => (byte & 255).toString(16).padStart(2, "0")).join("");
}

function historicalEvent(message, config) {
    if (!message || !(message.labelIds || []).includes(config.labelId)) return null;
    // Production history is read directly from the original mailbox, never
    // from a forwarded sample. A demo may use the explicitly trusted samples.
    if (config.mode === "LIVE" &&
        (!marketplaceForSender(marketplaceHeader(message, "From")) ||
         /^\s*(?:fwd?|re):/i.test(marketplaceHeader(message, "Subject")))) return null;

    const parsed = parseGmailMarketplaceMessage(
        message, config.mode === "DEMO" ? config.trusted : "", config.mode === "DEMO"
    );
    if (!parsed) return null;
    const time = Date.parse(parsed.timestamp);
    if (!Number.isFinite(time) || time < Date.UTC(2000, 0, 1) ||
        time > Date.now()) return null;
    // The receiving service processes event timestamps >= this same cutoff.
    if (config.mode === "LIVE") {
        const originalTime = Date.parse(marketplaceHeader(message, "Date"));
        // Missing or implausible dates are not safe for historical reports.
        if (!Number.isFinite(originalTime) || originalTime !== time ||
            time > Number(message.internalDate) + 300000 || time >= config.cutoff) return null;
    }

    // Message-ID identifies copies of the same original email where available.
    // Different notifications about the same transaction may need reconciliation.
    const originalId = config.mode === "LIVE"
        ? marketplaceHeader(message, "Message-ID").trim() : "";
    const identity = originalId
        ? "rfc822:" + originalId : "gmail:" + message.id;
    return {
        ...parsed,
        id: (config.mode === "DEMO" ? "hist-demo-" : "hist-live-") +
            historyHash(parsed.platform + "|" + identity).slice(0, 40),
        itemName: config.mode === "DEMO"
            ? "Historical " + parsed.type + " test" : parsed.itemName,
        source: config.mode === "DEMO" ? "marketplace-email-test" : "marketplace-email",
        historical: true
    };
}

function historyState(config, phase) {
    const key = config.prefix + phase;
    const raw = config.props.getProperty(key);
    if (raw) {
        const state = JSON.parse(raw);
        if (state.config !== config.config) {
            throw new Error("Historical configuration changed. Keep the original label and cutoff.");
        }
        return state;
    }
    return {
        config: config.config, started: false, next: "", ids: [], index: 0,
        done: false, blocked: false,
        scanned: 0, rejected: 0, duplicates: 0, conflicts: 0, unreviewed: 0,
        sale: 0, offer: 0, message: 0, cents: 0,
        earliest: "", latest: "",
        platforms: {poshmark: 0, depop: 0, vinted: 0, ebay: 0}
    };
}

function historySave(config, phase, state, extra = {}) {
    config.props.setProperties({
        [config.prefix + phase]: JSON.stringify(state),
        ...extra
    });
}

function historyCandidate(config, phase, state) {
    // Store page IDs and row offset rather than depending on a mutable list
    // index or repeating an entire page after a successful API write.
    while (state.index >= state.ids.length) {
        if (state.started && !state.next) {
            state.done = true;
            historySave(config, phase, state);
            return null;
        }
        const params = {
            labelIds: [config.labelId], maxResults: SB_HISTORY_PAGE_SIZE,
            includeSpamTrash: false
        };
        if (state.next) params.pageToken = state.next;
        const page = Gmail.Users.Messages.list("me", params);
        if (page.nextPageToken && page.nextPageToken === state.next) {
            throw new Error("History pagination did not advance");
        }
        state.started = true;
        state.next = page.nextPageToken || "";
        state.ids = (page.messages || []).map(row => row.id);
        state.index = 0;
        historySave(config, phase, state);
    }
    return state.ids[state.index];
}

function historyCount(state, event) {
    state[event.type]++;
    state.platforms[event.platform]++;
    if (event.type === "sale") state.cents += Math.round(event.amount * 100);
    if (!state.earliest || event.timestamp < state.earliest) state.earliest = event.timestamp;
    if (!state.latest || event.timestamp > state.latest) state.latest = event.timestamp;
}

function historyEventCount(state) {
    return state.sale + state.offer + state.message;
}

function historySummary(phase, state) {
    console.log("Historical " + phase + ": " +
        (state.blocked ? "BLOCKED" : state.done ? "COMPLETE" : "MORE TO PROCESS"));
    console.log("Candidates scanned: " + state.scanned);
    console.log("Unique sales: " + state.sale + " ($" + (state.cents / 100).toFixed(2) + ")");
    console.log("Unique offers: " + state.offer);
    console.log("Unique messages: " + state.message);
    console.log("By marketplace: " + JSON.stringify(state.platforms));
    console.log("Original date range: " + (state.earliest || "--") + " to " + (state.latest || "--"));
    console.log("Unsupported or outside cutoff: " + state.rejected);
    console.log("Repeated notification IDs: " + state.duplicates);
    console.log("Conflicting IDs: " + state.conflicts);
    console.log("Not in approved preview: " + state.unreviewed);
    if (state.blocked) console.log("Stop: review the limit or conflict before importing.");
}

// Read-only preview may be rerun to continue after the bounded batch.
// The preview records only hashes, counts and dates in Script Properties.
function previewHistoricalImport() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) throw new Error("Another Sale Bell task is running");
    try {
        const config = historyConfig();
        const state = historyState(config, "preview");
        const start = Date.now();
        let count = 0;
        while (!state.done && !state.blocked && count < SB_HISTORY_PREVIEW_BATCH &&
               Date.now() - start < SB_HISTORY_RUN_MS) {
            const id = historyCandidate(config, "preview", state);
            if (!id) break;
            if (state.scanned >= SB_HISTORY_MAX_CANDIDATES) {
                state.blocked = true;
                historySave(config, "preview", state);
                break;
            }
            const message = Gmail.Users.Messages.get("me", id, {format: "full"});
            const event = historicalEvent(message, config);
            const extra = {};
            state.scanned++;
            state.index++;
            count++;
            if (!event) {
                state.rejected++;
            } else {
                const key = config.prefix + "approved_" + event.id;
                const digest = historyHash(JSON.stringify(event));
                const prior = config.props.getProperty(key);
                if (prior) {
                    if (prior === digest) state.duplicates++;
                    else {
                        state.conflicts++;
                        state.blocked = true;
                    }
                } else if (historyEventCount(state) >= SB_HISTORY_MAX_EVENTS) {
                    state.blocked = true;
                } else {
                    historyCount(state, event);
                    extra[key] = digest;
                }
            }
            historySave(config, "preview", state, extra);
        }
        historySummary("preview", state);
        console.log("Preview only: 0 events published");
    } finally {
        lock.releaseLock();
    }
}

// Import only the exact events approved by the completed preview. The event
// ID and original timestamp do not change on retry. Firmware deduplicates.
function publishHistoricalImport() {
    const lock = LockService.getScriptLock();
    if (!lock.tryLock(1000)) throw new Error("Another Sale Bell task is running");
    try {
        const config = historyConfig();
        const preview = historyState(config, "preview");
        if (!preview.done || preview.blocked) throw new Error("Complete a successful historical preview first");
        if (config.props.getProperty("SALEBELL_HISTORY_APPROVED") !== "true") {
            throw new Error("Review the preview and set SALEBELL_HISTORY_APPROVED to true");
        }
        const state = historyState(config, "import");
        if (state.blocked) throw new Error("Historical import is blocked; review its status");
        const start = Date.now();
        let count = 0;
        let published = 0;
        while (!state.done && !state.blocked && published < SB_HISTORY_PUBLISH_BATCH &&
               count < SB_HISTORY_PREVIEW_BATCH && Date.now() - start < SB_HISTORY_RUN_MS) {
            if (config.props.getProperty("SALEBELL_HISTORY_APPROVED") !== "true") break;
            const id = historyCandidate(config, "import", state);
            if (!id) break;
            if (state.scanned >= SB_HISTORY_MAX_CANDIDATES) {
                state.blocked = true;
                historySave(config, "import", state);
                break;
            }
            const message = Gmail.Users.Messages.get("me", id, {format: "full"});
            const event = historicalEvent(message, config);
            const extra = {};
            if (!event) {
                state.rejected++;
            } else {
                const key = config.prefix + "approved_" + event.id;
                const digest = historyHash(JSON.stringify(event));
                const approved = config.props.getProperty(key);
                const sentKey = config.prefix + "sent_" + event.id;
                if (approved !== digest) {
                    state.unreviewed++;
                    state.blocked = true;
                } else if (config.props.getProperty(sentKey)) {
                    state.duplicates++;
                } else {
                    // A failed/ambiguous write leaves this row pending, so
                    // retrying uses the same firmware-deduplicated ID.
                    publishEmailEvent(event, config.mode === "LIVE");
                    historyCount(state, event);
                    extra[sentKey] = "1";
                    published++;
                }
            }
            state.index++;
            state.scanned++;
            count++;
            historySave(config, "import", state, extra);
            if (Object.keys(extra).length) Utilities.sleep(SB_HISTORY_INTERVAL_MS);
        }
        if (state.done && historyEventCount(state) !== historyEventCount(preview)) {
            state.blocked = true;
            historySave(config, "import", state);
        }
        historySummary("import", state);
        console.log("Published during this run: " + published);
        console.log("Approved event count: " + historyEventCount(preview));
        if (state.done && !state.blocked) {
            config.props.setProperty("SALEBELL_HISTORY_APPROVED", "false");
            console.log("Historical import finished. Compare device totals with the preview.");
        }
    } finally {
        lock.releaseLock();
    }
}
