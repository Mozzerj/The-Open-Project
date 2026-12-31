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

// Return round the south shoulder. Share the route pilot, its safety
// margins and the preceding exit fix. The last point aims up the strip.
export const inbound = {
    ...route, label:"RETURN", timeout:220, minSpeed:108,
    gates:[
        route.gates[route.gates.length-1],
        [-650, 5400, 245,163,"West river"],
        [-680, 7300, 275,154,"Foothills"],
        [-680, 8200, 385,149,"South turn"],
        [-531,9005, 475,149,"South turn"],
        [-103,9704, 560,149,"South turn"],
        [ 547,10202, 670,149,"South turn"],
        [1215,10419, 850,149,"Ridge climb"],
        [1567,10447, 935,149,"Ridge climb"],
        [2470,10447,1120,152,"Shoulder"],
        [3590,10447,1120,152,"High point"],
        [4860,10447, 1000,152,"East crossing"],
        [6430,10447, 826,150,"East crossing"],
        [7880,10447, 610,144,"East crossing"],
        [ 9148,10447, 480,140,"Base turn"],
        [ 9721,10341, 449,136,"Base turn"],
        [10219,10036, 418,132,"Base turn"],
        [10574, 9573, 387,129,"Base turn"],
        [10739, 9014, 354,125,"Intercept"],
        [10693, 8433, 324,122,"Intercept"],
        [10519, 7781, 265,118,"Final"]
    ],
    lookout:null, chase:[[1,22,7,4],[4,16,-13,3],[8,21,0,7],[14,16,-11,3],[18,24,4,6]]
};

// Measurements refer to the aircraft origin, the local field datum
// and the paved strip. Positive station points back towards the approach.
export const field={
    cx:9600, cz:4352, ux:.258819045, uz:.965925826,
    halfLength:1000, halfWidth:20, aim:655, slope:.0524,
    speed:96, flare:14, trim:.24, descentPitch:-.005, flarePitch:.065,
    idle:.17, speedGain:.05, pitchGain:3.3, damping:1.25,
    // Final checks are in metres, seconds, m/s and radians. The aim
    // station defines the glide line. Actual contact follows the flare.
    mains:[0,1], nose:2, minRoll:140, minSeconds:1.5, powerSpeed:108,
    minAcceleration:3, minCompression:.002, settleSeconds:.3,
    checkAt:1700, maxOffset:5, speedError:9, bankLimit:.10,
    headingError:.04, maxSink:9, touchdownSink:3.5, lastTouch:130,
    timeout:55, abortPitch:.25, abortSeconds:5,
    trackSeconds:4, maxCorrection:.07, glideResponse:360, bankGain:2.2, rollDamping:.9,
    // Camera offsets use metres behind, across and above the aircraft.
    gearView:[6,13,-4], finalView:[22,-4,5], flareView:[7,-13,1.1],
    groundView:[2,-13,.35], sideViewAt:1350, groundViewAt:810
};

// Keep one set of geographic gates. An alternate profile can cap the
// speed on the crossing and slow progressively for the final turn.
export function flightPlan(profile) {
    if(!profile.label || !["camera","taxi","rotate","climbSpeed","climbPitch","minClimb",
        "departureSeconds","rollSeconds","power","speedGain","pitchGain","pitchDamping"]
        .every(k=>Number.isFinite(profile[k]) && profile[k]>0) || !Number.isFinite(profile.pitchTrim) ||
        profile.rotate>=profile.climbSpeed || !((profile.align??.02)>0 && (profile.align??.02)<=field.headingError))
        throw Error("Invalid departure profile");
    const runway={...field,...profile.landing};
    if(profile.cruise===undefined) return {route,inbound,field:runway};
    if(![profile.cruise,profile.final,profile.climbGrade??1].every(v=>Number.isFinite(v) && v>0))
        throw Error("Invalid route speeds or climb grade");
    const referenceSpeed=inbound.gates[inbound.gates.length-1][3];
    const control={...route.control,...profile.control};
    function leg(plan) {
        const gates=plan.gates.map(([x,z,y,speed,label])=>[
            x,z,y,Math.min(profile.cruise,speed*profile.final/referenceSpeed),label
        ]);
        // Plan backwards from high passes. A slower climber needs to
        // start earlier, without relaxing a single clearance check.
        if(profile.climbGrade) for(let i=gates.length-2;i>=0;--i) {
            const a=gates[i], b=gates[i+1];
            a[2]=Math.max(a[2],b[2]-profile.climbGrade*Math.hypot(b[0]-a[0],b[1]-a[1]));
        }
        return {...plan, gates, control, maxBank:profile.maxBank, minSpeed:profile.minSpeed,
                timeout:plan.timeout*170/profile.cruise};
    }
    return {route:leg(route),inbound:leg(inbound),field:runway};
}
