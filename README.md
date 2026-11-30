🎄🎄🎄 This is a special gift for my fiancée this Christmas who loves to sell clothes on Depop, Vinted, and Poshmark. 🎄🎄🎄

---

# The Sale Bell

> A connected desktop companion for multi-marketplace clothing resellers.

**Status:** Planning / pre-MVP · **Target:** December 24, 2026 · **Hardware:** M5Stack Tab5 (ESP32-P4)

The Sale Bell is a rechargeable, Wi-Fi-enabled touchscreen that brings sales, offers, messages, inventory reminders and performance insights from Poshmark, Depop and Vinted into one place. Its goal is to reduce repetitive phone checking, help prevent double-selling and celebrate selling milestones.

This repository currently contains design and planning documentation. Firmware, cloud services and marketplace integrations have not yet been implemented or validated.

## Product vision

The device will sit on a desk or travel with its owner. A soft blush, cream and sage interface will show weekly sales, marketplace breakdowns, recent activity and items needing attention. Distinct sounds and optional animations will announce events; a quick Work Mode toggle will silence alerts without interrupting data collection.

The companion mobile-friendly web application is a later extension for managing inventory and settings, opening marketplace listings and viewing detailed reports.

## Product Vision

![The Sale Bell Product Concept](assets/product-concept.png)

*Concept render of the proposed finished product. Currently in development.*

## Features and scope

| Feature | Delivery target | Notes |
|---|---|---|
| Sale notifications | Level 1 | Marketplace, item and price when available |
| Offer notifications | Level 1, conditional | Depends on supported incoming events |
| Message notifications | Level 1, conditional | Preview optional; hidden in Work Mode |
| Dashboard and notification inbox | Level 1 | Unified activity across three platforms |
| Weekly/monthly reports | Level 1 | Gross item sales and counts |
| Personal bests | Level 1 | Single sale, day, week, month and streak |
| Work/Sleep modes and distinct sounds | Level 1 | Silent data collection continues |
| Battery, Wi-Fi and charging status | Level 1 | Rechargeable desktop/portable operation |
| Listing visibility reminders | Level 1, time permitting | Per-platform schedules and completion tracking |
| Cross-listed inventory and delisting checklist | Level 2 | Explicit listing mapping and manual confirmation |
| Closet Manager and aging inventory | Level 2 | Links, last action timestamps and review queue |
| Companion React application | Level 2 | Mobile-friendly inventory and reports |
| Automated delisting/relisting | Level 3, gated | Only with verified permission and supported API |

Level 1 is the Christmas release target, not a claim that functionality already exists. Level 2 is a stretch goal; Level 3 has no committed delivery date.

## Proposed technology stack

| Layer | Technology |
|---|---|
| Device | M5Stack Tab5 Kit; ESP32-P4 with ESP32-C6 wireless connectivity |
| Firmware | C++ / Arduino; M5Unified and M5GFX |
| Device UI | Native graphics; LVGL optional after a proof of concept |
| Ingestion | JavaScript / Google Apps Script (email, if Gmail is available) |
| Persistence | Private Google Sheets for the MVP |
| Device messaging | Adafruit IO over HTTPS / MQTT with TLS |
| Optional provider | FLUF Connect REST API and webhooks, pending validation |
| Companion UI | React, JavaScript and CSS (planned) |
| Version control | Git / GitHub |

## Documentation

| Document | Purpose |
|---|---|
| [Product requirements](docs/requirements.md) | Functional scope, priorities and acceptance criteria |
| [System architecture](docs/architecture.md) | Data flow, event contracts, storage, integrations and security |
| [Device UI specification](docs/device-ui.md) | Screens, interactions, visual direction and modes |
| [Development roadmap](docs/roadmap.md) | Implementation milestones and release gates |
| [Testing and release checklist](docs/testing.md) | Verification plan, edge cases and release criteria |
| [Security and privacy](SECURITY.md) | Credential management, data minimization and reporting |

## Repository structure (planned)

```text
sale-bell/
├── README.md
├── SECURITY.md
├── .gitignore
├── docs/                   # Design and engineering specifications
├── firmware/               # Arduino/C++ device software (planned)
├── backend/                # Ingestion, persistence and publishing (planned)
├── web/                    # React companion app (planned)
├── fixtures/               # Synthetic event data (planned)
└── tests/                  # Automated tests (planned)
```

Only documentation and an initial `.gitignore` are included in this package; source directories will be added as development begins.

## Getting started (initial development)

1. Create a private GitHub repository named `sale-bell` and commit these files.
2. Install Arduino IDE and follow the [official Tab5 setup guide](https://docs.m5stack.com/en/arduino/m5tab5/program).
3. Install compatible M5Unified and M5GFX libraries; record the tested versions in the firmware setup instructions when known.
4. Connect the device using a USB-C data cable and validate display, touch, audio, power and Wi-Fi using manufacturer examples.
5. Build the first local sale-event prototype using synthetic data. Do not connect real marketplace accounts until the consent and security gates are met.

## Integration and account safety

Email coverage must be tested separately for each marketplace and event type. FLUF is an optional integration under evaluation; its API does not itself prove that every marketplace action is permitted, available in the US or supported without an active computer. Do not purchase a subscription or enable write operations until those questions are resolved. The default workflow is read-only detection and user-confirmed manual actions.

The device is not an official product of, or affiliated with, Poshmark, Depop, Vinted, FLUF or M5Stack. All example data is fictional. No license is selected yet; the repository owner should decide before public distribution.
