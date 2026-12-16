
#include <M5Unified.h>
#include <math.h>
#include <stdint.h>
#include "sounds.h"

static constexpr int SAMPLE_RATE = 16000;
static constexpr float SOUND_TWO_PI = 6.2831853f;

static constexpr int SALE_LENGTH = 11200;
static constexpr int OFFER_LENGTH = 5760;
static constexpr int MESSAGE_LENGTH = 2240;

static int16_t saleSamples[SALE_LENGTH];
static int16_t offerSamples[OFFER_LENGTH];
static int16_t messageSamples[MESSAGE_LENGTH];

static bool soundsInitialized = false;

// Generate a decaying musical tone
static float decayingTone(
    float time,
    float frequency,
    float decay
) {
    if (time < 0) return 0;

    return sinf(SOUND_TWO_PI * frequency * time)
    * expf(-decay * time);
}

// Keep audio samples within a safe numeric range
static int16_t toSample(float value) {
    if (value > 1.0f) value = 1.0f;
    if (value < -1.0f) value = -1.0f;

    return static_cast<int16_t>(value * 28000);
}

static void initializeSounds() {

    if (soundsInitialized) return;

    uint32_t noiseState = 123456789;

    // SALE: Mechanical click followed by a metallic bell
    for (int i = 0; i < SALE_LENGTH; i++) {

        float t = static_cast<float>(i) / SAMPLE_RATE;

        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;

        float noise =
            (noiseState & 65535) / 32767.5f - 1.0f;

        float click =
            noise * expf(-85.0f * t) * 0.55f;

        float mechanism =
            decayingTone(t, 280, 45) * 0.3f;

        float bellTime = t - 0.085f;

        float bell =
            decayingTone(bellTime, 1320, 5) * 0.32f +
            decayingTone(bellTime, 2110, 9) * 0.20f +
            decayingTone(bellTime, 3070, 15) * 0.12f;

        saleSamples[i] =
            toSample(click + mechanism + bell);
    }

    // OFFER: Gentle ascending chime
    for (int i = 0; i < OFFER_LENGTH; i++) {

        float t = static_cast<float>(i) / SAMPLE_RATE;

        float first =
            decayingTone(t, 660, 16) * 0.35f;

        float second =
            decayingTone(t - 0.12f, 880, 14) * 0.35f;

        offerSamples[i] = toSample(first + second);
    }

    // MESSAGE: Short, soft notification pop
    for (int i = 0; i < MESSAGE_LENGTH; i++) {

        float t = static_cast<float>(i) / SAMPLE_RATE;

        float pop =
            decayingTone(t, 540, 32) * 0.25f +
            decayingTone(t, 810, 45) * 0.10f;

        messageSamples[i] = toSample(pop);
    }

    soundsInitialized = true;
}

void playSaleSound() {
    initializeSounds();

    M5.Speaker.playRaw(
        saleSamples,
        SALE_LENGTH,
        SAMPLE_RATE,
        false, 1, 0, true
    );
}

void playOfferSound() {
    initializeSounds();

    M5.Speaker.playRaw(
        offerSamples,
        OFFER_LENGTH,
        SAMPLE_RATE,
        false, 1, 0, true
    );
}

void playMessageSound() {
    initializeSounds();

    M5.Speaker.playRaw(
        messageSamples,
        MESSAGE_LENGTH,
        SAMPLE_RATE,
        false, 1, 0, true
    );
}
