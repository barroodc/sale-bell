

export function createMarketplaceEvent(eventData) {
    const {id, platform, type, itemName = null, amount = null, currency = null, timestamp} = eventData;
    return {id, platform, type, itemName, amount, currency, timestamp};
}