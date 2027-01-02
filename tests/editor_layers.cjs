// Exercise the World panel's real event handlers and project serialisation in
// Node. All input files stay in memory, including simulated mod extensions.
const assert=require("node:assert/strict"),fs=require("node:fs"),vm=require("node:vm"),path=require("node:path");
const html=fs.readFileSync(process.argv[2]||"tools/Creator.html","utf8");
const script=html.split('<script id="packageFiles">')[1].split("</script>")[0]+
 html.split("<script>")[1].split("</script>")[0];
class Element {
 classList={toggle(){}};
 constructor(){this.value="";this.children=[];this.dataset={};this.width=this.clientWidth=1100}
 get length(){return this.children.length}
 get childElementCount(){return this.children.length}
 get options(){return this.children}
 get selectedOptions(){return this.children.filter(o=>o.selected)}
 get valueAsNumber(){return parseFloat(this.value)}
 add(o){this.append(o);o.remove=()=>this.children.splice(this.children.indexOf(o),1)}
 append(...items){this.children.push(...items)}
 replaceChildren(...items){this.children=items}
 querySelectorAll(selector){return this.children.flatMap(c=>c.tag===selector?[c]:c.querySelectorAll?.(selector)||[])}
 checkValidity(){return true}
 getContext(){return new Proxy({},{get:(_,k)=>k==="createImageData"?
  (w,h)=>({data:new Uint8ClampedArray(w*h*4)}):()=>{}})}
 setPointerCapture(){}
 getBoundingClientRect(){return {width:1100,height:1100,left:0,top:0}}
 click(){this.onclick?.()}
}
const elements=new Map();
function el(id){
 assert(html.includes('id="'+id+'"'),"Missing "+id);
 if(!elements.has(id))elements.set(id,new Element());
 return elements.get(id);
}
const env={document:{getElementById:el,createElement:tag=>Object.assign(new Element(),{tag})},structuredClone,
 Option:class extends Element {constructor(text,value){super();this.text=text;this.value=value}},Blob,setTimeout(){},clearTimeout(){}};
vm.runInNewContext(script.replace(/\}\)\(\);\s*$/, `
 globalThis.snapshot=()=>JSON.stringify(projectFiles());globalThis.validate=checkLayers;
 globalThis.driveLines=()=>{
  const paths=[];
  drawTown((points,colour)=>{if(colour==="#f1d1a8")paths.push(points)});
  return JSON.stringify(paths);
 };
 globalThis.townProfile=report=>{
  if(!report){survey=project=undefined;dirty=false;return}
  survey={settlements:new Map([[report.id,report]])};
  project={status:"current",files:projectFiles()};savedInputs=state();
 };
 globalThis.fitted=data=>{
  survey={fitted:indexFits(data)};project={status:"current"};savedInputs=state();
  el("fittedVisible").checked=true;draw();
  const text=el("profileInfo").textContent;
  project.status="stale";draw();const hidden=el("bedSection").hidden;
  project.status="current";savedInputs.routes={};draw();
  const unsaved=el("bedSection").hidden;
  project=survey=undefined;
  return {text,hidden,unsaved};
 };
})();`),env);
const save=()=>JSON.parse(env.snapshot());
function map(name){
 const root=path.join("assets","maps",name);
 return Object.fromEntries(fs.readdirSync(root,{recursive:true}).filter(f=>f.endsWith(".json"))
  .map(f=>[f.split(path.sep).join("/"),JSON.parse(fs.readFileSync(path.join(root,f)))]));
}
const open=files=>el("surveyFolder").onchange({target:{files:Object.keys(files).map(name=>({
 name:path.basename(name),webkitRelativePath:"mod/"+name,text:async()=>JSON.stringify(files[name])
}))}});
const click=id=>el(id).onclick();
function select(...ids){
 const list=el("mapList");
 list.value=ids[0]||"";
 for(const o of list.options)o.selected=ids.includes(o.value);
 list.onchange();
}
const mode=name=>{el("mapMode").value=name;el("mapMode").onchange()};
const canvas=el("mapCanvas");
function point(x,y,ctrlKey=false){
 canvas.onpointerdown({isPrimary:true,clientX:x,clientY:y,ctrlKey});
 canvas.onpointerup();
}
const input=(box,key)=>el(box).querySelectorAll("input").find(i=>i.dataset.key===key);
function value(id,v){const field=el(id);field.value=v;field.onchange({target:field})}
function check(id,on){const field=el(id);field.checked=on;field.onchange({target:field})}
(async()=>{
 // Linked Creator sends a flat manifest alongside the editable survey world.
 const world="worlds/world/definition.json",lake=map("citadel");
 const linked=Object.fromEntries(Object.entries(lake).filter(([k])=>k===world||(!k.includes("/")&&k!=="source.json")));
 await open(linked);
 assert.equal(el("waterMotion").value,"weather");
 input("waterInputs","wave_height_m").value=0;
 el("waterMotion").value="breeze";click("applyWater");
 assert.deepEqual(save()[world],{...lake[world],water_motion:"breeze",wave_height_m:0});
 value("mapProcess","habitats.json");
 assert.equal(input("processFields","directional_fetch").checked,true);
 input("processFields","directional_fetch").checked=false;click("processApply");
 assert.equal(save()["habitats.json"].environment.directional_fetch,false);
 assert.equal(save()["habitats.json"].environment.lake_fetch,true);
 click("mapUndo");click("mapUndo");
 assert.deepEqual(save()[world],lake[world]);
 assert.deepEqual(save()["habitats.json"],lake["habitats.json"]);
 console.log("PASS linked water records, directional exposure and independent undo");
 const source=map("skarv");
 source["creator.json"]={bookmarks:[{name:"Crag",km:[1.32,3]}],extension:{sea:2}};
 source["layers.json"].features[0].custom="untouched";
 await open(source);
 assert.match(el("mapSource").textContent,/^skarv /,el("mapNotice").textContent);
 const original=save();
 select("f0");el("mapName").value="Renamed";click("mapApply");
 const saved=save();
 assert.equal(saved["layers.json"].features[0].id,"Renamed",el("mapNotice").textContent);
 assert.equal(saved["layers.json"].features[0].custom,"untouched");
 assert.deepEqual(saved["creator.json"].extension,{sea:2});
 assert.deepEqual(saved["creator.json"].bookmarks,source["creator.json"].bookmarks);
 for(const key of Object.keys(saved))if(!["layers.json","creator.json"].includes(key))assert.deepEqual(saved[key],source[key]);
 await open({...source,...saved});
 assert.deepEqual(save(),saved);
 console.log("PASS Creator project save/load and mod extensions");
 const metadata=()=>save()["creator.json"].entries;
 assert.equal(metadata().f[0].id,original["creator.json"].entries.f[0].id);
 select("f0","r0");el("mapGroup").value="Group one";click("mapAssign");click("mapHide");click("mapLock");
 for(const key of ["f","r"]){
  assert.equal(metadata()[key][0].group,"Group one");assert(metadata()[key][0].hidden&&metadata()[key][0].locked);
 }
 assert.deepEqual(save()["layers.json"],saved["layers.json"]);
 assert.deepEqual(save()["design.json"],saved["design.json"]);
 click("mapHide");
 assert(el("mapApply").disabled&&el("mapRemove").disabled&&el("mapCopy").disabled);
 const locked=save();
 click("mapRemove");click("mapCopy");click("mapApply");assert.deepEqual(save(),locked);
 click("mapLock");click("mapCopy");
 const duplicate=save();
 assert.notEqual(metadata().f[0].id,metadata().f.at(-1).id);
 assert.notEqual(metadata().r[0].id,metadata().r.at(-1).id);
 assert.equal(metadata().r.length,original["creator.json"].entries.r.length+1);
 assert.equal(metadata().f.length,original["creator.json"].entries.f.length+1);
 select("f0","r0");click("mapRemove");
 assert.equal(metadata().f[0].id,original["creator.json"].entries.f[1].id);
 const removed=save();
 click("mapUndo");assert.deepEqual(save(),duplicate);
 click("mapRedo");assert.deepEqual(save(),removed);
 await open({...source,...removed});assert.deepEqual(save(),removed);
 const invalid=structuredClone(removed);invalid["creator.json"].entries.f[0].id=metadata().f[1].id;
 await open({...source,...invalid});assert.match(el("mapNotice").textContent,/duplicate layer ID/);
 assert.deepEqual(save(),removed);
 console.log("PASS stable IDs, group metadata, visibility, lock, multi-file actions and undo/redo");
 const island=map("bothnia");
 const broken=structuredClone(island);
 broken["layers.json"].features[8].preset="no_such_road";
 await open(broken);
 assert.throws(()=>env.validate(),/local 1.*Unknown road preset/);
 assert.equal(el("mapList").value,"f8");
 assert.equal(el("mapList").options.find(o=>o.value==="f8").className,"issue");
 console.log("PASS validation identifies and selects the invalid source layer");
 await open(island);
 assert.match(el("pinInfo").textContent,/X 0 m · Z 0 m/);
 for(const [place,pair] of [["Site",/-8234 m · Z 776 m/],["Airfield",/-6784 m · Z 606 m/]]){
  el("mapJump").value=el("mapJump").options.find(o=>o.text===place+" · Kuusela").value;
  click("mapGo");assert.match(el("pinInfo").textContent,pair);
 }
 click("mapFit");mode("pin");point(550,550);
 assert.match(el("pinInfo").textContent,/X 0 m · Z 10240 m/);
 el("pinName").value="Map centre";click("pinSave");
 assert.deepEqual(save()["creator.json"].bookmarks.at(-1),{name:"Map centre",km:[16.384,16.384]});
 click("mapUndo");assert(!save()["creator.json"].bookmarks?.some(v=>v.name==="Map centre"));
 click("mapRedo");assert.equal(save()["creator.json"].bookmarks.at(-1).name,"Map centre");
 el("mapOverlay").checked=true;mode("pick");
 const at=i=>island["layers.json"].features[i].points[0].map(v=>v*1100/32.768);
 point(...at(0));assert.equal(el("mapList").value,"f0");
 point(...at(1),true);assert.equal(el("mapSelection").textContent,"2 selected");
 console.log("PASS picks, Kuusela site and airfield, map focus transforms and bookmarks");
 const feature=id=>save()["layers.json"].features.find(f=>f.id===id);
 const key=id=>"f"+island["layers.json"].features.findIndex(f=>f.id===id);
 mode("edit");select(key("local 1"));
 const report=env.fitted({routes:[{id:"local 1",points:[[8.15,6.92,30,30],[9.38,7.13,60,61]],
  length_m:1247.8,peak_grade:.06,cut_m3:7.4,fill_m3:123.7,max_cut_m:.45,max_fill_m:1,warnings:["Near grade limit"]}]});
 assert.match(report.text,/Peak grade 6.00%.*124 m³.*Near grade limit/);
 assert(report.hidden&&report.unsaved,"stale or changed inputs must hide the compiled profile");
 value("routeList","local");input("presetInputs","width_m").value=5;
 input("presetInputs","earthwork_cost").value=1.2;
 el("routeName").value="access";click("routeCopy");
 assert.equal(save()["routes.json"].access.width_m,5);
 assert.equal(save()["routes.json"].access.earthwork_cost,1.2);
 assert.equal(save()["routes.json"].local.width_m,6);
 click("mapUndo");assert(!save()["routes.json"].access);click("mapRedo");
 const beforeMove=save();
 el("roadSnap").checked=true;
 canvas.onpointerdown({isPrimary:true,clientX:8.15*1100/32.768,clientY:6.92*1100/32.768});
 canvas.onpointermove({isPrimary:true,clientX:8.16*1100/32.768,clientY:6.92*1100/32.768});
 canvas.onpointerup();click("mapApply");
 assert.equal(feature("tracks 2").points[0][0],8.16,"moving a junction must not snap back");
 click("mapUndo");
 value("ridgeEast",8.17);el("roadRadius").value=14;
 input("routeInputs","max_cut_m").value=3.5;
 input("routeInputs","turn_cost").value=11;click("mapApply");
 assert.match(el("mapNotice").textContent,/turn_cost/);assert.deepEqual(save(),beforeMove);
 input("routeInputs","turn_cost").value=2;
 el("ridgeNode").onchange({target:{selectedIndex:1}});check("roadPin",true);
 click("mapApply");
 assert.deepEqual(feature("local 1").pins,[1],el("mapNotice").textContent);
 assert.equal(feature("local 1").junction_radius_m,14);
 assert.equal(feature("local 1").parameters.turn_cost,2);
 assert.equal(feature("local 1").parameters.max_cut_m,3.5);
 for(const id of ["local 1","tracks 2","paths 3"])assert.deepEqual(feature(id).points[0],[8.17,6.92]);
 click("mapUndo");assert.deepEqual(save(),beforeMove);click("mapRedo");
 select(key("tracks 2"));click("mapLock");select(key("local 1"));
 const protectedState=save();
 value("ridgeEast",8.18);click("mapApply");
 assert.match(el("mapNotice").textContent,/tracks 2.*locked/);assert.deepEqual(save(),protectedState);
 check("roadDetach",true);click("mapApply");assert.deepEqual(feature("local 1").points[0],[8.18,6.92]);
 assert.deepEqual(feature("tracks 2").points[0],[8.17,6.92]);
 click("mapClear");el("mapKind").value="road";el("mapKind").onchange();
 value("mapStyle","access");el("mapName").value="Test connector";el("roadSnap").checked=true;
 point(8.78*1100/32.768,7.025*1100/32.768);point(8.78*1100/32.768,7.45*1100/32.768);
 click("mapApply");
 assert.deepEqual(feature("local 1").pins,[2],el("mapNotice").textContent);
 assert.deepEqual(feature("local 1").points[1],feature("Test connector").points[0]);
 click("mapUndo");assert.deepEqual(feature("local 1").pins,[1]);assert(!feature("Test connector"));
 console.log("PASS preset copy, shared moves, pin reindexing, T-junction split, locks and detachment");
 mode("field");value("airSite","Kuusela");
 const beforeLayout=save();
 input("airInputs","grade").value=.04;click("airApply");
 assert.match(el("airNotice").textContent,/Grade/);assert.deepEqual(save(),beforeLayout);
 input("airInputs","grade").value=.01;
 input("airInputs","lights_m").value=50;click("airApply");
 const field=()=>save()["airfields.json"].fields.find(v=>v.airport==="Kuusela");
 assert.equal(field().runway.lights_m,50,el("airNotice").textContent);
 assert.equal(field().runway.grade,.01);assert.deepEqual(save()["design.json"],island["design.json"]);
 click("mapUndo");assert.deepEqual(save(),beforeLayout);click("mapRedo");
 click("airFocus");
 for(const [group,coords] of [["taxiways",[[9.5,6.75],[9.5,6.84]]],
  ["aprons",[[9.45,6.82],[9.55,6.82],[9.55,6.90],[9.45,6.90]]],
  ["parking",[[9.48,6.86]]],["buildings",[[9.5,6.95]]]]){
  value("airPart",group);el("airId").value="me02_"+group;
  for(const [x,z] of coords)point(550+(x-9.6)*1100/(.88*1.35),550+(z-6.75)*1100/(.88*1.35));
  click("airApply");
  const record=field()[group].find(i=>i.id==="me02_"+group);
  assert.deepEqual(record.points||[record.point],coords,el("airNotice").textContent);
 }
 const full=save();
 click("airRemove");assert(!field().buildings.some(b=>b.id==="me02_buildings"));
 click("mapUndo");assert.deepEqual(save(),full);
 await open({...island,...full});assert.deepEqual(save(),full);
 console.log("PASS fitted road diagnostics and airfield runway, taxiway, apron, parking and building round trips");
 const blank={...island};
 delete blank["settlements.json"];
 await open(blank);mode("town");
 const layout=()=>save()["settlements.json"];
 const setTown=(id,key,v)=>{el("townId").value=id;if(key)input("townInputs",key).value=v;click("townApply")};
 assert.equal(layout(),undefined);
 setTown("home","width_m",12);
 assert.equal(layout().buildings.home.width_m,12,el("townNotice").textContent);
 click("mapUndo");assert.equal(layout(),undefined);click("mapRedo");
 click("townCopy");setTown("shed","width_m",6);
 assert.equal(layout().buildings.shed.width_m,6);assert.equal(layout().buildings.home.width_m,12);
 value("townType","properties");click("townAddBuilding");
 const houseParts=el("townBuildings");
 const editPart=(i,key,v)=>houseParts.children[i].querySelectorAll("input").find(n=>n.dataset.key===key).value=v;
 editPart(1,"id","store");
 houseParts.children[1].querySelectorAll("select")[0].value="shed";
 setTown("yard","width_m",56);assert.match(el("townNotice").textContent,/7 m/);
 editPart(1,"east",23);click("townApply");assert.match(el("townNotice").textContent,/4 m/);
 editPart(1,"east",16);click("townApply");
 assert.deepEqual(layout().properties.yard.buildings[1],{id:"store",preset:"shed",offset:[16,0],turn:0});
 assert(!("surface" in layout().properties.yard));
 const withYard=save();
 value("townType","buildings");value("townItem","shed");click("townDelete");
 assert.deepEqual(save(),withYard);assert.match(el("townNotice").textContent,/shed/);
 const importTown=data=>el("townImport").onchange({target:{files:[{text:async()=>JSON.stringify(data)}]}});
 await importTown({version:2});assert.deepEqual(save(),withYard);assert.match(el("townNotice").textContent,/version 1/);
 await importTown({...layout(),properties:{}});assert.deepEqual(layout().properties,{});
 click("mapUndo");assert.deepEqual(save(),withYard);
 await open({...blank,...withYard});assert.deepEqual(save(),withYard);
 console.log("PASS optional settlement presets, copies, nested offsets, spacing, dependencies, import and undo");
 await open(island);mode("town");
 value("townType","properties");value("townItem","garage");
 const connection=i=>houseParts.children[i].querySelectorAll("input").find(e=>e.dataset.key==="connect");
 assert.equal(connection(0).checked,true);assert.equal(connection(1).checked,false);
 connection(1).checked=true;click("townApply");
 assert.match(el("townNotice").textContent,/only one building/);
 assert.equal(layout().properties.garage.drive_to,"service");
 connection(0).checked=false;editPart(1,"id","storage");click("townApply");
 assert.equal(layout().properties.garage.drive_to,"storage");
 connection(1).checked=false;click("townApply");
 assert(!("drive_to" in layout().properties.garage));
 const noDrive=save(),badDrive=layout();
 badDrive.properties.garage.drive_to="absent";
 await importTown(badDrive);assert.match(el("townNotice").textContent,/drive_to/);
 assert.deepEqual(save(),noDrive);
 click("mapUndo");assert.equal(layout().properties.garage.drive_to,"storage");
 console.log("PASS destination selection, rename, invalid reference, clear and undo");
 await open(island);mode("town");
 const drive=[[8.186,6.926],[8.18,6.961],[8.176,6.973],[8.176,6.978]];
 env.townProfile({id:"kuusela",plots:[{id:"corner",preset:"garage",road:"local 1",point:[8.18,6.979],turn:0,
  drive,grade:.01225,buildings:[{id:"service",point:[8.176,6.984],width_m:18,depth_m:12,relief_m:.39}]}],skipped:[]});
 value("townType","review");value("townPlot","corner");
 assert.match(el("townDetail").textContent,/Drive to service.*1.2%/);
 assert.deepEqual(JSON.parse(env.driveLines()),[drive]);
 env.townProfile(null);
 console.log("PASS Creator review shows the selected entrance and all drive segments");
 await open(island);mode("town");
 const finishMenu=key=>el("townInputs").querySelectorAll("select").find(e=>e.dataset.key===key);
 value("townType","buildings");value("townItem","workshop");
 finishMenu("wall_finish").value="lime_render";finishMenu("trim_finish").value="pale_trim";
 finishMenu("roof_finish").value="slate";click("townApply");
 const applied=save();
 assert.equal(layout().buildings.workshop.wall_finish,"lime_render");
 assert.equal(layout().buildings.workshop.roof_finish,"slate");
 value("townType","finishes");value("townItem","lime_render");click("townDelete");
 assert.deepEqual(save(),applied);assert.match(el("townNotice").textContent,/workshop/);
 finishMenu("detail").value="";setTown("lime_render","repeat_m",1.75);
 assert.equal(layout().finishes.lime_render.repeat_m,1.75);
 assert(!("detail" in layout().finishes.lime_render));
 click("mapUndo");assert.deepEqual(save(),applied);
 await open({...blank,...withYard});
 console.log("PASS shared finish bindings, dependency guard, edit and undo");
 mode("town");value("townType","settlements");
 const townPoint=(x,z,edit="townAdd")=>{el("townEast").value=x;el("townSouth").value=z;click(edit)};
 townPoint(8,6.7);townPoint(8.45,6.7);
 setTown("hamlet","seed",3);assert.match(el("townNotice").textContent,/distinct/);
 townPoint(8.45,7.15);townPoint(8,7.1);townPoint(8,7.15,"townMove");
 click("townApply");
 const hamlet=()=>layout().settlements[0];
 assert.deepEqual(hamlet().points,[[8,6.7],[8.45,6.7],[8.45,7.15],[8,7.15]]);
 click("townFocus");
 value("townType","frontages");
 const menu=key=>el("townInputs").querySelectorAll("select").find(o=>o.dataset.key===key);
 menu("road").value="local 1";menu("road").onchange();
 setTown("south","spacing_m",5);assert.match(el("townNotice").textContent,/spacing/);
 click("townAppend");setTown("south","spacing_m",45);
 assert.deepEqual(hamlet().frontages,[{id:"south",road:"local 1",side:"right",choices:["yard","yard"],start_m:0,end_m:100,spacing_m:45}]);
 const withFront=save();click("mapUndo");assert(!hamlet().frontages);click("mapRedo");
 value("townType","properties");value("townItem","yard");click("townDelete");assert.deepEqual(save(),withFront);
 mode("edit");select(key("local 1"));click("mapRemove");assert.match(el("mapNotice").textContent,/hamlet/);
 el("mapName").value="Missing";click("mapApply");assert.match(el("mapNotice").textContent,/hamlet/);
 assert.deepEqual(save(),withFront);
 await open({...blank,...withFront});assert.deepEqual(save(),withFront);
 console.log("PASS settlement boundary, frontage choices, road and property dependency checks");
 const generated={id:"south_0",point:[8.186264,6.968599],turn:1,preset:"yard",road:"local 1",manual:false,
  buildings:[{id:"main",point:[8.186264,6.968599],width_m:8,depth_m:12,relief_m:.38}],
  drive:[[8.15,6.92],[8.186,6.96]],grade:.063};
 env.townProfile({id:"hamlet",plots:[generated],skipped:[{id:"south_1",reason:"Outside boundary"}]});
 mode("town");value("townType","review");
 assert.match(el("townCount").textContent,/1 placed.*1 skipped/);
 value("townPlot","south_1");assert.match(el("townDetail").textContent,/Outside boundary/);assert(el("townPin").disabled);
 value("townPlot","south_0");assert.match(el("townDetail").textContent,/6.3%.*8 × 12/);
 click("townOmit");assert.deepEqual(hamlet().omit,["south_0"]);assert(el("townPin").disabled);
 click("townRestore");assert.deepEqual(hamlet().omit,[]);
 click("mapUndo");click("mapUndo");assert.deepEqual(save(),withFront);
 click("townPin");assert.match(el("townCount").textContent,/rebuild/);
 assert.deepEqual(hamlet().lots,[{id:"south_0",preset:"yard",point:generated.point,road:"local 1",turn:1}]);
 assert.equal(el("townPlot").length,1,"unsaved edits must hide stale suggestions");
 click("townPin");assert.equal(el("townType").value,"lots");
 townPoint(8.21,6.999,"townMove");click("townApply");assert.deepEqual(hamlet().lots[0].point,[8.21,6.999]);
 menu("turn").value="3";click("townApply");assert.equal(hamlet().lots[0].turn,3);
 const pinned=save();click("townDelete");assert.deepEqual(hamlet().lots,[]);
 click("mapUndo");assert.deepEqual(save(),pinned);env.townProfile();
 await open({...blank,...pinned});assert.deepEqual(save(),pinned);
 console.log("PASS compiled plot inspection, rejected reason, omit/restore, pin, manual move and stale guard");
 const tiny={...source,"design.json":{half_extent:1024,step:1024,focus:[0,0],seed:1},"layers.json":{version:1,features:[]}};
 delete tiny["creator.json"];
 await open(tiny);
 const grid="\nhalf_extent 1024\nsector plain\nfocus 0 0\nheight_grid 3\n100 1124 2148\n100 1124 2148\n100 1124 2148\n";
 for(const format of ["World 2C","World 2","World 2B","World 2BB"]){
  const file=Object.assign(new Blob([format+grid,new Uint8Array([0,255,10,255])]),{name:source["package.json"].definitions.survey.path});
  await el("bedFile").onchange({target:{files:[file]}});
  assert.match(el("mapNotice").textContent,["World 2","World 2B"].includes(format)?/^Loaded /:/mismatch/,format);
 }
 el("mapCanvas").onpointermove({isPrimary:true,clientX:550,clientY:550});
 assert.match(el("mapCoord").textContent,/Bed 1124.00 m · Slope 45.0°/);
 mode("measure");point(0,0);point(550,0);
 assert.match(el("rulerInfo").textContent,/1024.00 m · Bearing 90.0° · Bed change 1024.00 m · Grade 100.0%/);
 console.log("PASS bounded World 2 and World 2B survey prefix, binary suffix and rejected versions");
})().catch(e=>{console.error(e);process.exitCode=1});
