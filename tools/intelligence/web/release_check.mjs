// Repeatable no-dependency release gate for the offline/browser assistant.
import {spawnSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {fileURLToPath} from 'node:url';
import {createHash} from 'node:crypto';
const base=fileURLToPath(new URL('./',import.meta.url));
const tests=['test_assistant.mjs','test_chain_advice.mjs','test_key_detect.mjs','test_mix_context.mjs','test_multitrack.mjs','test_preferences.mjs','test_tempo_detect.mjs','test_wav.mjs'];
function run(name,...args){const r=spawnSync(process.execPath,[join(base,name),...args],{cwd:base,timeout:120000,stdio:'inherit'});if(r.error||r.status!==0)throw Error('Failed '+name+': '+(r.error??r.status));}
for(const test of tests)run(test);
const root=mkdtempSync(join(tmpdir(),'skell-intel-release-'));
try{const a=join(root,'a.html'),b=join(root,'b.html');run('build_page.mjs',a);run('build_page.mjs',b);const x=readFileSync(a),y=readFileSync(b),html=x.toString('utf8');if(!x.equals(y)||!html.includes("connect-src 'none'")||/<script\s+src\s*=/i.test(html)||html.includes('/*__SKELL_MODULES__*/'))throw Error('Non-reproducible or unbundled offline page');console.log('PASS all eight suites; reproducible offline HTML SHA256 '+createHash('sha256').update(x).digest('hex'));}finally{rmSync(root,{recursive:true,force:true});}
