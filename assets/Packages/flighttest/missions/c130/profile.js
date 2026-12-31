// The common Fjell pilot reads this lightly loaded transport profile.
// Use metres, seconds and radians. Keep the gear on the pavement and
// survey the wider graded corridor for the high wing.
export const profile={
    label:"C-130H", camera:3.45, taxi:5, rotate:66, climbSpeed:98, climbPitch:.135,
    align:.04, apron:[[640,40],[600,40],[590,37],[576,18],[530,-1],[500,0]],
    minClimb:9, departureSeconds:70, rollSeconds:31, power:.70, speedGain:.055,
    pitchTrim:.12, pitchGain:3.3, pitchDamping:1.25,
    cruise:112, final:86, climbGrade:.18, maxBank:.96, minSpeed:72,
    control:{cruise:.36, climbGain:.021, roll:2.8, rollDamping:1.1},
    landing:{speed:79, powerSpeed:83, flare:13, trim:.165, descentPitch:-.005, flarePitch:.065,
             trackSeconds:7, bankGain:2.8, rollDamping:1.4, idle:.36, timeout:75, clearHalfWidth:24, gearHalfWidth:3, maxOffset:2.5}
};
