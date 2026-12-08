# System architecture

**Status:** Proposed design v0.1 · No deployed components

## 1. Architecture overview

The MVP is email-first, provider-independent and read-only toward marketplaces. Keep marketplace-specific parsing out of the device. A canonical event model lets us add an authorized provider later without rewriting the UI.

```mermaid
flowchart TD
    P[Poshmark / Depop / Vinted / eBay] --> E[Authorized notification inbox]
    E --> A[Apps Script email adapter]
    P -. optional authorized connection .-> F[FLUF Connect]
    F -. HTTPS webhook / REST .-> W[Future authenticated backend endpoint]
    A --> N[Normalize and validate events]
    W --> N
    N --> L[Private event and sales ledger]
    L --> R[Reports and inventory logic]
    L --> O[Durable publish queue]
    R --> O
    O --> B[Adafruit IO HTTPS / MQTT TLS]
    B --> D[Tab5 firmware and UI]
    D -. reconnect / bounded replay .-> B
    L -. authenticated API, future .-> C[React companion app]
```

The dotted components are proposed extensions. Apps Script is a candidate for scheduled Gmail ingestion; a separate HTTPS endpoint is the preferred option for FLUF webhook handling because verification requires access to request headers and raw request body. Do not assume Apps Script web apps expose all signature verification inputs. Select hosting only when needed.

## 2. Component responsibilities

| Component | Responsibility |
|---|---|
| Email adapter | Query opted-in notification inbox, parse supported templates, identify source message and checkpoint progress. |
| Provider adapter (optional) | Validate signed webhook deliveries per vendor docs, normalize events, fetch authoritative state and reconcile corrections. |
| Event processor | Validate schema, deduplicate, match stable IDs, persist, compute derived state and queue publication. |
| Google Sheets MVP store | Private append-oriented ledger, sales projections, settings and outbox; single logical writer with locking. |
| Adafruit IO | Private event/snapshot feeds for device delivery; not the authoritative sales ledger. |
| Tab5 firmware | Wi-Fi setup, transport, event validation, local dedupe, cached snapshot, rendering, audio and modes. |
| React companion (future) | Authenticated reports, listing links, inventory mapping, preferences and manual workflow confirmations. |

Use Google Apps Script `LockService` (or equivalent) to serialize updates. Sheets is not a transactional database; use idempotent steps and a repair/reconciliation routine to recover from partial writes. Move to a transactional database if complexity or concurrency grows.

## 3. Canonical event contract

Versioned JSON. Example (synthetic):

```json
{
  "schemaVersion": 1,
  "eventId": "evt_mock_0001",
  "eventType": "sale.created",
  "source": "mock",
  "sourceEventId": "mock_message_001",
  "marketplace": "poshmark",
  "occurredAt": "2026-11-29T18:00:00Z",
  "receivedAt": "2026-11-29T18:01:00Z",
  "orderId": "mock_order_001",
  "orderLineId": null,
  "listingId": "mock_listing_001",
  "inventoryId": null,
  "itemName": "Vintage denim jacket",
  "amountMinor": 4500,
  "currency": "USD",
  "quantity": 1
}
```

Required fields: `schemaVersion`, `eventId`, `eventType`, `source`, `sourceEventId`, `marketplace`, `receivedAt`. `occurredAt` may be null if the source does not supply an event timestamp; record timestamp provenance and use received time as an explicitly labeled fallback in MVP. Identifiers are opaque strings. Other fields are nullable as appropriate. Validate allowed marketplaces (`poshmark`, `depop`, `vinted`, `ebay`), currency, timestamp and amount bounds; reject unknown major schema versions. Avoid sending raw email bodies or customer details to the device.

| Event type | Use |
|---|---|
| `sale.created` | Create/update qualifying sale and notify once |
| `sale.canceled`, `sale.refunded` | Correct ledger and reports when confirmed by source |
| `offer.received` | Notify without changing revenue |
| `message.received` | Discreet alert; no raw message retained by default |
| `listing.removal_required` | Derived reminder for mapped active listings |
| `listing.removal_confirmed` | User or authorized provider confirms listing status |
| `listing.review_due` | Derived scheduled visibility reminder |
| `record.broken` | Derived celebration, deduplicated |

Event names are internal proposals, not external vendor event names. Map and test each provider separately.

## 4. Logical data model

| Collection / sheet | Key fields |
|---|---|
| Events | eventId, source, sourceEventId, type, marketplace, payload, processedAt |
| Sales | canonicalSaleId, marketplace, orderId/lineId, amountMinor, currency, quantity, effective timestamp, status, provenance |
| Inventory | inventoryId, title, createdAt, lifecycleStatus |
| Listings | marketplace + listingId, inventoryId, url, status, listedAt, lastReviewedAt |
| Notifications | notificationId, eventId, type, createdAt, acknowledgedAt |
| Records | recordType, value, periodStart, updatedAt |
| Settings | timezone, mode, volume, brightness, per-platform cadence, privacy preferences |
| Outbox | publicationId, eventId/snapshotVersion, payload, attempts, nextAttemptAt, sentAt |

Inventory mappings and synchronized acknowledgment are Level 2; firmware may store local mode and acknowledgment settings in nonvolatile storage during Level 1. Device cache is not the source of truth. Record only approved data, not source credentials.

## 5. Processing and recovery

1. Retrieve new source events with a bounded overlap window; record source IDs. Initial setup establishes a cutoff to prevent historical alert floods.
2. Validate and normalize. Unknown templates go to a redacted review queue; do not fabricate sale values.
3. Deduplicate source deliveries using source + sourceEventId. Deduplicate cross-source sales using marketplace + stable order/line ID when available. Do not merge by item name/price alone. If IDs are unavailable and duplicates cannot be resolved, flag for manual review rather than count both automatically.
4. Persist events and sale projection; compute reports and derived events. Enqueue publication using deterministic keys; recover incomplete processing on the next run.
5. Publish sanitized event and latest snapshot to private feeds using HTTPS. Device subscribes via MQTT/TLS, verifies schema and suppresses duplicate alerts using persisted event IDs or sequence checkpoints.
6. On reconnect, fetch the latest snapshot over HTTPS and reconcile missed events using bounded feed history or a future authenticated replay endpoint. If retention is insufficient, restore totals from snapshot and indicate any activity history gap. Suppress old celebration sounds by default.

Proposed feed names: `sale-bell-events`, `sale-bell-snapshot`. Final feed payload size, history retention, rate limits, authentication and recovery behavior must be tested on the selected plan. Apply capped exponential backoff and jitter; no busy retry loops. Do not assume MQTT provides exactly-once business processing.

## 6. Snapshot contract

Example device projection (synthetic):

```json
{
  "schemaVersion": 1,
  "snapshotVersion": 17,
  "generatedAt": "2026-11-29T18:02:00Z",
  "currency": "USD",
  "timezone": "America/New_York",
  "week": { "grossMinor": 38500, "saleCount": 12, "itemsSold": 12, "missingAmountCount": 0 },
  "month": { "grossMinor": 128500, "saleCount": 40, "itemsSold": 40, "missingAmountCount": 0 },
  "weeklyByMarketplace": {
    "poshmark": 22000,
    "depop": 10500,
    "vinted": 6000,
    "ebay": 0
  },
  "bestWeekMinor": 52000,
  "pendingOffers": 2,
  "pendingMessages": 3,
  "pendingDelistings": null
}
```

Null means unavailable, not zero. Counts refer to tracked alerts, not marketplace unread totals. Add bounded history as needed; never exceed verified payload constraints. Snapshot timestamps are shown when stale.

## 7. Marketplace integration strategy

| Marketplace | Email alert coverage | Visibility / inventory approach |
|---|---|---|
| eBay | Sales, offers and messages to validate individually | Listing review reminders; manual removal checklist; official API integration to evaluate |
| Poshmark | Sales, offers and messages to validate individually | Native sharing/bulk sharing; manual removal checklist |
| Depop | Sales, offers and messages to validate individually | Review/optimization reminders; manual removal checklist |
| Vinted | Sales, offers and messages to validate individually | Review reminders; no automated reposting or paid bumps |

No integration is marked production-ready. FLUF may provide inventory, sales and event APIs, but confirm US coverage, precise action support, authorization, subscription and always-on dependencies before enabling. Read-only provider access first; no direct marketplace credential capture. Each marketplace write needs explicit seller opt-in and a verified permission basis. Never bypass rate limits, anti-bot controls or platform restrictions.

## 8. Security and deployment

- Private repo; synthetic fixtures only. Secrets in Apps Script properties or a managed secret store, not code or Sheets. Device receives only its necessary transport credential; treat device flash as extractable. Use separate dedicated transport account/credential if feed-scoped tokens are unavailable.
- Use authenticated TLS with certificate validation. Verify webhook signatures against vendor documentation, reject invalid/replayed deliveries where supported, and reconcile with provider state.
- Companion app (future) calls an authenticated backend; never exposes provider or broker keys. Authorize every user action server-side.
- Design for revocation, deletion, redacted logs and a one-seller deployment. See [Security](../SECURITY.md).
- No desktop computer required for the proposed cloud email path after setup; verify independently for provider integrations. Wi-Fi and cloud availability remain dependencies.

## 9. Technical references

Consult current vendor documentation during implementation; dependency versions and feature availability are subject to change. References reviewed November 29, 2026.

- [M5Stack Tab5 hardware](https://docs.m5stack.com/en/core/Tab5)
- [Tab5 Arduino upload](https://docs.m5stack.com/en/arduino/m5tab5/program), [Wi-Fi](https://docs.m5stack.com/en/arduino/m5tab5/wifi), [touch](https://docs.m5stack.com/en/arduino/m5tab5/touch), [speaker](https://docs.m5stack.com/en/arduino/m5tab5/speaker), [power](https://docs.m5stack.com/en/arduino/m5tab5/power)
- [Apps Script installable triggers](https://developers.google.com/apps-script/guides/triggers/installable) (recurring triggers can run as frequently as every minute, subject to quotas and execution behavior)
- [Adafruit IO MQTT](https://io.adafruit.com/api/docs/mqtt) and [HTTP API](https://io.adafruit.com/api/docs/)
- [FLUF developer docs](https://fluf.io/developers/docs/), [supported operations](https://fluf.io/developers/docs/supported/), [webhooks](https://fluf.io/developers/docs/webhooks/) and [pricing](https://fluf.io/pricing/)
