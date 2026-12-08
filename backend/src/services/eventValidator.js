
export function validateMarketplaceEvent(event) {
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