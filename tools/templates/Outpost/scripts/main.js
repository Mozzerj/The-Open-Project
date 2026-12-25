/// <reference path="./mission.d.ts" />
// The exercise loads these handlers once per session. The rules module supplies the goal.
// Inventory displays the current objective whenever no item action needs the footer.
import { target } from "rules";

mission.onStart(() => mission.objective("Score " + target + " points"));
mission.onScore(({score}) => {
    if (score >= target) mission.objective("Training complete");
    else mission.objective((target - score) + " points remaining");
});
