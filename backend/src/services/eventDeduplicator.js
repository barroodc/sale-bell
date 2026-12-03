

export function removeDuplicateEvents(events) {
    const seenEventIds = new Set();
    const uniqueEvents = [];
    const duplicateEvents = [];
    const uniqueAndDuplicateEvents = {uniqueEvents, duplicateEvents};

    for (const event of events) {
        const platformAndEventId = `${event.platform}:${event.id}`;

        if (seenEventIds.has(platformAndEventId)) {
            duplicateEvents.push(event);
        } else {
            seenEventIds.add(platformAndEventId);
            uniqueEvents.push(event);
        }
    }

    return uniqueAndDuplicateEvents;
}