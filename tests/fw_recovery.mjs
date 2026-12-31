// Run with node tests/fw_recovery.mjs. Replay the same instrument readings through
// the public recovery pilot. The C++ flight checks cover actual separation physics.
import {strict as assert} from "node:assert";
import {readFile} from "node:fs/promises";

async function source(name) {
    const file=new URL("../assets/Packages/flighttest/missions/brakes/"+name+".js",import.meta.url);
    return import("data:text/javascript;base64,"+(await readFile(file)).toString("base64"));
}
const {route}=await source("route");
const {startTrial}=await source("recovery");
const {losses:intact}=await source("baseline");
const {losses:staged}=await source("failures");

function run(losses,read=()=>({}),stuck="") {
    let tick=0,result;
    const commands=[],releases=[],checks=[],states=[];
    const level={host:53,x:0,z:0,y:420,airspeed:145,climb:0,pitch:0,pitchRate:0,
        bank:0,rollRate:0,gear:1,crewed:true,contacts:0};
    globalThis.mission={
        mapHeight:()=>20,
        objective:text=>states.push(text),
        separatePart(placement,id) {
            assert.equal(placement,2);
            releases.push([tick,id]);
        },
        vehiclePart(host,id) {
            assert.equal(host,level.host);
            checks.push([tick,id]);
            return {detached:id!==stuck};
        },
        flightControls(actor,power,steer,pitch,roll,rudder,gearUp) {
            assert.equal(actor,7);
            assert.equal(gearUp,true);
            assert(power>=0 && power<=1);
            assert([steer,pitch,roll,rudder].every(v=>Math.abs(v)<=1));
            commands.push([power,steer,pitch,roll,rudder]);
        }
    };
    const fly=startTrial(route,7,2,0,losses,text=>{result=text;},()=>{});
    while(!result && tick<4000) {
        ++tick;
        fly({...level,...read(tick)},tick/100);
    }
    assert(result,"Trial never ended");
    return {commands,releases,checks,states,result};
}

// Track the brief bank request after a small response delay.
const tracking=t=>({bank:t>=375 && t<575 ? .15 : 0});
const control=run(intact,tracking), loss=run(staged,tracking);
assert.deepEqual(control.releases,[]);
assert.deepEqual(control.checks,[]);
assert.deepEqual(loss.releases,[[150,"flaperon_left"],[750,"stabilator_right"]]);
assert.deepEqual(loss.checks,loss.releases.map(([t,id])=>[t+1,id]));
assert.deepEqual(loss.commands,control.commands);
assert.equal(loss.result,control.result);
assert.match(loss.result,/STABLE\nHolding course/);
assert(!control.states.some(s=>s.includes("RECOVER")));

// A single bad entry reading resets the full level-flight interval.
assert.equal(run(staged,t=>t===100?{climb:5}:{}).releases[0][0],250);
const blocked=run(staged,()=>({gear:0}));
assert.deepEqual(blocked.releases,[]);
assert.match(blocked.result,/No steady entry/);
for(const id of staged)
    assert.match(run(staged,tracking,id).result,/Section still attached/);

// Holding level through the turn creates sustained tracking error. The pilot
// abandons the bank request before the turn ends even with no releases.
const stalled=run(intact);
assert(stalled.states.some(s=>s.includes("RECOVER")));
assert(stalled.commands[360][3]>stalled.commands[505][3]);
assert.match(stalled.result,/Return advised/);
assert.match(run(staged,t=>t>800?{climb:5}:{}).result,/NOT STABLE IN TIME/);
for(const bad of [{crewed:false},{contacts:1},{y:22},{airspeed:80},{bank:1.5},{pitch:1.1}]) {
    const stop=run(staged,()=>bad);
    assert.match(stop.result,/CONTACT OR PILOT LOST|CONTROL LIMIT EXCEEDED/);
    assert.deepEqual(stop.commands,[]);
    assert.deepEqual(stop.releases,[]);
}
console.log("Recovery entry, matched controls, staged releases, abort and safety checks passed");
