import {readFileSync} from 'node:fs';
import {importVibeInventory,moduleInfoClasses,verifiedCatalog,resolveProfiles,validateKnowledge,substitutions,knowledgeTests} from './knowledge.mjs';
import {generatePlans} from './core.mjs';
try {
 const [cmd,path]=process.argv.slice(2);
 if(cmd==='test')console.log(JSON.stringify(knowledgeTests()));
 else {
  if(!path)throw Error('usage: node knowledge_cli.mjs vibe|moduleinfo|verify|profiles|manuals|substitute|plan input.json');
  const raw=readFileSync(path,'utf8');
  if(raw.length>16000000)throw Error('input exceeds limit');
  const x=JSON.parse(raw);
  const out=cmd==='vibe'?importVibeInventory(x):cmd==='moduleinfo'?moduleInfoClasses(x):cmd==='verify'?verifiedCatalog(x.discovery,x.hostRecords):cmd==='profiles'?resolveProfiles(x.prompt,x.profiles):cmd==='manuals'?validateKnowledge(x):cmd==='substitute'?substitutions(x.requested,x.catalog):cmd==='plan'?(()=>{const profile=resolveProfiles(x.prompt,x.profiles??[]);return {profile,plan:generatePlans({...x,profile:profile.profile})};})():(()=>{throw Error('unknown command')})();
  console.log(JSON.stringify(out,null,2));
 }
}catch(e){console.error(e.message);process.exitCode=1;}
