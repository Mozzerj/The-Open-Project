// Exercise the World panel's real event handlers and project serialisation in
// Node. All input files stay in memory, including simulated mod extensions.
const assert=require("node:assert/strict"),fs=require("node:fs"),vm=require("node:vm"),path=require("node:path");
const html=fs.readFileSync(process.argv[2]||"tools/Creator.html","utf8");
const script=html.split('<script id="packageFiles">')[1].split("</script>")[0]+
 html.split("<script>")[1].split("</script>")[0];
class Element {
 constructor(){this.value="";this.children=[];this.dataset={};this.width=this.clientWidth=1100}
 get length(){return this.children.length}
 get options(){return this.children}
 get selectedOptions(){return this.children.filter(o=>o.selected)}
 get valueAsNumber(){return parseFloat(this.value)}
 add(o){this.append(o);o.remove=()=>this.children.splice(this.children.indexOf(o),1)}
 append(...items){this.children.push(...items)}
 replaceChildren(...items){this.children=items}
 querySelectorAll(selector){return this.children.flatMap(c=>c.tag===selector?[c]:c.querySelectorAll(selector))}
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
 Option:class {constructor(text,value){this.text=text;this.value=value}},Blob,setTimeout(){}};
vm.runInNewContext(script.replace(/\}\)\(\);\s*$/, `
 globalThis.snapshot=()=>JSON.stringify(projectFiles());globalThis.validate=checkLayers;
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
(async()=>{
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
