// Distinguish persistent identity from reusable runtime handles.
// Used by sessions and shared services.
// World and generation fields reject stale slots.
// Acceptance test — exercise deletion, reuse and concurrent previews.
// Planned in M02 under Master Design §§2, 13. See docs/ROADMAP.md.
