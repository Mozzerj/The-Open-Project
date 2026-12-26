// Record and submit visible passes with timestamps.
// Used by primary renderer.
// Shared frame data and independent command storage permit batching.
// Acceptance test — measure GPU times, fence waits and CPU recording separately.
// Planned in M10 under Master Design §§2, 11. See docs/ROADMAP.md.
