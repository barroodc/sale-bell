import { randomUUID } from "node:crypto";
import { publishMarketplaceEvent } from "./services/eventPublisher.js";

const testEvent = {
    id: `demo-${randomUUID()}`,
    platform: "ebay",
    type: "sale",
    itemName: "Vintage Leather Jacket",
    amount: 65,
    currency: "USD",
    timestamp: new Date().toISOString()
};

try {
    await publishMarketplaceEvent(testEvent);

    console.log("Event published successfully!");
    console.log(testEvent);

} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}