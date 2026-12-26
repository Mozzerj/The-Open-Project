// Read and publish local files through bounded asynchronous requests.
// Used by player, server and Creator launchers.
// Session tokens prevent late completion after cancellation.
// Acceptance test — inject slow storage and monitor critical thread waits.
// Planned in M01 under Master Design §§2, 10–11, 13. See docs/ROADMAP.md.
