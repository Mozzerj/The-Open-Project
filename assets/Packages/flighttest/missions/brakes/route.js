// Fjell flight-test data. The circuit pilot reads metres in the local world
// and speeds in m/s. Heights use the survey datum, including the ridge climb.
// The first point anchors the incoming leg. Later rows are crossing gates.
// [east, south, altitude, airspeed, label]
export const route = {
    gates: [
        [9270, 3110, 332, 140, "Departure"],
        [8850, 1550, 204, 170, "East valley"],
        [8440,  140, 203, 178, "Narrows"],
        [8010,-1350, 198, 168, "North bend"],
        [7730,-2350, 250, 158, "Ridge entry"],
        [7390,-3200, 488, 156, "Climbing turn"],
        [6700,-3890, 818, 156, "High traverse"],
        [5570,-4290,1070, 161, "East lip"],
        [4370,-4320,1105, 170, "Saddle"],
        [3200,-4290,1270, 165, "West lip"],
        [2110,-4180, 865, 159, "Descent"],
        [1060,-3740, 490, 157, "Lake turn"],
        [ 365,-2860, 214, 159, "West valley"],
        [ 130,-1530, 130, 170, "Lake"],
        [ -45,  240, 130, 183, "Outlet"],
        [-375, 1820, 170, 178, "South bend"],
        [-525, 3500, 170, 165, "Valley exit"]
    ],
    // Change chase offset at a leg boundary [leg, back, side, above].
    // The fixed pass camera uses east, south, height above the rock and
    // horizontal cut distance. Removing it leaves just the chase shots.
    chase: [[1,22,6,5],[3,13,-16,3],[4,23,2,6],[7,18,12,5],
            [9,24,-4,6],[11,22,4,9],[13,9,18,4],[15,21,-6,5]],
    lookout: {x:3170, z:-4350, above:12, range:345},
    gateWidth: 390, gateHeight: 180, timeout: 170,
    lookAhead: 4.2, maxBank: 1.16, maxClimb: 64, maxDescent: 62,
    minSpeed: 126, maxSpeed: 224, minClearance: 55,
    forecast: 3, pullUp: 12, escapeTime: 4, envelopeMargin: 2,
    // Pilot response, separate from the aircraft's physical definition.
    control: {
        roll: 2.2, rollDamping: .9, pitch: 3.1, pitchDamping: 1.15,
        pitchTrim: .015, bankTrim: .41, altitudeLead: 2.8, speedLead: 1.5,
        cruise: .19, speedGain: .05, climbGain: .006,
        escapePitch: .25, escapeTrim: .12, escapeGain: 3.3, escapeDamping: 1.25
    }
};
