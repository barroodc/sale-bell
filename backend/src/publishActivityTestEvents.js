import { publishMarketplaceEvent } from "./services/eventPublisher.js";
import { randomUUID } from "node:crypto";

const events = [
    {
        id: "demo-" + randomUUID(),
        platform: "poshmark",
        type: "offer",
        itemName: "Vintage Leather Jacket",
        amount: 35,
        currency: "USD",
        timestamp: new Date().toISOString()
    },
    {
        id: "demo-" + randomUUID(),
        platform: "vinted",
        type: "message",
        itemName: null,
        amount: null,
        currency: null,
        timestamp: new Date().toISOString()
    }
];

try {
    for (const event of events) {
        await publishMarketplaceEvent(event);

        console.log("Published:", event.platform, event.type);

        // Give the device time to process each event
        await new Promise(resolve => setTimeout(resolve, 3000));
    }
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}