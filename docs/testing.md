# Testing and release checklist

**Status:** Planned tests; none are recorded as executed.

Use synthetic fixtures until the seller explicitly authorizes real data. Test business rules independently of firmware. Record result, build/commit, date and notes for each executed test.

| ID | Scenario | Expected result |
|---|---|---|
| T01 | Flash firmware on Tab5 | Boot succeeds; display, touch and serial output operate |
| T02 | Synthetic sale from each marketplace | One correct alert and one sale update per event |
| T03 | Offer and message fixtures | Distinct alerts; no sales total change |
| T04 | Replay source event / reconnect | No duplicate sale, alert or record celebration |
| T05 | Same sale from two sources with stable ID | One canonical sale; provenance retained |
| T06 | Ambiguous item/price match | Flag for review; no automatic merge/removal |
| T07 | Missing price, unknown currency or invalid schema | Honest unavailable state; invalid payload rejected |
| T08 | Week/month boundary, timezone and DST | Correct local calendar allocation; no double counting |
| T09 | Confirmed canceled/refunded sale | Recomputed totals/records; no false celebration |
| T10 | Strictly new record, equal record, historical import | Celebrate eligible new record only |
| T11 | Work mode while receiving events | No audio, animations or message previews; data persists |
| T12 | Toggle mute during active alert; reboot | Sound stops immediately; settings restored |
| T13 | Sleep mode and wake | Display off; no sound; current data after wake |
| T14 | Network outage and reconnect | Stale indicator; recover latest state; no replay storm |
| T15 | Provider/cloud outage or rate limit | Retry with backoff; no data loss claimed without reconciliation |
| T16 | Failure between event persistence and publication | Outbox retry/reconciliation repairs partial processing |
| T17 | Restart backend and device | Stored totals and dedupe checkpoints preserved |
| T18 | Low battery and charging | Honest power status, quiet mode respected; test plugged-in operation |
| T19 | First launch and historical inbox cutoff | No old notification flood; demo clearly distinguished |
| T20 | Invalid webhook signature (if enabled) | Reject; no state change; redacted log |
| T21 | Secret scan and privacy review | No real data, credentials, buyer addresses or raw email in repo/logs/device payload |
| T22 | Visibility reminder scheduling (stretch) | Per-platform cadence; manual completion recorded; quiet mode respected |
| T23 | Cross-listed item sale (Level 2) | Other mapped active listings flagged; user confirms each manually |
| T24 | Authorized write failure (Level 3 only) | Pending/failed state, no false confirmation; safe retry or manual fallback |
| T25 | Real event coverage per platform/type | Document validated samples and measured delivery delay; unsupported types labeled |
| T26 | Credential revocation / reset | Device stops syncing, user can disconnect provider and delete local cache |

## Marketplace validation matrix

Fill after permissioned testing. `Pending` means no verified live coverage, not unsupported.

| Marketplace | Sale | Offer | Message | Cancellation/refund | Listing writes |
|---|---|---|---|---|---|
| Poshmark | Pending | Pending | Pending | Pending | Disabled |
| Depop | Pending | Pending | Pending | Pending | Disabled |
| Vinted | Pending | Pending | Pending | Pending | Disabled |
| eBay | Pending | Pending | Pending | Pending | Disabled |

## Gift-ready release checklist

- [ ] Core hardware and end-to-end synthetic test suite passes.
- [ ] Report totals independently reconciled; unknown data labeled.
- [ ] Work/Sleep modes, mute and wake tested, including low battery and reconnect.
- [ ] Device tested during a representative multi-hour desk session; measure actual battery life and thermal behavior rather than promising a runtime.
- [ ] Private feeds and storage; secrets absent from Git history and client source.
- [ ] Demo mode and live onboarding clearly separated.
- [ ] Document tested firmware/library versions and setup/reset steps.
- [ ] Record any unsupported event types and outstanding defects.
- [ ] Seller consent obtained before live connection; no write operations enabled by default.
- [ ] Tag a release (e.g. `v0.1.0` for demo or `v1.0.0` for validated MVP) and write release notes based on what actually works.
