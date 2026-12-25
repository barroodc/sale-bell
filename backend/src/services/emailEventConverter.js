import { parseEmailBody, parseMarketplaceNotification } from "./emailParser.js";

    export function emailToMarketplaceEvent(email) {

    if (email === null || typeof email !== "object" || Array.isArray(email)) {
        return null;
    }

    if (typeof email.id !== "string" || email.id.trim().length === 0 || typeof email.receivedAt !== "string" ||
        email.receivedAt.trim().length === 0) {
        return null;
    }

    // Synthetic test fixtures are deliberately distinct from real notifications.
    if (typeof email.subject !== "string" || !email.subject.startsWith("[Sale Bell Test]")) {
        const parsed = parseMarketplaceNotification(email);
        return parsed ? { id: "email-" + email.id, ...parsed } : null;
    }

    const parsedInformation = parseEmailBody(email.body);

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