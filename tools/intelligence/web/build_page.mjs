import {readFileSync,writeFileSync} from 'node:fs';
const base=new URL('./',import.meta.url);
// Known, pinned local modules only. No external bundler or network dependencies.
const names=['voice_intent.mjs','preferences.mjs','products.mjs','mix_context.mjs','tempo_detect.mjs','key_detect.mjs','multitrack.mjs','chain_advice.mjs','assistant.mjs','analyze.mjs','wav.mjs'];
const modules=names.map(name=>readFileSync(new URL(name,base),'utf8').replace(/^import .*;\n/gm,'').replace(/^export /gm,''));
// Scope each module in its own IIFE; expose only its explicit public functions.
const exportsByModule=[['voiceIntent'],['loadPreference','savePreference'],['products'],['analyzeInstrumental','tempoAdvice','referenceAdvice','instrumentalAdvice'],['detectTempo'],['detectKey'],['analyzeTracks'],['recommendChain'],['discover','assist','createSession','mixAdvice'],['analyzeVocal'],['decodeWav','compareProfiles']];
const bundled=modules.map((source,i)=>`const {${exportsByModule[i].join(',')}}=(()=>{\n${source}\nreturn {${exportsByModule[i].join(',')}};\n})();`).join('\n');
if(/<\/script/i.test(bundled))throw Error('Unsafe script boundary');
const template=readFileSync(new URL('assistant_page.html',base),'utf8');
if(template.split('/*__SKELL_MODULES__*/').length!==2)throw Error('Invalid template');
const target=process.argv[2];if(!target)throw Error('Usage: node web/build_page.mjs output.html');
writeFileSync(target,template.replace('/*__SKELL_MODULES__*/',()=>bundled),{flag:'wx'});
