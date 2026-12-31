// The observer mission calls this pilot after the return gates. Measure the
// real gear and runway-relative motion through the public vehicle API. Reuse
// departure steering on the ground and hand back to the same rotation logic.
const bounded=x=>Math.max(-1,Math.min(1,x));
export function steering(v,r,h) {
    return (-.12*r-2.4*h-.38*v.yawRate)/(1+.004*v.speed*v.speed);
}
export function yawCorrection(v,r,h) {
    return -.33*h-.012*r-.37*v.yawRate;
}

// A wide wing may overhang pavement only inside a surveyed obstacle-free
// corridor. Include the projected fore/aft extent during yaw.
export function outsideStrip(p,v,r,h) {
    const edge=Math.abs(r)+Math.abs(h)*v.halfLength;
    return edge+(p.gearHalfWidth??v.halfWidth)>=p.halfWidth ||
           edge+v.halfWidth>=(p.clearHalfWidth??p.halfWidth);
}

export function startApproach(p,actor,placement,begin,level,review,follow,rotate) {
    const width=p.clearHalfWidth??p.halfWidth;
    if(width<p.halfWidth || width>24 || (p.gearHalfWidth??1)<=0 || !Object.values(p).flat().every(Number.isFinite) ||
       Math.abs(Math.hypot(p.ux,p.uz)-1)>.001 || p.maxOffset<=0 || p.halfWidth<=p.maxOffset || p.halfWidth>24 ||
       p.halfLength<=p.aim || p.lastTouch<=0 || p.aim<=p.lastTouch || p.checkAt<=p.halfLength ||
       p.powerSpeed<=p.speed || p.slope<=0 || p.flare<=0 || p.speed<=0 ||
       p.minCompression<=0 || p.minRoll<=0 || p.minSeconds<=0 || p.minAcceleration<=0 ||
       p.timeout<=0 || p.settleSeconds<=0 || p.trackSeconds<=0 || p.glideResponse<=0 || p.abortSeconds<=0 ||
       [p.gearView,p.finalView,p.flareView,p.groundView].some(view=>view.length!==3) ||
       p.mains.length!==2 || new Set([...p.mains,p.nose]).size!==3)
        throw Error("Invalid runway, approach limits or gear layout");
    let label, next=0, touchdown, station, slow, pressed, loadedAt, full=false;
    let freeLeft,freeRight, abort, reason, previous;
    const main=i=>mission.vehicleMotion(placement,p.mains[i]);
    const fail=why=>review("FAIL   /   "+why);
    const ground=mission.mapHeight(p.cx,p.cz);
    // Survey the final and strip once in overlapping squares. Spread work
    // over ticks, starting at the near end. Include static runway obstacles.
    // Two boxes enclose the two halves of each rotated strip segment.
    // Its half diagonal bounds both world axes, even on diagonal fields.
    const side=width*.5, size=Math.hypot(side,p.halfWidth*.5);
    let probe=p.checkAt;
    return function approach(v,t) {
        const s=(v.x-p.cx)*p.ux+(v.z-p.cz)*p.uz, r=(v.x-p.cx)*p.uz-(v.z-p.cz)*p.ux;
        const h=v.forwardX*p.uz-v.forwardZ*p.ux;
        const y=v.y-level, flare=v.y-ground<p.flare;
        if(!v.crewed) return fail("Pilot lost control");
        const shot=abort || s<p.groundViewAt ? p.groundView :
            s<p.sideViewAt ? p.flareView : v.gear ? p.gearView : p.finalView;
        follow(v,shot[0],shot[1],shot[2]);
        if(!touchdown && !abort) {
            if(v.gear===0 && freeLeft===undefined && !v.contacts) {
                freeLeft=main(0).leg;
                freeRight=main(1).leg;
            }
            if(probe>=-p.halfLength) {
                const x=p.cx+probe*p.ux, z=p.cz+probe*p.uz;
                const high=Math.max(mission.mapHeight(x+side*p.uz,z-side*p.ux,size),
                                    mission.mapHeight(x-side*p.uz,z+side*p.ux,size));
                const allowance=Math.max(0,(probe-p.halfLength)*p.slope);
                if(high>ground+allowance+.5) reason="Runway obstructed";
                probe-=p.halfWidth;
            }
            if(s<=p.checkAt && (v.gear!==0 || freeLeft===undefined ||
               Math.abs(r)>p.maxOffset || Math.abs(h)>p.headingError || Math.abs(v.bank)>p.bankLimit ||
               Math.abs(v.airspeed-p.speed)>p.speedError || v.climb < -p.maxSink))
                reason="Unstable approach";
            if(s<p.lastTouch || t-begin>p.timeout) reason="No touchdown in zone";
            if(reason) abort=t;
        }
        if(abort) {
            if(v.contacts) return fail(reason+" / contact");
            if(t-abort>=p.abortSeconds) return fail(reason+(v.climb>0?" / go-around":" / climb failed"));
            mission.flightControls(actor,1,0,bounded(p.trim+p.pitchGain*(p.abortPitch-v.pitch)-p.damping*v.pitchRate),
                bounded(-p.bankGain*v.bank-p.rollDamping*v.rollRate),0,false);
            if(t===abort) mission.objective("GO AROUND   /   "+reason);
            return;
        }
        if(!touchdown && v.contacts) {
            if(!previous || freeLeft===undefined || v.contact || v.gear!==0 || s>p.halfLength-v.halfLength ||
               previous.climb>=0 || previous.climb < -p.touchdownSink)
                return fail("Invalid touchdown");
            touchdown=t;
            station=s;
            slow=v.airspeed;
        }
        if(touchdown) {
            if(v.contacts<=Number(v.contact) || v.gear!==0) return fail("Bounce or gear unlocked");
            if(s< -p.halfLength || outsideStrip(p,v,r,h) || t-begin>p.timeout)
                return fail("Runway limits");
            // A ray touching the road alone is insufficient. Both springs
            // must compress and stay compressed during the qualifying roll.
            if(!full) {
                const a=main(0), b=main(1);
                if(a.contact && b.contact && freeLeft-a.leg>=p.minCompression && freeRight-b.leg>=p.minCompression) {
                    if(!pressed) { pressed=t; loadedAt=s; }
                    if(t-pressed>=p.minSeconds && loadedAt-s>=p.minRoll) full=true;
                } else if(pressed || t-touchdown>p.settleSeconds) return fail("Main gear unloaded");
            }
            slow=Math.min(slow,v.airspeed);
            if(full && v.airspeed>=p.powerSpeed && v.airspeed-slow>=p.minAcceleration)
                return rotate(v,t,station);
        }
        // Use bank to close the approach line. Rudder correction in the air
        // caused sideslip and tyre scrub. Engage it only on contact.
        const k=p.trackSeconds*v.airspeed;
        const bank=bounded(-2*v.airspeed*(h+r/k)/(9.81*p.trackSeconds));
        const roll=p.bankGain*(bank-v.bank)-p.rollDamping*v.rollRate;
        const dy=(s-p.aim)*p.slope-y;
        const pitch=flare?p.flarePitch:p.descentPitch+Math.max(-p.maxCorrection,Math.min(p.maxCorrection,dy/p.glideResponse));
        const elevator=touchdown?0:p.trim+p.pitchGain*(pitch-v.pitch)-p.damping*v.pitchRate;
        const throttle=touchdown?(full?1:0):Math.min(1,Math.max(0,p.idle+p.speedGain*(p.speed-v.airspeed)));
        mission.flightControls(actor,throttle,bounded(steering(v,r,h)),bounded(elevator),bounded(roll),
            touchdown?bounded(yawCorrection(v,r,h)):0,false);
        previous=v;
        const state=full?"POWER   /   ACCELERATE":touchdown?"TOUCHDOWN   /   ROLL":flare?"FLARE":
            v.gear?"GEAR DOWN   /   EXTENDING":"FINAL   /   GEAR LOCKED";
        if(state!==label || t>=next) {
            label=state;
            next=t+.2;
            const detail=touchdown?Math.round(station-s)+" m on wheels":Math.round(Math.max(0,y))+" m above field";
            mission.objective(state+"\n"+Math.round(v.airspeed)+" m/s   /   "+detail);
        }
    };
}
