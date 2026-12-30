// The mission's AI observes known contacts. The authority checks action eligibility.
// Only use the current batch. Private JavaScript globals do not survive saves.
(rows, count) => {
    for (let i = 0; i < count * 8; i += 8) {
        rows[i + 6] = rows[i + 2] ? Math.min(100, rows[i + 6] + 1) : 0;
        rows[i + 7] = rows[i + 6] > 0 ? 1 : 0;
    }
}
