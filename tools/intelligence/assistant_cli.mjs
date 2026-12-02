// Read-only local request interface for Studio or native worker adapters.
import {readFileSync,statSync} from 'node:fs';
import {assist} from './web/assistant.mjs';
try{
 const file=process.argv[2];if(process.argv.length!==3||!file)throw Error('Usage: node assistant_cli.mjs request.json');
 const info=statSync(file);if(!info.isFile()||info.size>262144)throw Error('Request exceeds 256 KiB or is not a file');
 const request=JSON.parse(readFileSync(file,'utf8'));if(request?.schema!=='skell.intelligence.request.v1')throw Error('Unsupported request schema');
 console.log(JSON.stringify(assist(request.text,request.context),null,2));
}catch(e){console.error(e.message);process.exitCode=1;}
