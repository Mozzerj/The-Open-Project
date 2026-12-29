// Exercise the actual offline Creator world controls in Node like creator.cjs.
// Pass an empty output folder to save the edited source for a compiler check.
const fs=require("node:fs"),vm=require("node:vm"),assert=require("node:assert/strict"),path=require("node:path");
const html=fs.readFileSync("tools/Creator.html","utf8");
const script=html.split("<script>")[1].split("</script>")[0];
class Element {
 value="";selectedOptions=[];children=[];dataset={};width=1100;clientWidth=1100;
 append(child){this.children.push(child)}
 replaceChildren(...items){this.children=items}
 get length(){return this.children.length}
 get options(){return this.children}
 get valueAsNumber(){return parseFloat(this.value)}
 add(o){this.append(o);o.remove=()=>this.children.splice(this.children.indexOf(o),1)}
 querySelectorAll(selector){
  return this.children.flatMap(c=>c.tag===selector?[c]:c.querySelectorAll(selector));
 }
 getContext(){return new Proxy({},{get:(_,method)=>method==="createImageData"
  ? (w,h)=>({data:new Uint8ClampedArray(w*h*4)}) : ()=>{}})}
 setPointerCapture(){}
 getBoundingClientRect(){return {width:1100,height:1100,left:0,top:0}}
 click(){}
}
const elements=new Map();
function el(id){
 assert(html.includes('id="'+id+'"'),"Missing "+id);
 if(!elements.has(id))elements.set(id,new Element());
 return elements.get(id);
}
const document={getElementById:el,createElement:tag=>Object.assign(new Element(),{tag})};
let output;
vm.runInNewContext(script,{
 document,structuredClone,Option:class {constructor(label,value){this.value=value}},
 Blob,URL:{createObjectURL:blob=>{output=blob}},setTimeout(){}
});
const folder="docs/authoring/skarv";
const source=Object.fromEntries(fs.readdirSync(folder).filter(f=>f.endsWith(".json")).map(f=>[f,JSON.parse(fs.readFileSync(path.join(folder,f)))]));
const design=source["design.json"],layers=source["layers.json"];
design.extension={owner:"mod"};layers.other=5;layers.features[0].custom=42;
const open=files=>el("surveyFolder").onchange({target:{files:Object.keys(files).map(name=>({
 name,webkitRelativePath:"mod/"+name,text:async()=>JSON.stringify(files[name])
}))}});
const click=id=>el(id).onclick();
const read=async id=>{click(id);return JSON.parse(await output.text())};
function select(value){el("mapList").value=value;el("mapList").onchange()}
(async()=>{
 await open(source);
 assert.equal(el("mapDesign").disabled,false,el("mapNotice").textContent);
 assert.deepEqual(await read("mapDesign"),design);
 assert.deepEqual(await read("mapWrite"),layers);
 select("f0");
 el("mapName").value="Overridden feature";el("mapEnabled").checked=false;
 click("mapApply");
 let f=(await read("mapWrite")).features[0];
 assert.equal(f.id,"Overridden feature",el("mapNotice").textContent);
 assert.equal(f.enabled,false);assert.equal(f.custom,42);
 click("mapCopy");assert.equal((await read("mapWrite")).features.length,layers.features.length+1);
 click("mapRemove");click("mapUndo");click("mapUndo");click("mapUndo");
 assert.deepEqual(await read("mapWrite"),layers);
 select("r0");
 const uplift=design.geology.ridges.lines[0].points[0][2];
 el("ridgeHeight").value=uplift+1;el("ridgeHeight").onchange({target:el("ridgeHeight")});
 click("ridgeInsert");click("mapApply");
 const edited=await read("mapDesign");
 assert.equal(edited.geology.ridges.lines[0].points[0][2],uplift+1);
 assert.equal(edited.geology.ridges.lines[0].points.length,design.geology.ridges.lines[0].points.length+1);
 click("mapUndo");assert.deepEqual(await read("mapDesign"),design);
 click("mapRedo");assert.deepEqual(await read("mapDesign"),edited);
 const fields=el("mapSettings").querySelectorAll("input");
 fields.find(i=>i.dataset.path==="networks.facets.detail").value=.32;
 fields.find(i=>i.dataset.path==="ridges.morphology.coherence").value=.48;
 click("mapConfigApply");
 edited.geology.networks.facets.detail=.32;
 edited.geology.ridges.morphology.coherence=.48;
 assert.deepEqual(await read("mapDesign"),edited,el("mapNotice").textContent);
 fields.find(i=>i.dataset.path==="networks.facets.detail").value=4;
 click("mapConfigApply");assert.match(el("mapNotice").textContent,/fracture/);
 await open({"design.json":{}});
 assert.deepEqual(await read("mapDesign"),edited);
 click("mapClear");el("mapKind").value="ridge";el("mapKind").onchange();
 const canvas=el("mapCanvas");
 for(const x of [110,220]){
  canvas.onpointerdown({isPrimary:true,clientX:x,clientY:330});canvas.onpointerup();
 }
 click("mapApply");
 const withRidge=await read("mapDesign");
 assert.equal(withRidge.geology.ridges.lines.length,design.geology.ridges.lines.length+1);
 click("mapUndo");assert.deepEqual(await read("mapDesign"),edited);
 if(process.argv[2]){
  source["design.json"]=edited;
  for(const [name,data] of Object.entries(source))fs.writeFileSync(path.join(process.argv[2],name),JSON.stringify(data),{flag:"wx"});
 }
 const tiny={...source,"layers.json":{version:1,features:[{id:"Profile",kind:"road",preset:"tracks",
  points:[[.256,0],[.256,0],[.256,1],[1.792,1],[1.792,1]]}]},"design.json":{half_extent:1024,step:1024,focus:[0,0],seed:1}};
 await open(tiny);
 const grid="World 2\nhalf_extent 1024\nsector plain\nfocus 0 0\nheight_grid 3\n";
 const loadBed=async (name,text)=>el("bedFile").onchange({target:{files:[Object.assign(new Blob([text]),{name})]}});
 const name=source["package.json"].definitions.survey.path;
 await loadBed(name,grid+"100 1124 2148\n100 1124 2148\n100 1124 2148\nunused\n");
 assert.equal(el("mapView").textContent,"Survey bed",el("mapNotice").textContent);
 select("f0");
 assert.equal(el("bedSection").hidden,false);
 assert.equal(el("profileInfo").textContent,"Bed along guide · 2536 m long · 356.0 to 1892.0 m elevation");
 for(const text of [grid,grid.replace("focus 0 0","focus 0 256"),grid.replace("grid 3","grid 5"),grid+"1 2 NaN\n"]){
  await loadBed(name,text);
  assert.match(el("mapNotice").textContent,/Incomplete|mismatch|Invalid/);
  canvas.onpointermove({isPrimary:true,clientX:550,clientY:550});
  assert.match(el("mapCoord").textContent,/Bed 1124.00 m · Slope 45.0°/);
 }
 await loadBed("other.map",grid);assert.match(el("mapNotice").textContent,/Select/);
 el("bedVisible").checked=false;el("bedVisible").onchange();
 assert.equal(el("mapView").textContent,"Guide view");
 assert.equal(el("bedSection").hidden,true);
 console.log("PASS survey import, slope, mismatches and retained preview");
 console.log("PASS layer edits, ridge geometry, history, settings, mod round trips and failed import");
})().catch(e=>{console.error(e);process.exitCode=1});
