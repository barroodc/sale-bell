import { mockEvents } from "../fixtures/mockEvents.js";
import { simulateMarketplaceEvents } from "./services/eventSimulator.js";

const result = simulateMarketplaceEvents(mockEvents);

console.log("Valid events:", result.validEvents);
console.log("Invalid events:", result.invalidEvents);

console.log("Total received:", mockEvents.length);
console.log("Total accepted:", result.validEvents.length);
console.log("Total rejected:", result.invalidEvents.length);
