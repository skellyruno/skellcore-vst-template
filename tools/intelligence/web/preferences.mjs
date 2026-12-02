// Persist only explicit mix-strength preference, never audio, paths or transcripts.
const key='skell.intelligence.preference.v1';
const allowed=value=>['gentle','balanced','assertive'].includes(value);
export function loadPreference(storage){
 try{const raw=storage?.getItem(key);if(typeof raw!=='string'||raw.length>128)return null;
  const doc=JSON.parse(raw);if(!doc||typeof doc!=='object'||Array.isArray(doc)||Object.keys(doc).length!==2||doc.version!==1||!allowed(doc.strength))return null;
  return doc.strength;
 }catch{return null;}
}
export function savePreference(storage,strength,remember){
 if(!allowed(strength)||typeof remember!=='boolean'||!storage)return false;
 try{if(remember)storage.setItem(key,JSON.stringify({version:1,strength}));else storage.removeItem(key);return true;}
 catch{return false;}
}
