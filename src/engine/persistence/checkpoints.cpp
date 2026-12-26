// Capture a complete committed revision or selected mission state.
// Used by session hosts and campaign management.
// Package locks, clocks and registered fields make restoration coherent.
// Acceptance test — interrupt a write during active actions and recover the last valid save.
// Planned in M07 under Master Design §§4–5, 10, 12. See docs/ROADMAP.md.
