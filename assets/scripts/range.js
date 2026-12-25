// The test range retains a personal best and objective through the public progress API.
// Each launch starts a fresh target score. Reset also clears the saved best.
mission.onStart(() => {
    if (!mission.restored) mission.objective("Test range    /    Score a hit on a target");
});
mission.onScore(({score}) => {
    const best = Math.max(score, mission.get("best", 0));
    mission.set("best", best);
    mission.objective("Test range    /    " + score + " points    /    Best " + best);
});
