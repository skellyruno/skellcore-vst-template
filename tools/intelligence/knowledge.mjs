function check(ok,msg){if(!ok)throw Error(msg);}

function stringField(s,n=256){return typeof s==="string"&&s.trim().length>0&&s.length<=n&&!/[\u0000-\u001f]/.test(s);}

function canonicalName(s){return s.normalize("NFKC").toLowerCase().replace(/[^a-z0-9]+/g," ").trim();}

function importVibeInventory(rows){
 check(Array.isArray(rows)&&rows.length<=20000,"invalid Vibe inventory");
 const items=[],seen=new Set();let rejected=0,duplicates=0;
 for(const row of rows){
  if(!row||!stringField(row.name)||!stringField(row.path,4096)||!["vst2","vst3","vst2_mac","au"].includes(row.format)){rejected++;continue;}
  const suffix={vst2:".dll",vst3:".vst3",vst2_mac:".vst",au:".component"}[row.format];
  const path=row.path.replace(/\\/g,"/").replace(/\/+$/,"");
  if(!path.toLowerCase().endsWith(suffix)){rejected++;continue;}
  const key=(/^[a-z]:\//i.test(path)||path.startsWith("//"))?path.toLowerCase():path;
  if(seen.has(key)){duplicates++;continue;}
  seen.add(key);
  items.push({name:row.name,format:row.format,reportedManufacturer:stringField(row.manufacturer)?row.manufacturer:null,reportedVersion:stringField(row.version)?row.version:null,path:row.path,source:"vibe-inventory",status:"discovery-only",available:false,verified:false,capabilities:[],parameters:[]});
 }
 return {schema:"skell.discovery.v1",items,rejected,duplicates};
}

function moduleInfoClasses(data){
 check(data&&typeof data==="object"&&Array.isArray(data.Classes)&&data.Classes.length<=1024,"invalid VST3 moduleinfo");
 const items=[],seen=new Set();
 for(const c of data.Classes){
  if(!c||c.Category!=="Audio Module Class"||!stringField(c.Name)||typeof c.CID!=="string"||!/^[0-9a-f]{32}$/i.test(c.CID))continue;
  const id=c.CID.toUpperCase();
  if(seen.has(id))throw Error("duplicate module class ID");
  seen.add(id);
  const cats=Array.isArray(c.SubCategories)?c.SubCategories.filter(x=>stringField(x,128)):[];
  const instrument=cats.some(x=>/(^|\|)Instrument(\||$)/i.test(x));
  items.push({id:"vst3:"+id,name:c.Name,manufacturer:stringField(c.Vendor)?c.Vendor:null,version:stringField(c.Version)?c.Version:null,subcategories:cats,instrument,status:"metadata-only",available:false,verified:false,capabilities:[],parameters:[]});
 }
 return items;
}

function verifiedCatalog(discovery,hostRecords){
 check(Array.isArray(discovery)&&discovery.length<=20000&&Array.isArray(hostRecords)&&hostRecords.length<=512,"invalid verification inputs");
 const metadata=new Map(),ambiguous=new Set();
 for(const d of discovery){if(!d||typeof d.id!=="string")continue;if(metadata.has(d.id))ambiguous.add(d.id);else metadata.set(d.id,d);}
 const ids=new Set(),items=[],rejected=[];
 const caps=new Set(["noise","eq","compression","deess","saturation","width","modulation","delay","reverb","limiter"]);
 for(const r of hostRecords){
  const m=r&&metadata.get(r.id),p=r?.parameters;
  const ok=m&&!ambiguous.has(r.id)&&!ids.has(r.id)&&!m.instrument&&r.hostScanPassed===true&&r.isEffect===true&&r.identityVerified===true&&r.name===m.name&&r.binarySha256===m.binarySha256&&/^[a-f0-9]{64}$/.test(r.binarySha256||"")&&stringField(r.version)&&r.version===m.version&&Array.isArray(r.capabilities)&&r.capabilities.length>0&&r.capabilities.every(x=>caps.has(x))&&Array.isArray(p)&&p.length>0&&p.length<=128;
  if(!ok){rejected.push(r?.id??null);continue;}
  const seen=new Set();let valid=true;
  for(const x of p){if(!x||!stringField(x.id,128)||seen.has(x.id)||!stringField(x.unit,64)||![x.min,x.max,x.default].every(Number.isFinite)||x.min>=x.max||x.default<x.min||x.default>x.max){valid=false;break;}seen.add(x.id);}
  if(!valid){rejected.push(r.id);continue;}
  ids.add(r.id);
  items.push({id:r.id,name:r.name,version:r.version,capabilities:[...new Set(r.capabilities)],native:false,available:true,verified:true,parameters:p.map(x=>({id:x.id,min:x.min,max:x.max,default:x.default,unit:x.unit})),binarySha256:r.binarySha256,source:"caller-supplied-host-verification"});
 }
 return {items,rejected};
}

function resolveProfiles(prompt,profiles){
 check(stringField(prompt,2048)&&Array.isArray(profiles)&&profiles.length<=512,"invalid profile inputs");
 const words=" "+canonicalName(prompt)+" ", matches=[],ids=new Set();
 const caps=new Set(["noise","eq","compression","deess","saturation","width","modulation","delay","reverb","limiter"]);
 for(const p of profiles){
  check(p&&stringField(p.id,128)&&!ids.has(p.id)&&stringField(p.label)&&Array.isArray(p.aliases)&&p.aliases.length<=32&&p.aliases.every(a=>stringField(a,128)&&canonicalName(a).length>=2)&&Array.isArray(p.capabilities)&&p.capabilities.every(c=>caps.has(c))&&["user-preference","measured-profile","style-template"].includes(p.provenance),"invalid or duplicate profile");
  ids.add(p.id);
  const aliases=[p.label,...p.aliases].map(canonicalName).filter(x=>x.length>=2);
  const matched=aliases.filter(a=>words.includes(" "+a+" "));
  if(matched.length)matches.push({id:p.id,label:p.label,capabilities:[...new Set(p.capabilities)],provenance:p.provenance,score:Math.max(...matched.map(x=>x.length))});
 }
 matches.sort((a,b)=>b.score-a.score||(a.id<b.id?-1:a.id>b.id?1:0));
 return {status:matches.length===0?"none":matches.length===1?"matched":"ambiguous",matches,profile:matches.length===1?{capabilities:matches[0].capabilities}:null};
}

function validateKnowledge(records){
 check(Array.isArray(records)&&records.length<=4096,"invalid knowledge records");
 const out=[],keys=new Set();
 for(const r of records){
  check(r&&stringField(r.effectId,128)&&stringField(r.version,128)&&stringField(r.parameterId,128)&&stringField(r.unit,64)&&stringField(r.sourceUrl,2048)&&/^https:\/\/[A-Za-z0-9.-]+(?:\/[^\s]*)?$/.test(r.sourceUrl)&&!r.sourceUrl.includes("@")&&["vendor-manual","host-descriptor","native-source"].includes(r.sourceType)&&stringField(r.description,256),"invalid knowledge record");
  const key=JSON.stringify([r.effectId,r.version,r.parameterId]);
  check(!keys.has(key),"duplicate knowledge key");keys.add(key);
  out.push({effectId:r.effectId,version:r.version,parameterId:r.parameterId,unit:r.unit,sourceUrl:r.sourceUrl,sourceType:r.sourceType,description:r.description});
 }
 return out;
}

function substitutions(requested,catalog){
 check(requested&&Array.isArray(requested.capabilities)&&requested.capabilities.length>0&&requested.capabilities.length<=10&&Array.isArray(catalog)&&catalog.length<=512,"invalid substitution inputs");
 const wanted=[...new Set(requested.capabilities)];
 return catalog.filter(e=>e&&e.id!==requested.id&&e.available===true&&e.verified===true&&Array.isArray(e.capabilities)&&wanted.every(c=>e.capabilities.includes(c))).map(e=>({id:e.id,name:e.name,native:e.native===true,reason:"capability match only; verify parameter units and rendered sound",requiresRenderValidation:true})).sort((a,b)=>Number(b.native)-Number(a.native)||(a.id<b.id?-1:a.id>b.id?1:0)).slice(0,8);
}

function knowledgeTests(){
 let n=0;const yes=(v,m)=>{check(v,m);n++;};const rejects=(f,m)=>{let caught=false;try{f();}catch{caught=true;}yes(caught,m);};
 const raw=[{name:"EQ",path:"C:\\VST\\EQ.vst3",format:"vst3",manufacturer:"X",category:"Unknown",is_effect:true},{name:"duplicate",path:"c:/vst/eq.vst3",format:"vst3"},{name:"broken",path:"/file.txt",format:"vst3"},{name:"Other",path:"/opt/Other.dll",format:"vst2"}];
 const inv=importVibeInventory(raw);yes(inv.items.length===2&&inv.duplicates===1&&inv.rejected===1,"dedupe and format validation");yes(inv.items.every(x=>!x.verified&&!x.available&&!x.capabilities.length),"upstream not verification");
 const id="AB".repeat(16),hash="a".repeat(64);
 const meta=moduleInfoClasses({Classes:[{CID:id,Name:"EQ",Category:"Audio Module Class",Vendor:"Vendor",Version:"1.0",SubCategories:["Fx","EQ"]},{CID:"CD".repeat(16),Name:"Synth",Category:"Audio Module Class",Version:"1.0",SubCategories:["Instrument","Synth"]},{CID:"EF".repeat(16),Name:"Controller",Category:"Component Controller Class"}]});
 yes(meta.length===2&&meta[1].instrument&&!meta[0].verified,"class metadata");rejects(()=>moduleInfoClasses({Classes:[{CID:id,Name:"A",Category:"Audio Module Class"},{CID:id,Name:"B",Category:"Audio Module Class"}]}),"duplicate class");
 const d=meta.map(x=>({...x,binarySha256:hash})),p={id:d[0].id,name:"EQ",version:"1.0",binarySha256:hash,hostScanPassed:true,isEffect:true,identityVerified:true,capabilities:["eq"],parameters:[{id:"gain",unit:"dB",min:-12,max:12,default:0}]};
 yes(verifiedCatalog(d,[p]).items.length===1,"matching caller evidence");yes(!verifiedCatalog(d,[{...p,binarySha256:"b".repeat(64)}]).items.length,"changed binary");yes(!verifiedCatalog(d,[{...p,hostScanPassed:false}]).items.length,"failed scan");yes(!verifiedCatalog(d,[{...p,id:d[1].id,name:"Synth"}]).items.length,"instrument");yes(!verifiedCatalog(d,[{...p,parameters:[{...p.parameters[0],default:99}]}]).items.length,"bad range");yes(!verifiedCatalog([...d,d[0]],[p]).items.length,"ambiguous class");
 const profiles=[{id:"p1",label:"Wide vocal",aliases:["wide rap"],capabilities:["eq","width"],provenance:"style-template"},{id:"p2",label:"Warm vocal",aliases:["warm rap"],capabilities:["saturation"],provenance:"user-preference"}];
 yes(resolveProfiles("make a wide rap vocal",profiles).profile.capabilities.includes("width"),"profile");yes(resolveProfiles("wider rapper",profiles).status==="none","word boundary");yes(resolveProfiles("wide rap and warm rap",profiles).status==="ambiguous","ambiguous profile");
 const k={effectId:"eq",version:"1",parameterId:"gain",unit:"dB",sourceUrl:"https://example.com/manual",sourceType:"vendor-manual",description:"Gain in decibels"};
 yes(validateKnowledge([k]).length===1,"manual metadata");rejects(()=>validateKnowledge([k,k]),"duplicate evidence");rejects(()=>validateKnowledge([{...k,sourceUrl:"file:///secret"}]),"invalid manual URL");
 const s=substitutions({id:"ext",capabilities:["eq"]},[{id:"native",name:"Native",capabilities:["eq"],native:true,available:true,verified:true},{id:"bad",capabilities:["eq"],available:true,verified:false}]);yes(s.length===1&&s[0].requiresRenderValidation,"substitution gate");
 return {passed:n,failed:0};
}

export {importVibeInventory,moduleInfoClasses,verifiedCatalog,resolveProfiles,validateKnowledge,substitutions,knowledgeTests};
