import {selfTest,regressionV2} from './core.mjs';
console.log(JSON.stringify({legacy:selfTest(),v2:regressionV2()}));
