// Account for persistent, streamed, pinned and temporary memory.
// Used by sessions and shared services.
// Lifetime boundaries allow scratch reuse without invalidating readers.
// Acceptance test — measure high water marks and repeated release.
// Planned in M02 under Master Design §§2, 13. See docs/ROADMAP.md.
