#pragma once
#include <Arduino.h>

// The handler returns false only when an event needs to be retried.
using RecoveryHandler = bool (*)(const char* payload, size_t length);
void setupRecovery(const char* username, const char* apiKey,
                   const String& feedKey, RecoveryHandler handler);
void scheduleRecovery();
void pauseRecovery();
bool recoveryDue();
bool recoveryAwaitingNextPage();
void updateRecovery();
void updateRecovery();