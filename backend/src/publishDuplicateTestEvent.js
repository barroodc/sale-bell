import { publishMarketplaceEvent } from "./services/eventPublisher.js";

const event = {
    id: "demo-dedupe-001",
    platform: "depop",
    type: "sale",
    itemName: "Vintage Shoulder Bag",
    amount: 20,
    currency: "USD",
    timestamp: "2026-12-11T17:45:00Z"
};

try {
    await publishMarketplaceEvent(event);

    console.log("Duplicate test event published successfully");
} catch (error) {
    console.error(error.message);
    process.exitCode = 1;
}