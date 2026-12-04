import { mockEvents } from "../fixtures/mockEvents.js";
import { simulateMarketplaceEvents } from "./services/eventSimulator.js";
import { removeDuplicateEvents } from "./services/eventDeduplicator.js";

const result = simulateMarketplaceEvents(mockEvents);
const deduplicationResult = removeDuplicateEvents(result.validEvents);

console.log("Valid events:", result.validEvents);
console.log("Invalid events:", result.invalidEvents);

console.log("Total received:", mockEvents.length);
console.log("Total accepted:", result.validEvents.length);
console.log("Total rejected:", result.invalidEvents.length);

console.log("Unique events:", deduplicationResult.uniqueEvents);
console.log("Duplicate events:", deduplicationResult.duplicateEvents);

