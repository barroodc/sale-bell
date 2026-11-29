# Development roadmap

**Planning baseline:** November 29, 2026 · Target gift-ready release December 24, 2026

The hardware has been ordered. No firmware or live integrations are complete. The target is a polished Level 1 device first; Level 2 and Level 3 are not guaranteed. Dates and hours are planning estimates, not commitments.

| Milestone | Target window | Effort estimate | Exit criteria |
|---|---|---:|---|
| M0: Repository and design | Nov 29–Dec 1 | 2–3 h | Docs committed, synthetic events and test plan defined |
| M1: Hardware bring-up | Dec 1–5 | 4–6 h | Flash, touch, sound, Wi-Fi, battery and screen verified on Tab5 |
| M2: Local firmware prototype | Dec 4–9 | 5–7 h | Home/inbox/alerts, mute and mock events work |
| M3: Cloud pipeline | Dec 8–14 | 6–9 h | Mock event → durable store → broker → device; reconnect and dedupe tested |
| M4: Reports and records | Dec 12–18 | 5–7 h | Correct week/month calculations, snapshots, records, persistence |
| M5: Release hardening | Dec 18–24 | 5–8 h | Device reliability, privacy, setup, demo and gift presentation tested |

Core estimate: roughly 27–40 focused hours, subject to hardware delivery, ESP32-P4 tooling and email/provider dependencies. Basic visibility reminders are a stretch within this window; allow another 2–4 hours if core gates pass. Do not start a full companion app at the expense of core functionality.

## Initial GitHub issues / backlog

| Issue | Deliverable | Dependency |
|---|---|---|
| SB-01 | Initialize private repository and document versioned setup | None |
| SB-02 | Flash manufacturer hello-world; capture tested library and board versions | Tab5 arrival |
| SB-03 | Validate touch, speaker, battery and Wi-Fi examples | SB-02 |
| SB-04 | Define event validator and synthetic fixtures | SB-01 |
| SB-05 | Build device navigation, mock dashboard and alert views | SB-03, SB-04 |
| SB-06 | Implement persistent mute, Work/Sleep modes and volume | SB-05 |
| SB-07 | Configure private Sheets ledger and publish queue; test idempotency | SB-04 |
| SB-08 | Publish synthetic events and snapshots to Adafruit IO | SB-07 |
| SB-09 | Connect firmware, persist checkpoints and handle reconnection | SB-03, SB-08 |
| SB-10 | Implement reporting and record calculation with tests | SB-07 |
| SB-11 | Validate marketplace notification formats with seller consent | Consent + samples |
| SB-12 | Implement adapters for validated source templates | SB-11, SB-07 |
| SB-13 | Add per-marketplace review reminders (stretch) | SB-05, SB-06 |
| SB-14 | Complete test checklist, welcome/demo and onboarding documentation | SB-05–SB-12 as applicable |
| SB-15 | Evaluate FLUF response and permissions; record decision | Provider response |
| SB-16 | Inventory mapping and manual delisting checklist | Stable ledger; Level 2 |
| SB-17 | React companion UI and authenticated backend | SB-16; Level 2 |
| SB-18 | Authorized automation design review and dry run | SB-15, SB-16; Level 3 |

## Release gates

- **G1 Hardware:** stable flash, display, touch, audio, Wi-Fi and charging validated on physical unit.
- **G2 Core demo:** a mock sale, offer and message each reach device through pipeline; duplicates do not change totals; mute and restart behavior pass.
- **G3 Data correctness:** reports reconcile to test ledger across time boundaries and corrections; missing prices explicitly indicated.
- **G4 Live onboarding:** seller has authorized integration, source templates verified, credentials provisioned safely; unsupported marketplace/event combinations labeled. Until then release as a clearly marked demo, not a live service.
- **G5 Gift-ready:** visual polish, offline/recovery tests, setup and reset instructions, privacy checks and no exposed secrets.

## Dependency management

If the device arrives late, continue JavaScript event validation, reporting, synthetic data and UI planning. If FLUF is unavailable or too expensive, continue email-first MVP. If live email cannot be configured before gift day, deliver a polished demo and guided opt-in onboarding rather than requesting secret access. If offer/message emails are unsupported, omit those live alerts or label them unavailable until an authorized source exists.

## After Level 1

Level 2: inventory mapping, delisting checklist, expanded Closet Manager, automatic quiet hours, stale inventory analytics, mobile React app, custom stand and additional achievements.

Level 3: authorized automation, richer analytics, historical import and marketplace offer/message actions only after permissions, provider capabilities, costs and safeguards are approved. Do not represent third-party automation as guaranteed or risk-free.
