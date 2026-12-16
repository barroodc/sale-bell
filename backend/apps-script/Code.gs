function verifyTestInbox() {
    const response = Gmail.Users.Labels.list("me");
    const labels = response.labels || [];

    const testLabel = labels.find(
        label => label.name === "SaleBell-Test"
    );

    if (!testLabel) {
        throw new Error("Sale Bell test label not found");
    }

    const result = Gmail.Users.Messages.list("me", {
        labelIds: [testLabel.id],
        maxResults: 10
    });

    const messages = result.messages || [];

    console.log("Sale Bell test inbox found");
    console.log("Test messages found: " + messages.length);
}

function extractPlainText(part) {

    if (!part) {
        return null;
    }

    if (part.mimeType === "text/plain" &&
        !part.filename &&
        part.body &&
        part.body.data) {

        const data = part.body.data;

        let bytes;

        if (typeof data === "string") {

            console.log("Email body received as string");

            let encoded = data.trim();

            while (encoded.length % 4 !== 0) {
                encoded += "=";
            }

            bytes = Utilities.base64DecodeWebSafe(encoded);

        } else {

            console.log("Email body received as non-string data");

            bytes = data;
        }

        const text = Utilities.newBlob(bytes)
            .getDataAsString("UTF-8");

        console.log("Email body decoded successfully");

        return text;
    }

    for (const child of part.parts || []) {

        const text = extractPlainText(child);

        if (text !== null) {
            return text;
        }
    }

    return null;
}

function publishEmailEvent(event) {

    if (!validateMarketplaceEvent(event)) {
        throw new Error("Cannot publish invalid event");
    }

    const properties =
        PropertiesService.getScriptProperties();

    const username = properties.getProperty(
        "ADAFRUIT_IO_USERNAME"
    );

    const apiKey = properties.getProperty(
        "ADAFRUIT_IO_KEY"
    );

    const feedKey = properties.getProperty(
        "ADAFRUIT_IO_FEED_KEY"
    );

    if (!username || !apiKey || !feedKey) {
        throw new Error("Missing Adafruit IO configuration");
    }

    const url =
        `https://io.adafruit.com/api/v2/` +
        `${encodeURIComponent(username)}/feeds/` +
        `${encodeURIComponent(feedKey)}/data`;

    const response = UrlFetchApp.fetch(url, {
        method: "post",
        contentType: "application/json",
        headers: {
            "X-AIO-Key": apiKey
        },
        payload: JSON.stringify({
            value: JSON.stringify(event)
        }),
        muteHttpExceptions: true,
        followRedirects: false
    });

    const status = response.getResponseCode();

    if (status < 200 || status >= 300) {
        throw new Error("Publishing failed: HTTP " + status);
    }

    console.log("Email event published successfully");
}

function processTestInbox() {

    const lock = LockService.getScriptLock();

    if (!lock.tryLock(1000)) {
        return;
    }

    try {
        const properties =
            PropertiesService.getScriptProperties();

        const response = Gmail.Users.Labels.list("me");
        const labels = response.labels || [];

        const testLabel = labels.find(
            label => label.name === "SaleBell-Test"
        );

        if (!testLabel) {
            throw new Error("Test label not found");
        }

        const result = Gmail.Users.Messages.list("me", {
            labelIds: [testLabel.id],
            maxResults: 20
        });

        const messages = result.messages || [];

        let publishedCount = 0;
        let skippedCount = 0;

        for (const message of messages) {

            const processedKey =
                "processed_email_" + message.id;

            // Skip previously published emails
            if (properties.getProperty(processedKey)) {
                skippedCount++;
                continue;
            }

            const fullMessage = Gmail.Users.Messages.get(
                "me",
                message.id,
                { format: "full" }
            );

            const headers =
                fullMessage.payload.headers || [];

            const subjectHeader = headers.find(
                header =>
                    header.name.toLowerCase() === "subject"
            );

            const subject = subjectHeader
                ? subjectHeader.value
                : "";

            // Only process our controlled test emails
            if (!subject.startsWith("[Sale Bell Test]")) {
                skippedCount++;
                continue;
            }

            const email = {
                id: fullMessage.id,
                subject: subject,
                body: extractPlainText(fullMessage.payload),
                receivedAt: new Date(
                    Number(fullMessage.internalDate)
                ).toISOString()
            };

            const event = emailToMarketplaceEvent(email);

            if (!event ||
                event.type !== "sale" ||
                event.currency !== "USD" ||
                !validateMarketplaceEvent(event)) {

                console.log("Email rejected");
                continue;
            }

            publishEmailEvent(event);

            // Remember successfully published emails
            properties.setProperty(processedKey, "true");

            publishedCount++;
        }

        console.log("Published events: " + publishedCount);
        console.log("Skipped emails: " + skippedCount);

    } finally {
        lock.releaseLock();
    }
}

function inspectLiveInbox() {

    const liveLabels = [
        "SaleBell-Live-Poshmark",
        "SaleBell-Live-Depop",
        "SaleBell-Live-Vinted",
        "SaleBell-Live-eBay"
    ];

    const labels =
        Gmail.Users.Labels.list("me").labels || [];

    for (const labelName of liveLabels) {

        const label = labels.find(
            item => item.name === labelName
        );

        if (!label) {
            console.log(labelName + ": NOT FOUND");
            continue;
        }

        const result = Gmail.Users.Messages.list(
            "me",
            {
                labelIds: [label.id],
                maxResults: 20
            }
        );

        const messages = result.messages || [];

        console.log(
            labelName + ": " +
            messages.length + " messages" +
            (result.nextPageToken ? " (more available)" : "")
        );
    }

    console.log("Live inbox inspection complete");
}