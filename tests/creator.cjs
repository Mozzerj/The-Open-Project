// Content developers run this to check exports without installing browser automation.
// Node executes the shipped editor logic against lightweight form controls and the stock presets.
// Optional Node check. Exercise the actual offline editor logic without a browser.
const fs=require("node:fs"),vm=require("node:vm"),assert=require("node:assert/strict"),path=require("node:path");
const html=fs.readFileSync("tools/Creator.html","utf8");
const source=html.split("<script>").find(section=>section.includes("/*PRESETS*/")).split("</script>")[0];
const manifest=JSON.parse(fs.readFileSync("assets/package.json"));
const elements=new Map();
class Element {
    value="";options=[];checked=false;
    append() {}
    add(o){this.options.push(o)}
    replaceChildren(){this.options=[]}
    getContext(){return {clearRect(){},fillRect(){},strokeRect(){},fillText(){}}}
}
function getElementById(id){
    if(!elements.has(id)) elements.set(id,new Element());
    return elements.get(id);
}
getElementById("author").value="north";
getElementById("throttle").value="50";
const context=vm.createContext({
    TextDecoder,atob,
    document:{getElementById,createElement:()=>new Element()},
    Option:class{constructor(text,value){this.value=value}}
});
const run=code=>vm.runInContext(code,context);
run(html.split('<script id="packageFiles">')[1].split("</script>")[0]);
const packages=Object.fromEntries(fs.readdirSync("assets/Packages").map(id=>[id,
    JSON.parse(fs.readFileSync("assets/Packages/"+id+"/package.json"))]));
run(source.replace("/*DEPENDENCIES*/{}",()=>JSON.stringify(packages)).replace("/*PRESETS*/{}",()=>JSON.stringify(manifest)));
const contracts=fs.readFileSync("src/engine/public/providers.hpp","utf8");
const expected=Array.from(contracts.matchAll(/^    \{"([a-z_]+)","[^"]+","([a-z_]*)",/gm),m=>[m[1],m[2]]);
assert.deepEqual(JSON.parse(run("JSON.stringify(providerKinds)")),Object.fromEntries(expected));
const keys=getElementById("preset").options.map(o=>o.value);
assert(keys.length>30);
function choose(key) {
    getElementById("preset").value=key;
    getElementById("author").value="test_"+key;
    run("blank()");
}
function read() {
    return JSON.parse(getElementById("preview").textContent);
}
function output(p){
    if(process.argv[2]) fs.writeFileSync(path.join(process.argv[2],p.id+".json"),JSON.stringify(p),{flag:"wx"});
}
for(const key of keys){
    choose(key);
    const p=read();
    assert.equal(p.definitions.asset.preset,"core."+key);
    output(p);
}
choose("grid");
assert.equal(run("edit.mode_name"),"");
assert(!("mode_name" in read().definitions.asset));
run('edit.mode_name="Patrol";edit.mode_description="Hold the range";update()');
const patrol=read();
assert.equal(patrol.definitions.asset.mode_name,"Patrol");
run("reopen("+JSON.stringify(patrol)+")");
assert.equal(read().definitions.asset.mode_description,"Hold the range");
run('edit["provider.medical"]="field.care";edit["provider.towing"]="disabled";edit["provider.deformation"]="physical";update()');
run('edit["simulation.snow"]="field.partition";update()');
assert.equal(read().definitions.asset["simulation.snow"],"field.partition");
run('edit["simulation.snow"]="";update()');
const custom=read();
assert.deepEqual(custom.requires,{core:"1",field:"*"});
assert.equal(custom.definitions.asset["provider.towing"],"disabled");
run("reopen("+JSON.stringify(custom)+")");
assert.deepEqual(read(),custom);
run('edit["provider.loadout"]="disabled";update()');
assert.equal(read().definitions.asset["provider.loadout"],"disabled");
run('edit["provider.medical"]="disabled";update()');
assert.equal(getElementById("preview").textContent,"");
choose("grid_world");
assert.equal(run("edit.map_name"),"");
run('edit.map_name="Quarry";update()');
assert.equal(read().definitions.asset.map_name,"Quarry");
choose("island_world");
assert(!("water_motion" in read().definitions.asset));
run('edit.water_motion="weather";edit.wave_scale=.72;edit.wave_height_m=.03;edit.ripple_rate=0;update()');
const lake=read();
assert.equal(lake.definitions.asset.wave_scale,.72);
assert.equal(lake.definitions.asset.wave_height_m,.03);
assert.equal(lake.definitions.asset.ripple_rate,0);
run("reopen("+JSON.stringify(lake)+")");
assert.deepEqual(read(),lake);
run('edit.wave_height_m=1;update()');
assert.equal(getElementById("preview").textContent,"");
choose("island");
assert.equal(run("edit.water_motion"),"");
assert(!("water_motion" in read().definitions.asset));
run('edit.water_motion="glass";update()');
assert.equal(read().definitions.asset.water_motion,"glass");
run('edit.water_motion="typo";update()');
assert.equal(getElementById("preview").textContent,"");
console.log("PASS shared water settings, mission selection, validation and round trip");
choose("spruce");
assert.equal(run("edit.broadleaf_calendar"),"");
assert(!("broadleaf_calendar" in read().definitions.asset));
assert(!("broadleaf" in read().definitions.asset));
run('edit.broadleaf_calendar="summer bare";update()');
assert.equal(getElementById("preview").textContent,"");
run('edit.broadleaf_calendar="summer summer autumn autumn bare bare bare bare bare summer summer summer";update()');
const woods=read();
assert.equal(woods.definitions.map.forest,"test_spruce.asset");
assert.equal(woods.definitions.asset.broadleaf_calendar.split(" ")[2],"autumn");
run("reopen("+JSON.stringify(woods)+")");
assert.deepEqual(read(),woods);
run('edit.broadleaf="bare";update()');
assert.equal(read().definitions.asset.broadleaf,"bare");
choose("layered_weather");
run('edit.base_m=555;update()');
const weather=read().definitions;
assert.equal(weather.asset.base_m,555);
assert.equal(weather.weather.preset,packages.scenarios.definitions.grid.environment);
assert.equal(weather.weather.volumetrics,"test_layered_weather.asset");
assert.equal(weather.play.environment,"test_layered_weather.weather");
for(const role of ["screen","dust","soot","flames","combustion","heat","spread","sensors"]){
    choose(role);
    const p=read().definitions;
    assert.equal(p.effects[role],"test_"+role+".asset");
    assert.equal(p.play["air.preview"],"test_"+role+".source");
}
choose("impact_snow");
run('edit.cloud_m=.51;update()');
assert.equal(read().definitions.asset.cloud_m,.51);
assert.equal(read().definitions.effects["material.snow"],"test_impact_snow.asset");
assert.equal(read().definitions.play.effects,"test_impact_snow.effects");
choose("h45");
run('edit["interior.display.3"]="fuel .742 .17 2.19 .134 .134 metric 0 610 primary tank 100";update()');
assert.match(read().definitions.asset["interior.display.3"],/^fuel /);
assert.equal(read().definitions.play.campaign_slots,false);
choose("helicopter");
run('$("author").value="tail_demo";$("kind").value="rotor";$("partName").value="tail";add()');
assert.match(run("inspect()"),/tail   218.8/);
run('edit["part.gearbox.ratio"]=10;update()');
assert.match(run("inspect()"),/tail   350.0/);
run(`$("kind").value="box";$("partName").value="nose";add();
bounds=readBounds({asset:{version:"2.0"},nodes:[{name:"front",mesh:0}],
meshes:[{primitives:[{attributes:{POSITION:0}}]}],accessors:[{min:[-2,0,1],max:[2,1,3]}]});
$("mesh").selectedIndex=0;$("fit").onclick()`);
const p=read();
assert.equal(p.definitions.asset["part.nose.hx"],2);
assert.equal(p.definitions.asset["part.nose.z"],2);
output(p);
run('edit["part.gearbox.input"]="tank";update()');
assert.equal(getElementById("preview").textContent,"");
const independent={...manifest,definitions:{...manifest.definitions}};
for(const id of Object.keys(manifest.members))Object.assign(independent.definitions,packages[id].definitions);
delete independent.members;
const alternate=JSON.parse(JSON.stringify(independent).replaceAll('"core','"expedition'));
alternate.version="2";
run("loadPresets("+JSON.stringify(alternate)+")");
choose("helmet");
assert.equal(read().definitions.asset.preset,"expedition.helmet");
assert.equal(read().definitions.play.preset,"expedition.grid");
assert.deepEqual(read().requires,{expedition:"2"});
choose("six_wheel");
run('active="wheel5";$("remove").onclick();active="wheel4";$("remove").onclick();update()');
assert.equal(read().definitions.asset["remove.wheel4"],true);
assert.equal(read().definitions.asset["remove.wheel5"],true);

// The distributed source has interleaved vertices and a translated node.
const cube=JSON.parse(fs.readFileSync("assets/maps/sandbox/scale.gltf"));
const bytes=Buffer.from(cube.buffers[0].uri.split(",")[1],"base64");
context.cube=cube;
context.buffer=bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.length);
const part=run("inspectModel(cube,[buffer])[0]");
assert.equal(part.box.y,.5);
assert.equal(part.box.hx,.5);
assert.equal(part.faces.length,12);
assert.match(part.materials[0],/Ochre/);
assert.equal(run("inspectModel(cube,[buffer]).report.images.size"),0);
// A renamed mod material can tile a non-square image. Preview needs only its PNG header.
context.tiled=JSON.parse(JSON.stringify(cube));
context.tiled.materials[0].name="mod.wall";
context.tiled.materials[0].pbrMetallicRoughness.baseColorTexture={index:0};
context.tiled.images=[{uri:"tile.png"}];context.tiled.textures=[{source:0}];
context.png=Uint8Array.from(Buffer.from("89504e470d0a1a0a0000000d494844520000000300000005","hex")).buffer;
assert.equal(run("inspectModel(tiled,[buffer]).report.unknown"),1);
const tile=run('inspectModel(tiled,[buffer],new Map([["tile.png",png]])).report');
assert.equal(tile.base,60);assert.equal(tile.chain,72);
assert.equal(tile.rows[0].name,"mod.wall");
assert.equal(tile.rows[0].area,6);
assert.equal(tile.rows[0].sampler,"S/T repeat/repeat · min/mag trilinear/linear");
assert.equal(run("modelSrgb(.25)"),137);assert.equal(run("modelSrgb(.003)"),10);
context.tiled.textures[0].sampler=0;
assert.throws(()=>run("inspectModel(tiled,[buffer])"),/sampler index/);
context.tiled.samplers=[{wrapS:33071,wrapT:33648,minFilter:9986,magFilter:9728}];
assert.equal(run("inspectModel(tiled,[buffer]).report.rows[0].sampler"),"S/T clamp/mirror · min/mag nearest mip linear/nearest");
context.mixed=JSON.parse(JSON.stringify(context.tiled));
context.mixed.textures.push({source:0});
context.mixed.materials.push({name:"mod.trim",pbrMetallicRoughness:{baseColorTexture:{index:1}}});
context.mixed.meshes[0].primitives.push({...context.mixed.meshes[0].primitives[0],material:1});
const mixed=run('inspectModel(mixed,[buffer],new Map([["tile.png",png]])).report');
assert.equal(mixed.rows.length,2);assert.notEqual(mixed.rows[0].sampler,mixed.rows[1].sampler);
assert.equal(mixed.images.size,1);assert.equal(mixed.chain,72);
context.tile=tile;
delete context.tiled.meshes[0].primitives[0].attributes.TEXCOORD_0;
assert.match(run("materialReport(inspectModel(tiled,[buffer],new Map(),tile).report)"),/Missing TEXCOORD_0/);
// Compare GR01 source measurements against the public report and the image-less manual level.
function inspectNorth(name,base){
    const bytes=fs.readFileSync("assets/characters/"+name+".glb"),end=20+bytes.readUInt32LE(12);
    context.subject=JSON.parse(bytes.subarray(20,end));
    context.subjectBin=bytes.buffer.slice(bytes.byteOffset+end+8,bytes.byteOffset+bytes.length);
    context.subjectBase=base;
    return run("inspectModel(subject,[subjectBin],new Map(),subjectBase).report");
}
const north=inspectNorth("north");
assert.equal(north.rows.length,27);assert.equal(north.images.size,7);
assert.equal(north.base,8740864);assert.equal(north.chain,11653340);
context.north=north;
const coverage=run("materialReport(north)");
assert.match(coverage,/boots .*208\/736 collapsed \(51.45%/);
assert.match(coverage,/carrier .*772\/2132 collapsed \(23.20%/);
assert.match(coverage,/helmet .*414\/1456 collapsed \(16.48%/);
assert.match(coverage,/jacket · 288 texels\/m · 0\/2712/);
assert.match(coverage,/eero · 1071 texels\/m · 0\/4206/);
const far=inspectNorth("north_far",north);
assert.equal(far.rows.length,27);assert.equal(far.chain,north.chain);
assert.ok(far.rows.every(row=>!row.missing));
console.log("PASS model coverage, density, base and mip estimates, named LOD materials");
choose("helmet");
run('$("model").value="helmet.glb";update()');
assert.equal(read().definitions.art.source,"helmet.glb");
assert.equal(read().definitions.art.kind,"model");
const sandbox=run("sandboxModel()");
assert.equal(sandbox.definitions.floor["prop.demo.model"],sandbox.id+".visual");
assert.equal(sandbox.definitions.visual.source,"helmet.glb");
console.log("PASS",keys.length,"presets, powertrain, glTF fit, orbit input and Sandbox export");
// Export a real skinned asset through the same controls as a local mod.
const glb=fs.readFileSync("assets/characters/woodland.glb"),end=20+glb.readUInt32LE(12);
context.rig=JSON.parse(glb.subarray(20,end));
context.bin=glb.buffer.slice(glb.byteOffset+end+8,glb.byteOffset+glb.length);
run('preview=inspectModel(rig,[bin]);rigControls(rig)');
assert(run("preview.bones.length")>40);
assert.equal(run("preview.report.chain"),1398100);
run('$("asPerson").checked=true;$("model").value="woodland.glb";$("bodyWidth").value="1";$("clipWeight").value=".8";$("clipSpeed").value="1";$("clipMask").value="head";$("restClip").value="rest";$("extraClip").value="observe"');
const avatar=run("sandboxModel()");
assert.equal(avatar.definitions.rig["bone.hips"],"pelvis");
assert.equal(avatar.definitions.subject["wear.carrier"],"vest");
assert.equal(avatar.definitions.play.character,avatar.definitions.floor["prop.sample.character"]);
assert.equal(avatar.definitions.motion.overlay,"observe");
run('$("bindings").value=JSON.stringify({"bone.head":"nonexistent"})');
assert.throws(()=>run("sandboxModel()"),/Missing bone.head/);
console.log("PASS playable character, roles, clothing and clip export");

// Exercise the same folder picker with all core presets and nested map packages.
// The exported package remains usable independently of the editable sources.
async function importFiles(input,files){
    const field=getElementById(input);
    field.files=Object.entries(files).map(([key,value])=>({
        name:path.basename(key),webkitRelativePath:"mod/"+key,text:async()=>JSON.stringify(value)
    }));
    await field.onchange();
    assert.notEqual(getElementById("status").className,"bad",getElementById("status").textContent);
}
(async()=>{
    const source=JSON.parse(JSON.stringify(context.tiled));
    source.meshes[0].primitives[0].attributes.TEXCOORD_0=2;
    source.images[0].uri="walls/tile.png";
    context.modelPicker={files:[Object.assign(new Blob([JSON.stringify(source)]),{name:"mod.gltf"}),
                          Object.assign(new Blob([context.png]),{name:"tile.png"})]};
    context.modelSheet=await run("readModelFiles(modelPicker)");
    assert.equal(run("inspectModel(modelSheet.doc,modelSheet.buffers,modelSheet.images).report.chain"),72);
    context.modelPicker.files.push(context.modelPicker.files[1]);
    await assert.rejects(run("readModelFiles(modelPicker)"),/Ambiguous sidecar/);
    const files=Object.fromEntries(fs.readdirSync("assets",{recursive:true})
        .filter(f=>["source.json","definition.json"].includes(path.basename(f)))
        .map(f=>[f.split(path.sep).join("/"),JSON.parse(fs.readFileSync(path.join("assets",f)))]));
    await importFiles("presetFolder",{...files,"package.json":alternate});
    assert.deepEqual(JSON.parse(run("JSON.stringify(sourcePackage)")),manifest);
    choose("helmet");
    const saved=read(),{definitions,...header}=saved;
    choose("rifle");
    await importFiles("reopen",{"package.json":saved});
    assert.deepEqual(read(),saved);
    choose("rifle");
    const split={"source.json":header};
    for(const [id,fields] of Object.entries(definitions))
        split["examples/renamed_"+id+"/definition.json"]={id,...fields};
    await importFiles("reopenFolder",split);
    assert.deepEqual(read(),saved);
    console.log("PASS split preset library and independent flat and split mod imports");
})().catch(error=>{console.error(error);process.exitCode=1});
