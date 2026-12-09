    export function parseEmailBody(body) {

    if (typeof body !== "string") {
        return null;
    }
    if (body.trim().length === 0) {
        return null;
    }

    const extractedInformation = {};

    const individualLines= body.split("\n");

    for (const line of individualLines) {
        const colonIndex = line.indexOf(":");

        if (colonIndex === -1) continue;

        const textBeforeColon = line.slice(0, colonIndex);

        const key = textBeforeColon.trim().toLowerCase();

        if (key.length === 0) continue;

        const textAfterColon = line.slice(colonIndex + 1);

        const value = textAfterColon.trim();

        extractedInformation[key] = value;
    }
    return extractedInformation;
}