// Browser/Node-safe, pure intent protocol. No microphone, network, files or DAW access.
const clean = x => typeof x==='string' && x.length<=256 && /^[\x20-\x7e]*$/.test(x)
  ? x.toLowerCase().replace(/[-_]+/g,' ').replace(/ +/g,' ').trim() : '';
const result = (status,fields={}) => ({schema:'skell.intelligence.voice-intent.v1',status,...fields,requiresConfirmation:true,executed:false});
const normalizeName = x => {const n=clean(x);return /^[a-z0-9]+(?: [a-z0-9]+)*$/.test(n)?n:'';};
const actions = Object.freeze({brighter:'tone.brighter',darker:'tone.darker',wider:'stereo.wider',narrower:'stereo.narrower','more width':'stereo.wider','less width':'stereo.narrower','more reverb':'reverb.more','less reverb':'reverb.less','more delay':'delay.more','less delay':'delay.less','more compression':'compression.more','less compression':'compression.less','reduce sibilance':'deess.more','more de essing':'deess.more','less de essing':'deess.less','more aggressive':'saturation.more','aggressive':'saturation.more','sync delay to the beat':'delay.tempo','tempo synced delay':'delay.tempo','beat synced delay':'delay.tempo'});
export function voiceIntent(text, catalog=[]){
  if(!Array.isArray(catalog)||catalog.length>202)return result('invalid');
  let s=clean(text).replace(/[.! ]+$/,'');if(!s)return result('invalid');
  if(s.startsWith('please '))s=s.slice(7);if(s.endsWith(' please'))s=s.slice(0,-7);
  const match=s.match(/^(?:make me sound like |load |switch to |select |use )(.+)$/);
  if(match){
    const target=normalizeName(match[1].replace(/^the /,'').replace(/ preset$/,''));if(!target)return result('invalid');
    const ids=new Set();
    for(const e of catalog){
      if(!e||typeof e.id!=='string'||!/^[-a-zA-Z0-9_:]{1,96}$/.test(e.id)||e.available!==true||!normalizeName(e.name))continue;
      const names=[normalizeName(e.name)];
      if(e.kind==='personal'&&names[0].endsWith(' main'))names.push(names[0].slice(0,-5));
      if(Array.isArray(e.aliases)&&e.aliases.length<=16)for(const alias of e.aliases){const n=normalizeName(alias);if(n)names.push(n);}
      if(names.includes(target))ids.add(e.id);
    }
    if(ids.size!==1)return result(ids.size?'ambiguous':'missing',{target});
    return result('draft',{intent:'preset.select',presetId:[...ids][0],target});
  }
  const meta={'analyze my vocals':'audio.analyze','analyse my vocals':'audio.analyze','undo':'history.undo','undo voice change':'history.undo','redo':'history.redo','redo voice change':'history.redo','again':'history.repeat','do that again':'history.repeat','same adjustment again':'history.repeat'};
  if(Object.hasOwn(meta,s))return result('draft',{intent:meta[s]});
  s=s.replace(/^(?:make my vocals |make it |give me )/,'');
  const pieces=s.split(/,| and /).map(x=>x.trim().replace(/^and /,''));
  if(pieces.length>4||pieces.some(x=>!Object.hasOwn(actions,x)))return result('invalid');
  const intents=pieces.map(x=>actions[x]);
  if(new Set(intents.map(x=>x.split('.')[0])).size!==intents.length)return result('invalid');
  return result('draft',{intent:'mix.adjust',actions:intents});
}
