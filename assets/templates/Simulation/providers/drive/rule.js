// Vehicle controls sample the pedal curve once for gentle low-speed input.
(rows, count) => {
    for (let i = 0; i < count * 8; i += 8)
        rows[i + 7] = rows[i] * rows[i];
}
