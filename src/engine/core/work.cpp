// Dispatch independent batches or run small ranges inline.
// Used by sessions and shared services.
// Read and write boundaries permit a stable merge and serial reference.
// Acceptance test — compare equal outputs, contention and total time.
// Planned in M02 under Master Design §§2, 13. See docs/ROADMAP.md.
