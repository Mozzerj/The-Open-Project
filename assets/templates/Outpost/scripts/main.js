/// <reference path="./mission.d.ts" />
// The exercise loads these handlers once per session. The rules module supplies the goal.
// Inventory displays the current objective whenever no item action needs the footer.
import { target } from "rules";

mission.onStart(() => {
    mission.patrol(2, [[2.35, 13.55], [2.35, 11.5]]);
    if (!mission.restored) mission.objective("Score " + target + " points");
});
mission.onScore(({score}) => {
    mission.set("best", Math.max(mission.get("best", 0), score));
    if (mission.get("best") >= target) mission.objective("Training complete");
    else mission.objective((target - score) + " points remaining");
});
