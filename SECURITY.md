# Security and privacy

The Sale Bell is a personal, single-seller project in design. Treat marketplace accounts and any sales data as private, even if the repository later becomes public.

## Data minimization and consent

- Obtain seller consent before accessing notifications, accounts or inventory. Use an authorized dedicated notification inbox or narrowly scoped forwarding where practical. Confirm actual permissions and explain revocation during setup.
- Store only necessary event metadata, item identifiers, financial amounts, timestamps and workflow status. Do not collect buyer addresses, shipping labels, marketplace passwords, payment details or clinical/patient information. Message bodies/previews are off by default.
- Disable unused camera/microphone functionality. Do not access them in firmware.
- Set a seller-approved retention policy. Proposed default: retain minimal sale ledger for reporting; delete unnecessary raw event metadata after 30 days where operationally feasible. Document actual deletion behavior and provider retention before going live. Offer disconnect, local reset and data export/deletion instructions.

## Credentials and transport

- Never commit real API tokens, Wi-Fi passwords, email exports, service account keys or production fixtures.
- Use private repo and feeds. Store server credentials in protected script properties or a secret manager; restrict access to the script/project. Provision a dedicated transport credential/account on device and rotate it if lost. Treat firmware and flash as potentially readable; do not put marketplace/provider tokens there.
- Validate TLS certificates; do not disable verification to resolve connection problems.
- Verify webhook signatures using the provider's documented method; use idempotency, bounded retries and replay controls. Never trust message payloads as commands.
- Companion app must authenticate the seller and authorize backend operations. No secrets in React/browser bundles.
- Review dependencies, pin tested versions, and scan commits for secrets. `.gitignore` is only a convenience, not a security boundary.

## Marketplace actions

Read-only by default. Automated listing changes require verified marketplace permission, documented API capability, explicit seller opt-in and exact listing IDs. Confirm results with authoritative state; allow manual correction. Never purchase promotions or perform destructive actions silently. No scraping, credential harvesting or bypassing anti-bot protections. A third-party provider's API is not proof of authorization by each marketplace.

## Reporting security issues

If you identify a vulnerability, do not post credentials or private data in a public issue. Contact the repository owner privately with the affected component, reproduction steps using synthetic data and suggested mitigation. A dedicated reporting address can be added before public release.
