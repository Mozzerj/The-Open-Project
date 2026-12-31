// Optional fast check for mission authors. Run with node tests/fw_approach.mjs.
// Exercise the actual public pilot with isolated instrument readings. The full
// flight and measured wheel forces belong to fw_taxi.cpp.
import {strict as assert} from "node:assert";
import {readFile} from "node:fs/promises";

// The game manifest isn't a Node package. Load the two standalone modules
// without asking authors to change their files or install a build tool.
async function source(name) {
    const file=new URL("../assets/Packages/flighttest/missions/brakes/"+name+".js",import.meta.url);
    return import("data:text/javascript;base64,"+(await readFile(file)).toString("base64"));
}
const {field:p}=await source("route");
const {startApproach}=await source("approach");

function run() {
    let terminal, main={leg:.5,contact:false}, command, clock=0;
    const finish=reason=>{ terminal=reason; };
    globalThis.mission={
        mapHeight:()=>0, vehicleMotion:()=>main, objective:()=>{},
        flightControls:(actor,power,steer,pitch,roll,rudder,gearUp)=>{
            assert.equal(gearUp,false);
            command=power;
        }
    };
    const fly=startApproach(p,1,0,0,2,finish,()=>{},()=>finish("rotate"));
    function step(s,t=.01,reading={},travel=.46) {
        assert(!terminal);
        const v={x:p.cx+s*p.ux,z:p.cz+s*p.uz,y:3,forwardX:-p.ux,forwardZ:-p.uz,
            airspeed:p.speed,speed:p.speed,climb:-1,bank:0,yawRate:0,pitchRate:0,
            pitch:0,rollRate:0,crewed:true,contacts:0,contact:false,gear:0,
            halfLength:7.5,halfWidth:5,...reading};
        if(v.contacts) main={leg:travel,contact:true};
        clock+=t;
        fly(v,clock);
        return terminal;
    }
    step(p.halfLength);
    return {step,power:()=>command};
}
const mains={contacts:2};
const touch=p.aim;
assert.match(run().step(touch,.01,{contacts:1,contact:true}),/Invalid touchdown/);
const bounce=run();
bounce.step(touch,.01,mains);
assert.match(bounce.step(touch-1),/Bounce/);
const graze=run();
graze.step(touch,.01,mains,.5);
assert.match(graze.step(touch-50,p.settleSeconds+.01,mains,.5),/unloaded/);
const missed=run();
missed.step(p.lastTouch-1);
assert.equal(missed.power(),1);
assert.match(missed.step(0,p.abortSeconds+.01,{climb:20}),/go-around/);
const ground=run();
ground.step(touch,.01,mains);
ground.step(touch-10,p.minSeconds+.01,mains);
assert.equal(ground.power(),0);
ground.step(touch-p.minRoll-1,1,mains);
assert.equal(ground.power(),1);
assert.equal(ground.step(touch-p.minRoll-60,.6,{...mains,airspeed:p.powerSpeed}),"rotate");
console.log("Nose-first, bounce, uncompressed contact, missed zone and roll gates passed");
