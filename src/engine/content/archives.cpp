// Read independently indexed resources and deduplicate shared data.
// Used by session startup, Creator and offline builds.
// Catalogue handles and prioritised reads avoid loading full packages.
// Acceptance test — measure read amplification and cancellation during rapid flight.
// Planned in M07 under Master Design §§4, 12–13. See docs/ROADMAP.md.
