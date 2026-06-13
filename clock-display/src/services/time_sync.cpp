#include "services/time_sync.h"

#include <Arduino.h>
#include <time.h>

#include "esp_sntp.h"

#include "config.h"

namespace {

bool s_begun = false;

void onTimeSync(struct timeval* tv) {
  (void)tv;
  struct tm lt;
  time_t now = time(nullptr);
  localtime_r(&now, &lt);
  char buf[40];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S %Z", &lt);
  Serial.printf("NTP sync: %s\n", buf);
}

}  // namespace

void timeSyncBegin() {
  if (s_begun) return;
  s_begun = true;

  sntp_set_sync_interval(config::kNtpSyncIntervalMs);
  sntp_set_time_sync_notification_cb(onTimeSync);

  // configTzTime applies the POSIX TZ (with DST rules) and starts SNTP.
  configTzTime(config::kPosixTz, config::kNtpServer1, config::kNtpServer2);
  Serial.println("SNTP started (timezone + DST from config.h)");
}

bool timeSyncReady() {
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  return (lt.tm_year + 1900) > 2020;
}
