import { validateMarketplaceEvent } from "./eventValidator.js";

export async function publishMarketplaceEvent(event) {

    // Reject invalid events before sending them
    if (!validateMarketplaceEvent(event)) {
        throw new Error("Cannot publish an invalid event");
    }

    // Retrieve our credentials
    const username = process.env.ADAFRUIT_IO_USERNAME;
    const apiKey = process.env.ADAFRUIT_IO_KEY;
    const feedKey = process.env.ADAFRUIT_IO_FEED_KEY;

    // Make sure the credentials exist
    if (!username || !apiKey || !feedKey) {
        throw new Error("Missing Adafruit IO configuration");
    }

    // Build the destination URL
    const url = `https://io.adafruit.com/api/v2/${encodeURIComponent(username)}/feeds/${encodeURIComponent(feedKey)}/data`;

    // Send the event
    const response = await fetch(url, {
        method: "POST",
        headers: {
            "Content-Type": "application/json",
            "X-AIO-Key": apiKey
        },
        body: JSON.stringify({
            value: JSON.stringify(event)
        }),
        signal: AbortSignal.timeout(10000)
    });

    // Check whether the request succeeded
    if (!response.ok) {
        throw new Error(`Publishing failed: HTTP ${response.status}`);
    }

    return await response.json();
}