function requireCondition(ok,message){if(!ok)throw new Error(message);}

function finite(n){return typeof n==="number"&&Number.isFinite(n);}

function clamp(n,lo,hi){return Math.max(lo,Math.min(hi,n));}

function analyzeAudio(left,right=null){
 requireCondition(Array.isArray(left)&&left.length>=2&&left.length<=1000000,"expected 2..1000000 PCM samples per channel");
 requireCondition(right===null||(Array.isArray(right)&&right.length===left.length),"channel length mismatch");
 let sum=0,peak=0,mid=0,side=0,delta=0,previous=0;
 for(let i=0;i<left.length;i++){
  const l=left[i],r=right===null?l:right[i];
  requireCondition(finite(l)&&finite(r)&&Math.abs(l)<=8&&Math.abs(r)<=8,"invalid PCM sample");
  const m=(l+r)*0.5,s=(l-r)*0.5;
  sum+=(l*l+r*r)*0.5;peak=Math.max(peak,Math.abs(l),Math.abs(r));mid+=m*m;side+=s*s;
  if(i>0)delta+=(m-previous)**2;previous=m;
 }
 const db=v=>20*Math.log10(Math.max(1e-6,v));
 const rms=Math.sqrt(sum/left.length),peakDb=db(peak),rmsDb=db(rms);
 return {rmsDb,peakDb,crestDb:peakDb-rmsDb,sideRatio:side/Math.max(1e-12,mid+side),differenceRatio:Math.sqrt(delta/Math.max(1e-12,mid)),silent:rms<1e-5};
}

function inferIntent(prompt,profile=null){
 requireCondition(typeof prompt==="string"&&prompt.trim().length>0&&prompt.length<=2048,"invalid prompt");
 const groups={noise:["gate","noise","noisy","background"],eq:["eq","equalizer","tone","bright","brightness","air","airy","dark","muffled","clear","bass","harsh","harshness"],compression:["compression","compressor","compress","dynamics"],deess:["deess","deesser","sibilance","sibilant","esses"],saturation:["warm","warmth","analog","grit","saturation","distortion"],width:["wide","width","doubler","double","stereo"],modulation:["chorus","wobble","wobbly","flanger","modulation"],delay:["delay","echo","echoes","throw"],reverb:["reverb","space","ambient","dreamy","wet","ambience"],limiter:["master","mastering","loud","limiter","limiting"]};
 const order=Object.keys(groups), lookup=new Map(order.flatMap(c=>groups[c].map(w=>[w,c])));
 const literalNegators=new Set(["no","without","avoid","exclude","omit","disable","neither","not"]);
 const soften=new Set(["less","reduce","remove","cut","tame","suppress"]);
 const boundaries=new Set(["with","but","except","instead","then","add","include","use","keep","more"]);
 const tokens=prompt.toLowerCase().replace(/\bde[- ]ess(?:er|ing)?\b/g,"deess").replace(/\bdon['’]t\b/g,"not").match(/[a-z]+|[,.!?;]/g)||[];
 const enabled=new Map(), blocked=new Set();let mode="positive",vocal=false;
 for(const t of tokens){
  if(literalNegators.has(t)){mode="negative";continue;}
  if(soften.has(t)){mode="reduce";continue;}
  if(boundaries.has(t)||/[.!?;]/.test(t)){mode="positive";continue;}
  if(["vocal","vocals","voice","rap","singing","adlib","adlibs"].includes(t)&&mode!=="negative")vocal=true;
  const cap=lookup.get(t);if(!cap)continue;
  if(mode==="negative"){blocked.add(cap);enabled.delete(cap);}
  else if(mode==="reduce"&&!["noise","eq","deess"].includes(cap)){blocked.add(cap);enabled.delete(cap);}
  else {blocked.delete(cap);enabled.set(cap,"explicit "+(mode==="reduce"?"corrective ":"")+"request");}
 }
 if(vocal)for(const c of ["eq","compression","deess"])if(!enabled.has(c)&&!blocked.has(c))enabled.set(c,"vocal "+c);
 if(profile!==null){requireCondition(profile&&Array.isArray(profile.capabilities)&&profile.capabilities.length<=12,"invalid explicit profile");for(const c of profile.capabilities)if(Object.hasOwn(groups,c)&&!enabled.has(c)&&!blocked.has(c))enabled.set(c,"user-selected profile preference");}
 return order.filter(c=>enabled.has(c)&&!blocked.has(c)).map(capability=>({capability,reason:enabled.get(capability)}));
}


function validateCatalog(catalog){
 requireCondition(Array.isArray(catalog)&&catalog.length<=512,"invalid catalog");
 const ids=new Set();
 for(const e of catalog){
  requireCondition(e&&typeof e.id==="string"&&e.id.length>0&&e.id.length<=128&&!ids.has(e.id)&&typeof e.name==="string"&&Array.isArray(e.capabilities)&&e.capabilities.every(c=>typeof c==="string")&&typeof e.verified==="boolean"&&typeof e.available==="boolean","invalid or duplicate catalog effect");
  ids.add(e.id);
  if(e.parameters!==undefined){requireCondition(Array.isArray(e.parameters)&&e.parameters.length<=128,"invalid parameter list");const seen=new Set();for(const p of e.parameters){requireCondition(p&&typeof p.id==="string"&&!seen.has(p.id)&&finite(p.min)&&finite(p.max)&&p.min<=p.max&&finite(p.default)&&p.default>=p.min&&p.default<=p.max,"invalid parameter descriptor");seen.add(p.id);}}
 }
 return catalog;
}

function generatePlans({prompt,catalog,profile=null,maxCandidates=3,feedback={},maxStages=10}){
 validateCatalog(catalog);requireCondition(Number.isInteger(maxCandidates)&&maxCandidates>=1&&maxCandidates<=8,"invalid candidate budget");
 requireCondition(Number.isInteger(maxStages)&&maxStages>=1&&maxStages<=16,"invalid stage budget");
 requireCondition(feedback&&typeof feedback==="object"&&!Array.isArray(feedback),"invalid feedback");
 const goals=inferIntent(prompt,profile),score=e=>(e.native===true?0.25:0)+clamp(Object.hasOwn(feedback,e.id)&&finite(feedback[e.id])?feedback[e.id]:0,-1,1);
 const options=goals.map(g=>({g,choices:catalog.filter(e=>e.available&&e.verified&&e.capabilities.includes(g.capability)).sort((a,b)=>score(b)-score(a)||(a.id<b.id?-1:a.id>b.id?1:0)).slice(0,8)}));
 const missing=options.filter(x=>!x.choices.length).map(x=>x.g.capability);
 let beam=[{stages:[],used:new Set(),score:0}];
 const key=x=>JSON.stringify(x.stages.map(s=>s.effectId));
 const width=Math.max(24,maxCandidates*8);
 for(const {g,choices} of options){
  const next=[];
  for(const b of beam){
   next.push(b);
   if(b.stages.length>=maxStages)continue;
   for(const e of choices){
    if(b.used.has(e.id))continue;
    next.push({stages:[...b.stages,{effectId:e.id,capability:g.capability,reason:g.reason,parameters:{},requiresParameterMapping:true}],used:new Set([...b.used,e.id]),score:b.score+score(e)});
   }
  }
  const seen=new Set();
  beam=next.sort((a,b)=>b.stages.length-a.stages.length||b.score-a.score||(key(a)<key(b)?-1:key(a)>key(b)?1:0)).filter(x=>{const k=key(x);if(seen.has(k))return false;seen.add(k);return true;}).slice(0,width);
 }
 const best=beam[0]?.stages.length||0;
 const plans=beam.filter(b=>best>0&&b.stages.length===best).slice(0,maxCandidates).map((b,i)=>({id:"candidate-"+(i+1),stages:b.stages,unresolved:goals.filter(g=>!b.stages.some(s=>s.capability===g.capability)).map(g=>g.capability)}));
 return {schemaVersion:1,status:plans.length?"draft":"no-compatible-plan",offline:true,missing,plans,requiresRenderValidation:true};
}


function validateParameterPatch(effect,patch){
 validateCatalog([effect]);requireCondition(effect.available&&effect.verified,"effect not verified/available");
 requireCondition(patch&&typeof patch==="object"&&!Array.isArray(patch),"invalid patch");
 const descriptors=new Map((effect.parameters||[]).map(p=>[p.id,p]));const result=Object.create(null);
 for(const [id,value] of Object.entries(patch)){const p=descriptors.get(id);requireCondition(p&&finite(value)&&value>=p.min&&value<=p.max,"unknown or out-of-range parameter: "+id);result[id]=value;}
 return result;
}

function compareRender(reference,candidate){
 const metrics=["rmsDb","peakDb","crestDb","sideRatio","differenceRatio"];
 for(const r of [reference,candidate]){requireCondition(r&&typeof r.sourceId==="string"&&r.sourceId.length>0&&typeof r.stage==="string"&&r.stage.length>0&&Number.isInteger(r.sampleRate)&&r.sampleRate>=8000&&r.sampleRate<=384000&&Number.isInteger(r.frames)&&r.frames>0&&Number.isInteger(r.offset)&&r.offset>=0&&r.features&&r.features.silent===false&&metrics.every(k=>finite(r.features[k]))&&r.features.sideRatio>=0&&r.features.sideRatio<=1&&r.features.differenceRatio>=0,"invalid or silent render metadata");}
 for(const k of ["sourceId","stage","sampleRate","frames","offset"])requireCondition(reference[k]===candidate[k],"unpaired render: "+k);
 const a=reference.features,b=candidate.features;
 const desired=clamp(a.rmsDb-b.rmsDb,-12,12);
 const gainDb=Math.min(desired,-1-b.peakDb);
 requireCondition(gainDb>=-24,"unsafe output headroom");
 const errors={level:Math.abs(a.rmsDb-b.rmsDb-gainDb),crest:Math.abs(a.crestDb-b.crestDb),stereo:Math.abs(a.sideRatio-b.sideRatio),difference:Math.abs(a.differenceRatio-b.differenceRatio)};
 const loss=errors.level/6+errors.crest/6+errors.stereo*2+errors.difference;
 return {gainDb,errors,loss,metric:"coarse-paired-diagnostics-v1",requiresListening:true,samplePeakOnly:true};
}

function presetRegistryCatalog(header){
 requireCondition(typeof header==="string"&&header.length<=1000000,"invalid registry");
 const known={1:["EQ (Classic)","eq"],2:["Compressor","compression"],3:["Limiter","limiter"],4:["Gate","noise"],5:["Saturator","saturation"],6:["Reverb","reverb"],7:["Delay","delay"],11:["De-Esser","deess"],16:["Stereo Width","width"],19:["VoxRack Smooth Comp","compression"],20:["Studio Chorus","modulation"],24:["Ducking Ping-Pong","delay"],26:["Parametric EQ / 8-Band","eq"],29:["Adaptive Noise Control","noise"],36:["Studio Compressor","compression"]};
 const rows=new Map();for(const m of header.matchAll(/\{\s*(\d+)\s*,\s*"([^"]+)"/g)){const n=Number(m[1]);requireCondition(!rows.has(n),"duplicate registry ID");rows.set(n,m[2]);}
 return Object.entries(known).filter(([id,[name]])=>rows.get(Number(id))===name).map(([id,[name,cap]])=>({id:"skellpreset:"+id,name,capabilities:[cap],native:true,verified:true,available:true,parameters:[]}));
}

function selfTest(){
 let n=0;const check=(ok,msg)=>{requireCondition(ok,msg);n++;};const rejects=(f,msg)=>{let failed=false;try{f();}catch{failed=true;}check(failed,msg);};
 const cat=[{id:"eq1",name:"EQ",capabilities:["eq"],verified:true,available:true,native:true,parameters:[{id:"gain",min:-12,max:12,default:0}]},{id:"eq2",name:"Other EQ",capabilities:["eq"],verified:true,available:true},{id:"comp",name:"Comp",capabilities:["compression"],verified:true,available:true},{id:"bad",name:"Unavailable",capabilities:["reverb"],verified:true,available:false},{id:"unverified",name:"Unknown",capabilities:["delay"],verified:false,available:true}];
 const p=generatePlans({prompt:"warm vocal with reverb and delay",catalog:cat});
 check(p.plans.length===2,"unique candidates");check(p.missing.includes("reverb")&&p.missing.includes("delay"),"missing unavailable");check(p.plans[0].stages[0].effectId==="eq1","native preference");check(p.plans.every(x=>x.stages.every(s=>Object.keys(s.parameters).length===0)),"no guessed settings");
 check(generatePlans({prompt:"vocal",catalog:cat,feedback:{eq2:1}}).plans[0].stages[0].effectId==="eq2","explicit feedback");
 check(!inferIntent("vocal without reverb",{capabilities:["reverb"]}).some(g=>g.capability==="reverb"),"negation");
 check(generatePlans({prompt:"xyz",catalog:cat}).status==="no-compatible-plan","unknown prompt");
 rejects(()=>generatePlans({prompt:"vocal",catalog:[cat[0],cat[0]]}),"duplicate IDs");
 rejects(()=>generatePlans({prompt:"vocal",catalog:cat,maxCandidates:99}),"budget");
 check(validateParameterPatch(cat[0],{gain:4}).gain===4,"valid parameter");
 rejects(()=>validateParameterPatch(cat[0],{gain:99}),"out of range");rejects(()=>validateParameterPatch(cat[0],{fake:0}),"unknown param");rejects(()=>validateParameterPatch(cat[0],{gain:NaN}),"nonfinite param");
 const f=analyzeAudio([0.5,-0.5,0.5,-0.5]);check(Math.abs(f.rmsDb+6.0206)<0.001&&f.sideRatio===0,"mono measurements");
 check(analyzeAudio([0.5,-0.5],[-0.5,0.5]).sideRatio===1,"side measurements");
 check(analyzeAudio([0,0]).silent,"silence");
 rejects(()=>analyzeAudio([NaN,0]),"NaN audio");rejects(()=>analyzeAudio([0,0],[0]),"unequal channels");
 const a={sourceId:"take",stage:"full",sampleRate:48000,frames:4,offset:0,features:f};
 const b={...a,features:analyzeAudio([0.25,-0.25,0.25,-0.25])};
 check(Math.abs(compareRender(a,b).gainDb-6.0206)<0.001,"level calibration");
 check(compareRender(a,a).loss===0,"identity diagnostics");
 rejects(()=>compareRender(a,{...b,sourceId:"wrong"}),"source pairing");rejects(()=>compareRender(a,{...b,offset:1}),"offset pairing");
 rejects(()=>compareRender(a,{...b,features:analyzeAudio([0,0])}),"silent render");
 const c=presetRegistryCatalog('{1,"EQ (Classic)"},{2,"Compressor"},{3,"Wrong"}');check(c.length===2&&c[0].id==="skellpreset:1","registry mapping fail closed");
 return {passed:n,failed:0};
}

function regressionV2(){
 let n=0;const check=(x,msg)=>{requireCondition(x,msg);n++;};
 const caps=(p,profile=null)=>inferIntent(p,profile).map(x=>x.capability);
 check(caps("reduce noise").includes("noise"),"corrective noise");
 check(caps("reduce sibilance").includes("deess"),"corrective sibilance");
 check(caps("rap vocal no delay or reverb").every(x=>!["delay","reverb"].includes(x)),"coordinated negation");
 check(caps("vocal without compression and de-esser").every(x=>!["compression","deess"].includes(x)),"negated defaults");
 check(caps("no delay but add reverb").join()==="reverb","contrast");
 check(caps("compressor").join()==="compression","explicit compressor");
 check(caps("no reverb",{capabilities:["reverb","eq"]}).join()==="eq","profile exclusion");
 check(caps("reduce harshness").join()==="eq","corrective tone");
 const catalog=["a","b","c"].map(id=>({id,name:id,capabilities:["eq"],available:true,verified:true,native:true}));
 const comp={id:"d",name:"comp",capabilities:["compression"],available:true,verified:true,native:true};
 const p=generatePlans({prompt:"eq and compressor",catalog:[...catalog,comp],maxCandidates:3,feedback:{c:1}});
 check(p.plans.length===3,"distinct top candidates");
 check(p.plans[0].stages[0].effectId==="c","rank feedback");
 check(p.plans.every(p=>p.stages.length===2),"max coverage");
 check(generatePlans({prompt:"eq and compressor",catalog:[...catalog,comp],maxStages:1}).plans.every(p=>p.stages.length===1&&p.unresolved.length===1),"capacity");
 const multi={id:"m",name:"multi",capabilities:["eq","compression"],available:true,verified:true,native:true};
 const q=generatePlans({prompt:"eq and compression",catalog:[multi,comp]});
 check(q.plans[0].stages.length===2,"multi-capability assignment");
 check(JSON.stringify(p)===JSON.stringify(generatePlans({prompt:"eq and compressor",catalog:[comp,...catalog.reverse()],maxCandidates:3,feedback:{c:1}})),"catalog order deterministic");
 return {passed:n,failed:0};
}

export {regressionV2,analyzeAudio,inferIntent,generatePlans,validateParameterPatch,compareRender,presetRegistryCatalog,selfTest};
