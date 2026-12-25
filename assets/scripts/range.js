// Test range sessions use the public mission API to update the inventory objective.
// Score changes come from the simulation. Resets start with a fresh script context.
mission.onStart(() => mission.objective("Test range    /    Score a hit on a target"));
mission.onScore(({score}) => mission.objective("Test range    /    " + score + " points"));
