// Weather samples the snow fraction over a four-degree transition.
// The water budget assigns all remaining precipitation to rain.
(rows, count) => {
    for (let i = 0; i < count * 8; i += 8)
        rows[i + 7] = Math.min(1, Math.max(0, 3 - 5 * rows[i]));
}
