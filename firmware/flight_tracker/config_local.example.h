// Copy this file to config_local.h (same folder) and fill in your values.
// config_local.h is ignored by git, so your home location never gets published.
// Everything here is optional: without it the device finds its location by itself.
#pragma once

// Starting location (decimal degrees). The device still relocates itself if it moves.
#define SEED_LAT 0.0f
#define SEED_LON 0.0f

// Optional Google Geolocation API key. Leave empty to use beacondb (free, no key).
#define GOOGLE_KEY ""
