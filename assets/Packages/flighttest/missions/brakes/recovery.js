// Post-climb comparison for the public flight-test presets. Both cases use
// the same flight director and route gains. Only the observer schedules
// damage and checks physical separation through the vehicle API.
const target={altitude:420, speed:145, bank:.15};
const stations=[
    {delay:0,label:"FLAPERON",view:[12,3,6]},
    {delay:6,label:"STABILATOR",view:[12,-3,6]}
];
const clamp=(n,lo,hi)=>Math.min(hi,Math.max(lo,n));
const axis=n=>clamp(n,-1,1);

// Integrate persistent attitude errors to trim out asymmetry. Detect loss
// of tracking from measured bank, independently of what caused it.
function createPilot(actor,c) {
    let trim=0, offCourse=0, previous=0, recovering=false;
    return function fly(v,bank,dt) {
        const error=bank-v.bank;
        // A roll reversal starts a fresh response interval. A sustained
        // need for counter-stick in otherwise level flight also matters.
        const biased=bank===0 && Math.abs(v.rollRate)<.05 && Math.abs(trim)>.1;
        offCourse=bank===previous && (Math.abs(error)>.035 || biased) ? offCourse+dt : 0;
        previous=bank;
        if(offCourse>1.25) recovering=true;
        const track=(recovering?0:bank)-v.bank;
        trim=clamp(trim+dt*1.45*track,-.65,.65);
        const roll=c.roll*track-c.rollDamping*v.rollRate+trim;
        const climb=clamp((target.altitude-v.y)/c.altitudeLead,-16,22);
        const pitch=c.pitchTrim+c.pitch*(Math.asin(climb/Math.max(40,v.airspeed))-v.pitch)-c.pitchDamping*v.pitchRate;
        const power=c.cruise+c.speedGain*(target.speed-v.airspeed)+climb*c.climbGain;
        mission.flightControls(actor,clamp(power,0,1),0,axis(pitch),axis(roll),0,true);
        return recovering;
    };
}
export function startTrial(route,actor,placement,start,losses,review,follow) {
    const fly=createPilot(actor,route.control);
    let last=start, level=0, epoch, next=0, pending, update=0, title="LEVEL OFF";
    return function(v,t) {
        const dt=t-last;
        last=t;
        if(!v.crewed || v.contacts || v.y<=mission.mapHeight(v.x,v.z)+2)
            return review("RESULT   /   CONTACT OR PILOT LOST");
        if(Math.abs(v.bank)>1.45 || Math.abs(v.pitch)>1 || v.airspeed<85)
            return review("RESULT   /   CONTROL LIMIT EXCEEDED");
        if(pending) {
            if(!mission.vehiclePart(v.host,pending).detached) return review("FAIL   /   Section still attached");
            pending=null;
        }
        const steady=Math.abs(v.bank)<.025 && Math.abs(v.rollRate)<.018 &&
            Math.abs(v.pitchRate)<.015 && Math.abs(v.climb)<2 &&
            Math.abs(v.airspeed-target.speed)<3 && v.gear===1;
        level=steady?level+dt:0;
        if(epoch===undefined) {
            if(level>=1.5) epoch=t;
            else if(t-start>16) return review("FAIL   /   No steady entry");
        }
        const elapsed=epoch===undefined?-1:t-epoch;
        if(next<stations.length && elapsed>=stations[next].delay) {
            const part=losses[next];
            if(part) {
                mission.separatePart(placement,part);
                pending=part;
            }
            title=stations[next].label+(part?"   /   RELEASE":"   /   INTACT");
            ++next;
            update=level=0;
        }
        const probe=elapsed>=2 && elapsed<4;
        const recovering=fly(v,probe?target.bank:0,dt);
        if(elapsed>=9) follow(v,15,-5,4);
        else follow(v,...stations[elapsed>=5?1:0].view);
        if(elapsed>=13 && level>=2)
            return review("RESULT   /   STABLE\n"+(recovering?"Abort route   /   Return advised":"Holding course"));
        if(elapsed>=18) return review("RESULT   /   NOT STABLE IN TIME");
        if(t>=update && t-start>1.2) {
            update=t+.2;
            const state=recovering?"RECOVER":probe?"TURN":"TRIM";
            mission.objective(title+"\n"+state+"   /   "+(v.bank*180/Math.PI).toFixed(1)+" deg   /   "+Math.round(v.airspeed)+" m/s");
        }
    };
}
