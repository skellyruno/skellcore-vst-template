import assert from 'node:assert/strict';
import {loadPreference,savePreference} from './preferences.mjs';
let n=0;const eq=(a,b)=>{assert.deepEqual(a,b);n++;};
const map=new Map(),storage={getItem:k=>map.get(k)??null,setItem:(k,v)=>map.set(k,v),removeItem:k=>map.delete(k)};
eq(loadPreference(storage),null);eq(savePreference(storage,'gentle',true),true);eq(loadPreference(storage),'gentle');
eq([...map.values()],[JSON.stringify({version:1,strength:'gentle'})]);eq(savePreference(storage,'assertive',true),true);eq(loadPreference(storage),'assertive');
eq(savePreference(storage,'invalid',true),false);eq(loadPreference(storage),'assertive');eq(savePreference(storage,'gentle','true'),false);
eq(savePreference(storage,'balanced',false),true);eq(loadPreference(storage),null);eq(map.size,0);
const key='skell.intelligence.preference.v1';for(const value of ['bad','null','[]','{"version":2,"strength":"gentle"}','{"version":1,"strength":"gentle","path":"private"}','{"version":1,"strength":"unknown"}','x'.repeat(129)]){map.set(key,value);eq(loadPreference(storage),null);}
const denied={getItem(){throw Error('denied')},setItem(){throw Error('denied')},removeItem(){throw Error('denied')}};
eq(loadPreference(denied),null);eq(savePreference(denied,'gentle',true),false);eq(savePreference(denied,'balanced',false),false);eq(loadPreference(null),null);eq(savePreference(null,'balanced',true),false);
console.log(`${n} local preference assertions passed`);
