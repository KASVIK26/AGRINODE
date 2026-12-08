// Copy to secrets.h (ignored by Git) and fill in. Never commit real values.
#pragma once

#define NODE_ID "agrinode-01"
#define MODEM_APN "jionet"

// Supabase project URL, publishable key, and this node's own key.
// "bash backend/add-node.sh" fills these in. Leave SERVER_URL empty for no server:
// records then stay queued on the SD card.
#define SERVER_URL ""
#define SERVER_KEY ""
#define DEVICE_KEY ""

// Your WiFi (2.4 GHz only). While WIFI_SSID is filled in, the node sends its data over
// this WiFi only (long bench tests); see CELL_AFTER_WIFI_FAILS in node_config.h. The
// bench dashboard joins it too (http://agrinode.local).
// Leave both empty for the field: 4G only, and the bench dashboard makes its own
// "AGRINODE" WiFi with a password it prints on the Serial Monitor.
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
