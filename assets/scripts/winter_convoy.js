// Bothnia's menu mission uses the regular vehicle solver. Each uncrewed
// carrier holds its forward input while the roadside camera stays fixed.
mission.onStart(() => {
    mission.camera(2.8, 6.3, -157, -0.34, -0.315);
    mission.drive(0.34, 0, 0, 0);
    mission.drive(0.32, 0, 0, 1);
});
