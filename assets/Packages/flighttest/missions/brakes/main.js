// The ground trial uses only ordinary AI routes. The vehicle decides how
// far it rolls, how much the legs compress and when the airframe settles.
const pilot = 1, placement = 0, nose = 2;
const target = 8, mark = 100, deadline = 21;
let start, fx, fz, braking = false, finished = false;
let brakeAt, pitchAt, lengthAt, held = 0, peak = 0, compression = 0;

function view(v, distance) {
    // Leave the horizon level. Change from a following view to the fixed
    // brake gate early enough to see the aircraft arrive, dip and settle.
    const side = distance >= mark - 17;
    const x = side ? start.x + fx*(mark+3) - fz*12.5 : v.x - fx*15 - fz*8;
    const z = side ? start.z + fz*(mark+3) + fx*12.5 : v.z - fz*15 + fx*8;
    const y = start.y + (side ? .32 : 3.5);
    const aim = side ? Math.min(3,Math.max(-9,distance-mark+3)) : 0;
    const dx = (side ? start.x+fx*(mark+aim) : v.x) - x;
    const dz = (side ? start.z+fz*(mark+aim) : v.z) - z;
    mission.camera(x,y,z,Math.atan2(dx,-dz),side ? -.035 : -.185);
}
function stop(v) {
    // The AI holds the brake after reaching its last waypoint.
    mission.vehicleRoute(pilot,[[v.x,v.z]],target);
}
function fail(v,why) {
    stop(v);
    finished = true;
    mission.objective("FAIL  /  "+why);
}
mission.onStart(() => {
    mission.seat(pilot,placement,0);
    start=mission.vehicleMotion(placement,nose);
    fx=start.forwardX;
    fz=start.forwardZ;
    view(start,0);
    mission.objective("F-16C   /   TAXI\nTarget 8 m/s   /   Brake at orange posts");
    mission.vehicleRoute(pilot,[[start.x+fx*(mark+60),start.z+fz*(mark+60)]],target);
});
mission.every(.01,({seconds}) => {
    if (finished) return;
    const v=mission.vehicleMotion(placement,nose);
    const distance=(v.x-start.x)*fx+(v.z-start.z)*fz;
    view(v,distance);
    if (!v.crewed) return fail(v,"Pilot lost control");
    if (seconds>deadline) return fail(v,"Taxi or braking timed out");
    if (Math.abs((v.x-start.x)*fz-(v.z-start.z)*fx)>2) return fail(v,"Left taxi line");
    if (!braking) {
        if (distance < mark) return;
        if (Math.abs(v.speed-target)>1) return fail(v,"Speed outside test range");
        stop(v);
        braking=true;
        brakeAt=distance;
        pitchAt=v.pitch;
        lengthAt=v.leg;
        mission.objective("F-16C   /   BRAKING\nEntry "+v.speed.toFixed(2)+" m/s");
    }
    if (!v.contact) return fail(v,"Lost nose contact");
    if (distance > mark+12) return fail(v,"Overran brake zone");
    peak=Math.max(peak,pitchAt-v.pitch);
    compression=Math.max(compression,lengthAt-v.leg);
    held=Math.abs(v.speed)<.1 && Math.abs(v.pitch-pitchAt)<.008 ? held+1 : 0;
    if (held<150) return;
    if (peak<.01 || compression<.03) return fail(v,"Insufficient weight transfer");
    finished=true;
    mission.objective("PASS / BRAKES\n"+(distance-brakeAt).toFixed(1)+" m stop   "+
        (peak*180/Math.PI).toFixed(1)+" deg dip\n"+Math.round(compression*1000)+" mm compression");
});
