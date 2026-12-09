import { mockEmails } from "../fixtures/mockEmails.js";
import { emailToMarketplaceEvent } from "./services/emailEventConverter.js";
import { validateMarketplaceEvent } from "./services/eventValidator.js";

for (const email of mockEmails) {
    const event = emailToMarketplaceEvent(email);

    console.log("Email ID:", email.id);
    console.log("Standardized event:", event);
    console.log("Is valid:", validateMarketplaceEvent(event));
}