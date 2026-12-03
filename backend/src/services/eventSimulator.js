import {createMarketplaceEvent} from "../models/marketplaceEvent.js";
import {validateMarketplaceEvent} from "./eventValidator.js";

export function simulateMarketplaceEvents(rawEvents) {
    const validEvents = [];
    const invalidEvents = [];
    const validAndInvalidEvents = {validEvents, invalidEvents};

    for (const event of rawEvents) {
        let standardizedEvent = createMarketplaceEvent(event);

        let validatedEvent = validateMarketplaceEvent(standardizedEvent);
        console.log(standardizedEvent.id, validatedEvent);

        if (validatedEvent) {
            validEvents.push(standardizedEvent);
        } else {
            invalidEvents.push(standardizedEvent);
        }
    }

    return validAndInvalidEvents;

}