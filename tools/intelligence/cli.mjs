import {readFileSync} from 'node:fs';
import {analyzeAudio,generatePlans,compareRender,presetRegistryCatalog,selfTest,validateParameterPatch} from './core.mjs';
try {
 const [command,file]=process.argv.slice(2);
 if(command==='test'){console.log(JSON.stringify(selfTest()));}
 else {
  if(!file)throw Error('usage: node cli.mjs plan|analyze|compare|catalog|validate input.json (catalog takes EffectRegistry.h)');
  const raw=readFileSync(file,'utf8');
  if(raw.length>32000000)throw Error('input exceeds offline request budget');
  const x=command==='catalog'?null:JSON.parse(raw);
  const result=command==='plan'?generatePlans(x):command==='analyze'?analyzeAudio(x.left,x.right??null):command==='compare'?compareRender(x.reference,x.candidate):command==='catalog'?presetRegistryCatalog(raw):command==='validate'?validateParameterPatch(x.effect,x.patch):(()=>{throw Error('unknown command')})();
  console.log(JSON.stringify(result,null,2));
 }
}catch(e){console.error(e.message);process.exitCode=1;}
