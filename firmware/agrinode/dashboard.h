// Bench dashboard over WiFi: every reading, live, plus photo and satellite view.
// For the bench only. The field node never starts WiFi by itself.
#pragma once
#include "record.h"

namespace dashboard {
// Blocks until 'x' on serial, the Close button, or `idleExitMs` without a visitor.
// With WIFI_SSID set it joins that network (http://agrinode.local or the printed
// address); otherwise it makes its own "AGRINODE" network.
void run(State &state, const Settings &settings, uint32_t idleExitMs = 30UL * 60 * 1000);
}  // namespace dashboard
