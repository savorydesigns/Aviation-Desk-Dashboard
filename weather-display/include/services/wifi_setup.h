#pragma once

/** Register the WiFi event logger (disconnect reason codes). Call once early. */
void wifiInit();

/** Blocking connect with the C3 Super Mini stability fixes + on-screen UI.
 *  Returns true once associated with an IP. */
bool wifiSetupConnect();

/** Single reconnect pass using the same fixes; no UI spinner. */
bool wifiReconnect();

/** True when associated and holding a non-zero IP. */
bool wifiIsUp();
