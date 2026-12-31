// Fjell runs a continuous circuit and touch-and-go. Taxi uses ground
// routes. The seated pilot uses normalized controls and measured motion
// for takeoff. Replay and observer cameras have no physics authority.
import { startApproach, steering, yawCorrection, outsideStrip } from "approach";
import { flightPlan } from "route";
import { profile } from "profile";
import { startCircuit } from "circuit";
import { losses } from "trialcase";
import { startTrial } from "recovery";
const {route,inbound,field}=flightPlan(profile);
const scale=profile.camera;
const pilot = 1, placement = 0, nose = field.nose;
const target = 8, mark = 100, deadline = 21;
let start, fx, fz, braking = false, finished = false;
let brakeAt, pitchAt, lengthAt, held = 0, peak = 0, compression = 0;

function view(v, distance) {
    // Leave the horizon level. Change from a following view to the fixed
    // brake gate early enough to see the aircraft arrive, dip and settle.
    const side = distance >= mark - 17;
    const x = side ? start.x + fx*(mark+3) - fz*12.5*scale : v.x - fx*15*scale - fz*8*scale;
    const z = side ? start.z + fz*(mark+3) + fx*12.5*scale : v.z - fz*15*scale + fx*8*scale;
    const y = start.y + (side ? .32 : 3.5)*scale;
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
    mission.objective(profile.label+"   /   TAXI\nTarget 8 m/s   /   Brake at orange posts");
    mission.vehicleRoute(pilot,[[start.x+fx*(mark+60),start.z+fz*(mark+60)]],target);
});
mission.every(.01,({seconds}) => {
    if (finished) return;
    const v=mission.vehicleMotion(placement,nose);
    if (circuit) return circuit(v,seconds);
    if (phase) {
        depart(v,seconds);
        if (!finished && phase>=ROLL && seconds>=nextReading) {
            // Refresh the existing status panel four times a second.
            nextReading=seconds+.25;
            const detail=phase===RETRACT ? Math.round(100*v.gear)+"% stowed" :
                Math.max(0,Math.round(v.y-start.y))+" m above field";
            mission.objective(label+"\n"+Math.round(v.airspeed)+" m/s   /   "+detail);
        }
        return;
    }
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
        mission.objective(profile.label+"   /   BRAKING\nEntry "+v.speed.toFixed(2)+" m/s");
    }
    if (!v.contact) return fail(v,"Lost nose contact");
    if (distance > mark+12) return fail(v,"Overran brake zone");
    peak=Math.max(peak,pitchAt-v.pitch);
    compression=Math.max(compression,lengthAt-v.leg);
    held=Math.abs(v.speed)<.1 && Math.abs(v.pitch-pitchAt)<.008 ? held+1 : 0;
    if (held<150) return;
    if (peak<.01 || compression<.03) return fail(v,"Insufficient weight transfer");
    phase=HOLD;
    release=seconds+4;
    mission.objective("PASS / BRAKES\n"+(distance-brakeAt).toFixed(1)+" m stop   "+
        (peak*180/Math.PI).toFixed(1)+" deg dip\n"+Math.round(compression*1000)+" mm compression");
});

// East valley runway. Metres along the strip and across it share the
// map survey datum. The two turns use the centreline of the apron.
const {cx,cz,ux,uz}=field;
function point(s,r=0) {return [cx+s*ux+r*uz,cz+s*uz-r*ux];}
const taxi=(profile.apron || [[640,40],[600,40],[594.82,39.32],[590,37.32],[585.86,34.14],
            [582.68,30],[580.68,25.18],[580,20],[579.32,14.82],
            [577.32,10],[574.14,5.86],[570,2.68],[565.18,.68],[560,0],
            [530,0],[500,0]]).map(([s,r])=>point(s,r));
const HOLD=1, TAXI=2, ALIGN=3, READY=4, ROLL=5, ROTATE=6, LIFT=7, RETRACT=8, CLIMB=9;
const {rotate:rotationSpeed,climbSpeed,climbPitch,align=.02}=profile;
let phase=0, release=0, go=0, airborne=0, stable=0, label="", nextReading=0;
function limit(x) {return Math.max(-1,Math.min(x,1));}
function status(next,text) {
    phase=next;
    label=text;
    nextReading=0;
    if(phase<ROLL) mission.objective(text);
}
function review(text) {
    finished=true;
    mission.objective(text);
    mission.finishObservation();
}
function follow(v,back,side,above) {
    const k=scale/Math.max(.001,Math.hypot(v.forwardX,v.forwardZ));
    const dx=(back*v.forwardX+side*v.forwardZ)*k;
    const dz=(back*v.forwardZ-side*v.forwardX)*k;
    // Retraction starts at 10 m above the field. Scaling the camera down
    // by the full span could otherwise put a transport shot underground.
    const height=Math.max(-8,above*scale);
    mission.camera(v.x-dx,v.y+height,v.z-dz,Math.atan2(dx,-dz),Math.atan2(-height,Math.hypot(back,side)*scale));
}
function depart(v,t) {
    if(t<release) return;
    const s=(v.x-cx)*ux+(v.z-cz)*uz, r=(v.x-cx)*uz-(v.z-cz)*ux;
    const h=v.forwardX*uz-v.forwardZ*ux;
    const height=v.y-start.y;
    if (phase<=READY) follow(v,16,9,6);
    else if (phase<ROTATE && v.speed<65) follow(v,17,-5,3);
    else if (phase<=LIFT) follow(v,6,-14,1);
    else if (phase===RETRACT) follow(v,5,-13,-4.8);
    else follow(v,18,-9,-2);
    if (!v.crewed) return review("FAIL   /   Pilot lost control");
    if (phase===HOLD) {
        mission.vehicleRoute(pilot,taxi,profile.taxi);
        status(TAXI,"TAXI   /   EAST APRON");
    }
    if (phase===TAXI && s<=560) status(ALIGN,"LINE UP   /   NORTHBOUND");
    if (phase<=ALIGN) {
        if(t-release>72*7/profile.taxi) return fail(v,"Taxi timeout");
        if(phase===ALIGN && s<503 && Math.abs(v.speed)<.1 && Math.abs(r)<1 && Math.abs(h)<align) {
            status(READY,"CENTRELINE   /   HOLD");
            go=t+1.5;
        }
        return;
    }
    if (t<go) return;
    if(phase===READY) status(ROLL,"TAKEOFF   /   FULL POWER");
    if(phase===ROLL && v.airspeed>=rotationSpeed) status(ROTATE,"ROTATE");
    if(second && !v.contacts && rollDistance===undefined)
        rollDistance=Math.round(touchStation-s);
    if(phase===ROTATE && v.contacts===0 && v.climb>2 && height>1) {
        airborne=t;
        status(LIFT,"POSITIVE CLIMB");
    }
    if(second && rollDistance!==undefined && v.contacts) return review("FAIL   /   Bounce");
    if (phase<LIFT && (s<-field.halfLength+150 || outsideStrip(field,v,r,h) || t-go>profile.rollSeconds)) {
        mission.flightControls(pilot,-1,0,0,0,0,false);
        finished=true;
        return mission.objective("FAIL   /   TAKEOFF ABORTED");
    }
    if(phase>=LIFT && (v.contacts || v.climb<=0 || Math.abs(v.bank)>.45))
        return review("FAIL   /   Climb lost");
    if(phase===LIFT && t-airborne>=1.5 && height>10)
        status(RETRACT,"GEAR UP   /   RETRACTING");
    if(phase===RETRACT && v.gear===1) status(CLIMB,"GEAR STOWED   /   CLIMB");
    if(t-go>profile.departureSeconds) return review("FAIL   /   Departure timeout");

    // Close the loop on heading, bank and pitch rate. Let speed build
    // before trimming power. The pilot never sets the flight path directly.
    const steer=steering(v,r,h);
    const rudder=yawCorrection(v,r,h);
    const roll=-route.control.roll*v.bank-route.control.rollDamping*v.rollRate;
    const pitch=phase<ROTATE?0:profile.pitchTrim+profile.pitchGain*(climbPitch-v.pitch)-profile.pitchDamping*v.pitchRate;
    const power=Math.max(0,Math.min(1,profile.power+profile.speedGain*(climbSpeed-v.airspeed)));
    mission.flightControls(pilot,power,limit(steer),limit(pitch),limit(roll),limit(rudder),phase>=RETRACT);
    if (phase!==CLIMB) return;
    const steady=height>120 && v.climb>profile.minClimb && Math.abs(v.airspeed-climbSpeed)<3 &&
        Math.abs(v.pitchRate)<.025 && Math.abs(v.pitch-climbPitch)<.06 &&
        Math.abs(v.bank)<.045 && Math.abs(h)<.025 && v.gear===1;
    stable=steady?stable+1:0;
    if(stable>=300) {
        if(second) {
            const result="PASS   /   TOUCH AND GO\n"+rollDistance+" m on wheels   /   Gear stowed";
            if(!losses) return review(result);
            mission.objective(result);
            circuit=startTrial(route,pilot,placement,t,losses,review,follow);
            return;
        }
        circuit=startCircuit(route,pilot,t,review,follow,returnToField);
        mission.objective("PASS   /   STABLE CLIMB");
    }
}
let circuit, second=false, touchStation, rollDistance;
function returnToField(v,t,margin) {
    mission.objective("PASS   /   MOUNTAIN CIRCUIT\n"+(route.gates.length-1)+" gates   /   "+margin+" m margin");
    circuit=startCircuit(inbound,pilot,t,review,follow,onFinal);
}
function onFinal(v,t) {
    circuit=startApproach(field,pilot,placement,t,start.y,review,follow,rotateAgain);
    circuit(v,t);
}
function rotateAgain(v,t,station) {
    touchStation=station;
    circuit=null;
    second=true;
    go=t;
    stable=0;
    status(ROTATE,"ROTATE   /   SECOND TAKEOFF");
    depart(v,t);
}
