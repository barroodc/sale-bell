export const mockEmails = [
    {
        id: "test-001",
        subject: "[Sale Bell Test] eBay sale notification",
        body: `Marketplace: eBay
Event: Sale
Order ID: TEST-001
Item: Vintage Leather Jacket
Sale price: $65.00
Currency: USD`,
        receivedAt: "2026-12-09T17:00:00Z"
    },
    {
        id: "test-002",
        subject: "[Sale Bell Test] Poshmark sale notification",
        body: `Marketplace: Poshmark 
Event: Sale
Order ID: TEST-002
Item: Vintage Denim Jacket
Sale price: $45.00
Currency: USD`,
        receivedAt: "2026-12-02T08:14:27Z"
    },
    {
        id: "test-003",
        subject: "[Sale Bell Test] Amazon sale notification",
        body: `Marketplace: Amazon
Event: Sale
Order ID: TEST-003
Item: Black Shirt
Sale price: $25.00
Currency: USD`,
        receivedAt: "2026-12-05T19:42:09Z"
    }
];