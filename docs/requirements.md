# Product requirements

**Document status:** Draft v0.1 · November 29, 2026

## 1. Objective

Give a single seller a simple, portable view of resale activity across Poshmark, Depop, Vinted and eBay without needing to constantly check multiple apps. Prioritize reliability, discretion and a polished gift experience over breadth of automation.
## 2. Scope and acceptance criteria

Priority definitions: **P0** = Level 1 core; **P1** = Level 1 stretch or Level 2; **P2** = future, not committed. Conditional P0 requirements depend on validated marketplace event availability; unsupported features must be labeled honestly rather than simulated as live functionality.

| ID | Priority | Requirement | Acceptance criteria |
|---|---|---|---|
| FR-01 | P0 | Sale alerts | A valid new sale creates one inbox entry, updates totals once and triggers the selected sale alert in Home Mode. Platform is shown; missing item or amount displays as unavailable. |
| FR-02 | P0 conditional | Offer alerts | Supported incoming offers create a distinct notification with available price/item details. Offers never increase sales totals. |
| FR-03 | P0 conditional | Message alerts | Supported message events create a discreet inbox entry; previews are opt-in and hidden in Work Mode. No reply capability implied. |
| FR-04 | P0 | Dashboard and inbox | Show weekly gross sales, items sold, marketplace totals, personal best, unread alert counts and connection status; acknowledge alerts locally without changing marketplace read state. |
| FR-05 | P0 | Reports | Weekly and monthly reports use the same canonical sales ledger, with correct boundaries, counts and totals. Missing amounts are flagged. |
| FR-06 | P0 | Personal records | Compute highest single sale, best day/week/month and longest selling streak from tracked history. Only a strictly greater eligible record triggers a celebration; initialization and imports do not spam alerts. |
| FR-07 | P0 | Notification modes | One-tap mute/Work Mode silences audio immediately and hides private previews; Sleep Mode turns screen off and suppresses sounds while processing continues. Settings persist across restart. |
| FR-08 | P0 | Event sounds | Distinguishable sounds for sale, offer, message and record; reminders respect mute and volume. No external audio hardware required. |
| FR-09 | P0 | Power and connectivity | Display battery/charging and connection status when supported; configurable brightness; recover from network interruptions. |
| FR-10 | P1 (Level 1 stretch) | Listing visibility reminders | Configure a cadence per marketplace, record manual completion timestamps and defer intrusive reminders in quiet modes. No automatic refresh or paid promotion in MVP. |
| FR-11 | P1 | Cross-listed inventory | Associate one physical item with one or more marketplace listings using explicit mappings; ambiguous matches require user confirmation. |
| FR-12 | P1 | Delisting checklist | On a matched sale, flag other active listings for removal; provide direct links in the companion app and manual confirmations. Never report a listing removed without confirmation. |
| FR-13 | P1 | Closet Manager | Show active inventory, last reviewed timestamps, stale listings and pending delisting/visibility tasks. |
| FR-14 | P1 | Companion website | Mobile-friendly authenticated view of inventory, links, reports and settings; no provider secrets in browser code. |
| FR-15 | P1 | Scheduled quiet hours | Support configurable local-time intervals including overnight ranges; manual override wins until explicitly cleared or expiry. |
| FR-16 | P1 | Additional achievements | Milestones such as first sale, 100 items sold and $1,000 month, once each. |
| FR-17 | P2 gated | Automatic delisting | Allowed only following marketplace authorization verification, seller opt-in, exact listing mapping, dry run and status reconciliation. |
| FR-18 | P2 gated | Automatic listing refresh | Use only supported, authorized per-marketplace operations; preview eligibility and effects, never silently buy boosts or recreate sold listings. |
| FR-19 | P2 | Extended analytics | Historical import, fees, profit and richer trends; no estimates labeled as actual payout. |
| FR-20 | P2 gated | Marketplace interactions | Accept/counter offers or reply to messages only if verified authorized APIs and explicit user confirmation are available. |

## 3. Non-functional requirements

- **Reliability:** Idempotent event processing and durable storage before publishing. Duplicate emails/webhooks and reconnects must not inflate totals or replay celebrations.
- **Latency:** Aim for a device alert within five minutes of a supported notification arriving at the ingestion source under healthy conditions. This is a proposed target, not a platform SLA; measure actual performance.
- **Offline behavior:** Display stale/offline status and last successful sync; recover missed data through bounded reconciliation. Never imply live status when disconnected.
- **Privacy:** Minimize personal data; exclude buyer addresses, shipping labels and credentials. Camera and microphone are not used by this project. No previews by default.
- **Security:** TLS, private storage, authenticated endpoints, least-privilege credentials and redacted logs. See [Security](../SECURITY.md).
- **Usability:** Touch targets sized for comfortable use on a 5-inch display, clear contrast, no reliance on color alone and one-tap sound suppression.
- **Maintainability:** Separate provider adapters, business logic and device rendering. Validate data contracts and document dependency versions after testing.
- **Cost:** Prefer free tiers for MVP; subscriptions, hosting and optional accessories require separate approval. No purchase or paid action triggered by firmware.

## 4. Reporting rules (proposed defaults)

- Currency: USD initially. Store amounts as integer cents; exclude unsupported currencies from USD totals rather than silently converting.
- Report period: America/New_York by default, configurable later; Monday-start calendar weeks and calendar months, local day boundaries. Store timestamps in UTC.
- Gross sales: item selling price excluding buyer-paid shipping/taxes when separately known, before marketplace fees. Unknown values remain null, not zero; show incomplete totals if necessary.
- Sales count: distinct qualifying confirmed sale/order-line records. If item quantity is unknown, show sales count rather than inventing an items-sold count. Exclude canceled/refunded sales when verified and recompute totals/records. Partial refunds and exact settlement accounting are later enhancements.
- Records: based on tracked history from activation unless historical data is imported. Use current qualifying data; recalculate after corrections without a new celebration.
- Streak: consecutive local calendar days with at least one qualifying sale. No historical claims before tracking starts.

## 5. Dependencies and open decisions

| Question | Status / impact |
|---|---|
| Tab5 kit includes battery? | Expected for battery-inclusive kit; confirm package contents and charging behavior on arrival. |
| Seller email provider and permissions | Not yet confirmed; Gmail/Apps Script is conditional. |
| Sale/offer/message delivery coverage | Validate samples per marketplace before declaring support. |
| FLUF plan, US availability, authorization, runtime requirements | Inquiry sent; response pending. No subscription committed. |
| Exact listing refresh action on each platform | Not verified; sharing, editing, relisting and paid boosts are distinct. |
| UI graphics framework | M5GFX baseline; LVGL optional pending performance and compatibility. |
| Historical import and source of truth for refunds | Deferred until after MVP or verified provider support. |
| Retention and privacy preferences | Confirm at onboarding; minimize retained data. |

## 6. Out of scope for Christmas

Guaranteed real-time updates, fully automatic marketplace writes, scraping or unauthorized bots, paid listing boosts, native iOS/Android app, full bookkeeping, multiple sellers/accounts per platform and professional clinical use. The device must not collect clinical or patient information.
