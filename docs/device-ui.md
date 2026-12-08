# Device UI specification

**Status:** Proposed visual and interaction design

## Design direction

A landscape desktop dashboard with a blush exterior or stand, warm cream background, muted rose navigation, sage sales indicators and gold achievement accents. The official Tab5 kit supplies the 5-inch touchscreen; cosmetic wrap/stand are optional and must not obstruct ports, ventilation, controls or battery removal. Design for a comfortable viewing angle on a desk.

| Token | Color | Use |
|---|---|---|
| Canvas | `#FFF9F4` | Main screen |
| Surface | `#F0E7E3` | Secondary panels |
| Rose | `#89566C` | Navigation and accents |
| Sage | `#365F4C` | Sales and success text |
| Gold | `#98733C` | Records and offers |
| Ink | `#40363A` | Body text |
| Poshmark | `#862D50` | Marketplace accent |
| Depop | `#D83D44` | Marketplace accent |
| Vinted | `#008183` | Marketplace accent |
| eBay | `#3665F3` | Marketplace accent |

Check actual contrast and readability on hardware; use text/icons in addition to color. Render large totals and touch targets, short labels and clear focus/selected states. Exact typography, scale and layout may change after testing the device.

## Home screen (illustrative)

```text
┌──────────────────────────────────────────────────────────┐
│ THE SALE BELL ♡                       Wi-Fi   84%   Mute │
│                                                          │
│ THIS WEEK'S SALES                 PERSONAL BEST          │
│ $385.00                           $520.00  (best week)   │
│ 12 items sold                                            │
│                                                          │
│ Poshmark $220  Depop $105  Vinted $60  eBay $0           │
│                                                          │
│ Offers 2           Messages 3      To delist 1           │
│                                                          │
│ Home          Inbox         Closet       Reports         │
└──────────────────────────────────────────────────────────┘
```

Mock data only. Hide or label unavailable features instead of showing invented values. Closet tab can be reduced to basic reminders in Level 1 and expanded in Level 2.

## Screen inventory

| Screen | Content and interactions |
|---|---|
| First launch | Personalized welcome, demo/live distinction, Wi-Fi setup instructions, consent handoff on phone/computer |
| Home | Weekly total, counts, marketplace breakdown, best week, pending alerts, connectivity and quick mute |
| Sale alert | Marketplace, item, available amount and time; cash register sound and optional brief celebration |
| Offer alert | Marketplace, item and offer amount if available; two-tone chime; review in marketplace app |
| Message alert | Marketplace and notification count; preview off by default; soft ping |
| Inbox | Recent event types, timestamps, filter, local acknowledge; no claim of marketplace read synchronization |
| Reports | Week/month switch, totals, counts, marketplace breakdown, simple trend chart and personal bests |
| Closet (stretch) | Per-platform review schedule, last completed action, pending delistings and stale inventory |
| Settings | Mode, volume, brightness, quiet hours (stretch), connection and privacy status |

## Notification state and priority

The UI handles foreground alerts separately from durable event processing. Save every valid event even while another alert is visible. Proposed display priority: sale, offer, message, routine visibility reminder; preserve inbox ordering and never silently discard valid events. Record celebration can follow its triggering sale without blocking further ingestion. Auto-dismiss returns to the previous screen; user can dismiss immediately. Exact duration is a tunable setting (initial proposal: 5 seconds).

| Mode | Audio | Screen behavior | Data |
|---|---|---|---|
| Home | Configured sounds/volume | Alerts and optional animations | Continue collecting |
| Work | Off | Discreet counters; no full-screen interruptions or previews | Continue collecting |
| Sleep | Off | Screen dark; tap or power/wake control returns UI | Continue collecting if device is awake and connected |

Sleep Mode initially means screen-off, not deep sleep; actual low-power operation requires network recovery testing. Mute is a persistent one-tap touchscreen control, independent of display mode. An optional physical shortcut may be evaluated if hardware supports safe mapping. Do not reuse a power control in a way that prevents shutdown.

## Audio, power and offline

Use short original or appropriately licensed sounds; start with synthesized tones and add a cash-register effect later. No sound plays in silent modes, including low-battery warnings. Provide an unobtrusive visual warning. Display battery state only when measured reliably; show unknown if unavailable. Display offline/stale state and last sync; preserve navigation and cached reports. On reconnect, update data quietly unless an event is fresh and not already acknowledged.
