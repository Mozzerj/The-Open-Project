// Bound queued work by bytes, age and priority.
// Used by sessions and shared services.
// Admission and cancellation records protect accepted actions.
// Acceptance test — flood optional work while tracking essential latency.
// Planned in M02 under Master Design §§2, 13. See docs/ROADMAP.md.
