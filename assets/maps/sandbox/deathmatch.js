// Both teams use the public patrol API. Each route leaves its protected
// start, crosses the centre and searches the opposing half of the arena.
mission.onStart(() => {
    for (let id = 1; id <= 15; ++id) {
        const side = id < 8 ? 1 : -1;
        const x = (id % 8) * 20 - 70;
        const exit = x + side * 9;
        mission.patrol(id, [[exit,101*side], [exit,86*side],
            [x,55*side], [x,17*side], [x,-44*side], [x,-73*side],
            [x,-17*side], [x,44*side], [exit,86*side]]);
    }
});
// Retry blocked approaches on a slow timer. Never poll paths per frame.
mission.every(10, () => {
    for (let id = 1; id <= 15; ++id)
        if (mission.navigation(id).status === "failed") mission.replan(id);
});
