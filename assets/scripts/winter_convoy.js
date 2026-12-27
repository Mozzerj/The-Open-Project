// Winter Convoy uses normal roster IDs and zero-based vehicle and seat indices.
// Distances are metres in Meridia's local coordinate system.
mission.onStart(() => {
    mission.camera(-2.35, 3.9, -153, 0.10, -0.24);
    for (let vehicle = 0; vehicle < 3; ++vehicle) {
        for (let seat = 0; seat < 3; ++seat)
            mission.seat(1 + vehicle * 3 + seat, vehicle, seat);
    }
    mission.patrol(10, [[-5,-164],[-5,-158]]);
    mission.patrol(11, [[-6,-165],[-6,-160]]);
    mission.patrol(12, [[2.7,-166],[2.7,-159]]);
    mission.vehicleRoute(1, [[0,-159]], 3);
    mission.vehicleRoute(4, [[0,-171]], 3, 1, 3);
    mission.vehicleRoute(7, [[0,-183]], 3, 4, 3);
    // The rear vehicle leads the withdrawal.
    mission.after(11, () => {
        mission.vehicleRoute(7, [[0,-202]], -3);
        mission.vehicleRoute(4, [[0,-190]], -3, 7, 3);
        mission.vehicleRoute(1, [[0,-178]], -3, 4, 3);
    });
});
