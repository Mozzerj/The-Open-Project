// Reusable observer pilot. The mission supplies the route and seat owner.
// Only measured motion feeds back into ordinary flight controls. Metres,
// seconds and radians throughout. The renderer never moves the vehicle.
const clamp=(x,lo,hi)=>Math.max(lo,Math.min(hi,x));
const axis=x=>clamp(x,-1,1);

export function startCircuit(plan,actor,startTime,review,follow,complete) {
    const gates=plan.gates, last=gates.length-1;
    if(last<1 || !gates.every(g=>g.length===5 && g.slice(0,4).every(Number.isFinite) &&
        g[3]>0 && typeof g[4]==="string")) throw Error("Expected flight gates with x, z, height, speed and label");
    for(const key of ["gateWidth","gateHeight","timeout","lookAhead","maxBank","maxClimb",
        "maxDescent","minSpeed","maxSpeed","minClearance","forecast","pullUp","escapeTime","envelopeMargin"])
        if(!Number.isFinite(plan[key]) || plan[key]<=0) throw Error("Invalid route "+key);
    if(plan.maxBank>=Math.PI/2 || plan.minSpeed>=plan.maxSpeed ||
       Math.max(plan.maxClimb,plan.maxDescent)>=plan.minSpeed ||
       gates.some(g=>g[3]<plan.minSpeed || g[3]>plan.maxSpeed))
        throw Error("Incompatible flight limits");
    const c=plan.control;
    if(!c || !["roll","rollDamping","pitch","pitchDamping","pitchTrim","bankTrim","altitudeLead",
        "speedLead","cruise","speedGain","climbGain","escapePitch","escapeTrim","escapeGain",
        "escapeDamping"].every(k=>Number.isFinite(c[k])) || c.altitudeLead<=0 || c.speedLead<0)
        throw Error("Invalid circuit pilot gains");
    if(!plan.chase.length || plan.chase[0][0]!==1 || plan.chase.some((shot,i)=>
        shot.length!==4 || !shot.every(Number.isFinite) || !Number.isInteger(shot[0]) ||
        (i>0 && shot[0]<=plan.chase[i-1][0]) || shot[0]>last || shot[1]**2+shot[2]**2<1))
        throw Error("Expected ordered chase shots starting at gate 1");
    const legs=[];
    // Resolve directions once. The look-ahead point can cross several gates,
    // but the aircraft must cross each actual end plane in order.
    for(let i=0;i<last;i++){
        const a=gates[i],b=gates[i+1],dx=b[0]-a[0],dz=b[1]-a[1];
        const length=Math.hypot(dx,dz);
        if(length<1) throw Error("Overlapping flight gates at "+(i+1));
        legs.push({x:dx/length,z:dz/length,length});
    }
    let index=0, progress=0, display=0;
    function sample(m,field) {
        m+=progress;
        let k=index;
        while(k<last-1 && m>legs[k].length) m-=legs[k++].length;
        const f=clamp(m/legs[k].length,0,field<2?2:1);
        return gates[k][field]+f*(gates[k+1][field]-gates[k][field]);
    }
    let previous, radius=0, coveredX,coveredZ,top,minimum=Infinity,scan=0,escape=0;
    // The public API allows eight terrain queries per tick, each with
    // half-width up to 24 m. Tile a wide footprint into four equal squares.
    let probes=0,pad=0;
    function upper(x,z,r){
        if(r<=24) {
            ++probes;
            return mission.mapHeight(x,z,r);
        }
        probes+=4;
        const h=r*.5;
        return Math.max(mission.mapHeight(x-h,z-h,h),mission.mapHeight(x+h,z-h,h),
                        mission.mapHeight(x-h,z+h,h),mission.mapHeight(x+h,z+h,h));
    }
    // A disk enclosing the whole banked airframe fits in the cached square.
    // Refresh before it leaves. Both endpoints must fit, so the straight
    // sweep between consecutive physics ticks is always covered too.
    function clearance(v){
        if(!previous) {
            radius=Math.hypot(v.halfWidth,v.halfLength)+plan.envelopeMargin;
            const bound=radius+plan.maxSpeed*.01<=24?24:48;
            pad=Math.min(bound-radius,Math.max(3,radius*.5));
            previous=v;
        }
        if(top===undefined || Math.max(Math.abs(v.x-coveredX),Math.abs(v.z-coveredZ))>pad){
            if(Math.max(Math.abs(v.x-previous.x),Math.abs(v.z-previous.z))>pad)
                return false;
            coveredX=v.x; coveredZ=v.z;
            top=upper(v.x,v.z,radius+pad);
        }
        const margin=Math.min(v.y,previous.y)-radius-top;
        minimum=Math.min(minimum,margin);
        return margin>=plan.minClearance;
    }
    const lookout=plan.lookout;
    if(lookout && (![lookout.x,lookout.z,lookout.above,lookout.range].every(Number.isFinite) ||
       lookout.range<=0 || lookout.above<=0)) throw Error("Invalid lookout");
    const eye=lookout && mission.mapHeight(lookout.x,lookout.z)+lookout.above;
    let shot=0;
    function watch(v) {
        if(lookout){
            const dx=v.x-lookout.x,dz=v.z-lookout.z, range=Math.hypot(dx,dz);
            if(range<lookout.range) {
                mission.camera(lookout.x,eye,lookout.z,Math.atan2(dx,-dz),
                    clamp(Math.atan2(v.y-eye,range),-1.55,1.55));
                return;
            }
        }
        while(shot+1<plan.chase.length && plan.chase[shot+1][0]<=index+1) ++shot;
        const offset=plan.chase[shot];
        follow(v,offset[1],offset[2],offset[3]);
    }
    const fail=why=>review("FAIL   /   "+why);
    return function fly(v,t) {
        probes=0;
        watch(v);
        if(!v.crewed) return fail("Pilot lost control");
        if(v.contacts || v.gear!==1) return fail("Check gear or ground contact");
        if(t-startTime>plan.timeout) return fail("Circuit timeout");
        if(v.airspeed<plan.minSpeed || v.airspeed>plan.maxSpeed) return fail("Airspeed");
        if(!previous && Math.hypot(v.halfWidth,v.halfLength)+plan.envelopeMargin+plan.maxSpeed*.01>48)
            return fail("Airframe exceeds clearance probe");
        if(!clearance(v)) return fail("Clearance lost");
        // At a handover the approach can spend three probes surveying
        // the strip. Do not forecast beyond the end of the last leg.
        const leg=legs[index],a=gates[index],b=gates[index+1];
        const along=(v.x-a[0])*leg.x+(v.z-a[1])*leg.z;
        if(!escape && t>=scan && (index+1<last || along<leg.length)){
            scan=t+.1;
            const dt=plan.forecast;
            const ahead=v.airspeed*dt;
            const high=upper(sample(ahead,0),sample(ahead,1),radius);
            // Predict an achievable climb from measured vertical speed.
            const ramp=Math.min(dt,Math.max(0,(plan.maxClimb-v.climb)/plan.pullUp));
            const rise=v.climb*ramp+.5*plan.pullUp*ramp*ramp+plan.maxClimb*(dt-ramp);
            if(v.y+rise-high<radius+plan.minClearance) escape=t;
        }
        if(escape){
            mission.flightControls(actor,1,0,axis(c.escapeTrim+c.escapeGain*(c.escapePitch-v.pitch)-c.escapeDamping*v.pitchRate),
                axis(-c.roll*v.bank-c.rollDamping*v.rollRate),0,true);
            previous=v;
            if(t-escape>=plan.escapeTime) return fail("Route blocked / climb-out");
            return mission.objective("ABORT   /   Terrain ahead");
        }
        progress=along;
        if(progress>=leg.length){
            const overshoot=progress-leg.length;
            const move=(v.x-previous.x)*leg.x+(v.z-previous.z)*leg.z;
            if(move<=0 || overshoot>move) return fail("Gate out of order");
            const f=overshoot/move;
            const x=v.x+(previous.x-v.x)*f, z=v.z+(previous.z-v.z)*f;
            const y=v.y+(previous.y-v.y)*f;
            if(Math.abs((x-b[0])*leg.z-(z-b[1])*leg.x)>plan.gateWidth ||
               Math.abs(y-b[2])>plan.gateHeight) return fail("Missed "+b[4]);
            if(++index===last) return complete(v,t,Math.floor(minimum));
            progress=0;
            display=0;
        }
        previous=v;
        const reach=plan.lookAhead*v.airspeed;
        const dx=sample(reach,0)-v.x, dz=sample(reach,1)-v.z;
        const distance=Math.max(1,Math.hypot(dx,dz));
        const sine=(v.forwardX*dz-v.forwardZ*dx)/(distance*Math.cos(v.pitch));
        const bank=clamp(Math.atan2(2*v.airspeed*v.airspeed*sine,9.81*distance),-plan.maxBank,plan.maxBank);
        const roll=c.roll*(bank-v.bank)-c.rollDamping*v.rollRate;
        const dy=clamp((sample(v.airspeed*c.altitudeLead,2)-v.y)/c.altitudeLead,-plan.maxDescent,plan.maxClimb);
        const load=1/Math.max(.35,Math.cos(v.bank));
        const pitch=c.pitchTrim+c.bankTrim*(load-1)+c.pitch*(Math.asin(dy/v.airspeed)-v.pitch)-c.pitchDamping*v.pitchRate;
        const power=c.cruise+c.speedGain*(sample(v.airspeed*c.speedLead,3)-v.airspeed)+dy*c.climbGain;
        mission.flightControls(actor,clamp(power,0,1),0,axis(pitch),axis(roll),0,true);
        if(t>=display && probes<8){
            display=t+.25;
            mission.objective((plan.label || "GATE")+" "+(index+1)+"/"+last+"   /   "+gates[index+1][4]+"\n"+
                Math.round(v.airspeed)+" m/s   /   "+Math.round(v.y-mission.mapHeight(v.x,v.z))+" m AGL");
        }
    };
}
