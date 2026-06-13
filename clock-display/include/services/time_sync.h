#pragma once

/** Configure SNTP + timezone (call once WiFi is up). Non-blocking; the first
 *  valid time arrives asynchronously. */
void timeSyncBegin();

/** True once the clock holds a plausible wall-clock time (year > 2020). */
bool timeSyncReady();
