// Winter Ambush runs through the normal mission timer queue in live simulation.
// The driver holds each input until the next command. Reverse uses the gearbox.
mission.onStart(() => {
    mission.camera(-3.04, 1.49, 0, 0.13, -0.048);
    mission.drive(0, 0, 1);
    mission.after(0.61, () => mission.drive(0.55, 0, 0));
    mission.after(4.61, () => mission.drive(0.55, 0.205, 0));
    mission.after(6.65, () => mission.drive(0.55, 0, 0));
    mission.after(6.85, () => mission.drive(0, 0, 1));
    mission.after(10, () => mission.drive(-1, 0, 0));
    mission.after(11.41, () => mission.drive(-1, 0.195, 0));
    mission.after(13, () => mission.drive(-1, 0, 0));
    mission.after(13.8, () => mission.drive(0, 0, 1));
});
