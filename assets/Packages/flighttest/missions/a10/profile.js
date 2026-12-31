// The common Fjell pilot reads this light twin-jet test profile. Speeds
// use m/s, angles radians, heights metres and time seconds.
export const profile={
    label:"A-10", camera:1.65, taxi:6, rotate:78, climbSpeed:125, climbPitch:.18,
    align:.04, apron:[[640,40],[600,40],[585.86,34.14],[580,20],[574.14,5.86],[560,0],[530,0],[500,0]],
    minClimb:12, departureSeconds:54, rollSeconds:28, power:.56, speedGain:.04,
    pitchTrim:.12, pitchGain:3.3, pitchDamping:1.25,
    cruise:137, final:107, maxBank:1.08, minSpeed:87,
    control:{cruise:.25, climbGain:.014},
    landing:{speed:92, powerSpeed:98, flare:14, trim:.24, descentPitch:-.005, flarePitch:.065,
             idle:.24, timeout:62}
};
