import {voiceIntent} from './voice_intent.mjs';
import {products} from './products.mjs';
import {instrumentalAdvice,tempoAdvice} from './mix_context.mjs';
import {recommendChain} from './chain_advice.mjs';

const schema='skell.intelligence.assistant.v1';
const token=x=>typeof x==='string'&&/^[A-Za-z0-9_:.-]{1,96}$/.test(x);
const finite=(x,min,max)=>typeof x==='number'&&Number.isFinite(x)&&x>=min&&x<=max;
const normalize=x=>typeof x==='string'&&x.length<=256&&/^[\x20-\x7e]*$/.test(x)?x.toLowerCase().replace(/[-_]+/g,' ').replace(/ +/g,' ').trim().replace(/[.!? ]+$/,''):'';
const envelope=(status,fields={})=>({schema,status,...fields,executed:false});
const copy=x=>JSON.parse(JSON.stringify(x));
const validContext=c=>c&&['website','plugin','studio','cli'].includes(c.surface)&&token(c.id)&&Number.isSafeInteger(c.revision)&&c.revision>=0&&Number.isSafeInteger(c.nowMs)&&c.nowMs>=0;
const cap=(c,k)=>c.surface!=='website'&&Array.isArray(c.capabilities)&&c.capabilities.length<=32&&c.capabilities.includes(k);
const bound=c=>({surface:c.surface,id:c.id,revision:c.revision});
const advice=(message,actions=[],extra={})=>envelope('advice',{message,actions,...extra});
const draft=(c,intent,details)=>envelope('preview',{context:bound(c),intent,details,requiresConfirmation:true});

export function discover(query){
    const canon=x=>normalize(x).replace(/\b(?:de esser|de essing|deesser|deessing)\b/g,"deess").replace(/\bvocals\b/g,"vocal");
    const q=canon(query);if(!q)return [];
    const words=q.split(' ').filter(w=>w.length>=3&&!['the','and','for','with','what','which','plugin','plugins','help','find','need','want','best','should','use','that','recommend','product','products','suggest','audio'].includes(w));
    if(!words.length)return [];
    return products.map(p=>{
        const name=canon(p.name),tags=p.tags.map(canon);
        const score=(q.includes(name)?12:0)+words.reduce((sum,w)=>sum+(name.split(' ').includes(w)?3:0)+tags.reduce((s,t)=>s+(t.split(' ').includes(w)?2:0),0),0)+tags.reduce((sum,t)=>sum+(t.includes(' ')&&q.includes(t)?4:0),0);
        return {p,score};
    }).filter(x=>x.score>0).sort((a,b)=>b.score-a.score||a.p.id.localeCompare(b.p.id)).slice(0,5).map(({p})=>copy(p));
}

// The host supplies provenance and freshness; browser inputs cannot self-authorize host actions.
function publicMetrics(m){return {rmsDb:m.rmsDb,peakDb:m.peakDb,dynamicDb:m.dynamicDb,correlation:m.correlation,sibilanceDb:m.sibilanceDb,stage:m.stage,measuredAtMs:m.measuredAtMs};}
function validMetrics(m,c){
    return m&&m.contextId===c.id&&m.revision===c.revision&&(m.stage==='rack-tail'||(m.stage==='offline-vocal'&&['website','cli'].includes(c.surface)))&&Number.isSafeInteger(m.measuredAtMs)&&m.measuredAtMs<=c.nowMs&&(m.stage==='offline-vocal'||c.nowMs-m.measuredAtMs<=1500)
      &&finite(m.rmsDb,-120,30)&&finite(m.peakDb,-120,30)&&m.peakDb>=m.rmsDb&&finite(m.dynamicDb,0,120)&&finite(m.correlation,-1,1)&&finite(m.sibilanceDb,-120,120);
}
export function mixAdvice(m){
    const notes=[],actions=[];
    if(m.peakDb>=-1)return {notes:['Restore sample-peak headroom, then measure again before choosing dynamics or tonal adjustments.'],actions:[],compressorThresholdDb:null,diagnosticOnly:true};
    if(m.dynamicDb>14){notes.push('Large active-level variation: audition gentle compression.');actions.push('compression.more');}
    if(m.sibilanceDb>-4){notes.push('High-band proxy is elevated: inspect sibilants before brightening.');actions.push('deess.more');}
    if(m.correlation<0){notes.push('Negative stereo correlation: check mono compatibility before widening.');actions.push('stereo.narrower');}
    if(!notes.length)notes.push('No strong issue identified by these coarse measurements. Audition before changing anything.');
    return {notes,actions,compressorThresholdDb:Math.max(-42,Math.min(-10,m.rmsDb+3)),diagnosticOnly:true};
}
function referenceRequest(q,c){
    const match=q.match(/^(?:match my vocals to |match reference |match to )([a-z0-9]+(?: [a-z0-9]+)*)$/);
    if(!match)return null;
    const entries=Array.isArray(c.references)&&c.references.length<=64?c.references:[];
    const found=entries.filter(e=>e&&token(e.id)&&e.authorized===true&&normalize(e.name)===match[1]&&['profile','paired'].includes(e.kind));
    if(found.length!==1)return envelope(found.length?'ambiguous':'needs-reference',{message:'Select one authorized local reference first.',target:match[1]});
    const ref=found[0];
    if(!cap(c,'reference.preview'))return advice(ref.kind==='profile'?'Compare the reference profile locally. Native render and listening are needed for a matched preset.':'This surface cannot render a paired native reference comparison.',[],{referenceId:ref.id,mode:ref.kind,products:discover('sound match reference')});
    if(ref.kind==='paired'&&(!token(ref.sourceId)||ref.pairConfirmed!==true||ref.sourceId!==c.sourceId))return envelope('needs-pair-confirmation',{message:'Confirm the dry/reference same-take provenance before native optimization.'});
    return draft(c,'reference.compare',{referenceId:ref.id,mode:ref.kind,sourceId:ref.kind==='paired'?ref.sourceId:null,requiresMeasuredRender:ref.kind==='paired',requiresListening:true,automaticPromotion:false});
}
export function assist(text,c){
    if(!validContext(c))return envelope('invalid-context',{message:'A valid current surface context is required.'});
    let q=normalize(text);if(!q)return envelope('invalid',{message:'Enter a supported request.'});
    // Advisory-only aliases. Never translate ambiguous symptoms into host writes.
    if(['why are my vocals buried','why are my vocals buried in the beat','my vocals are buried in the beat','help my vocal sit in the mix','make my vocals sit in the mix'].includes(q))q='mix with my beat';
    if(['my vocal sounds harsh','my vocals sound harsh','my voice sounds harsh','why does my voice sound thin','how do i make my voice clearer'].includes(q))q='recommend vocal adjustments';
    if(['what should i do next','what vocal chain should i use','give me a vocal chain'].includes(q))q='build a vocal chain';
    if(['mix with my beat','analyze vocal and beat','analyse vocal and beat'].includes(q)){
        const m=c.instrumental;
        if(!m||m.contextId!==c.id||m.revision!==c.revision||m.confirmedAligned!==true||m.stage!=='aligned-export')return envelope('needs-aligned-audio',{message:'Load and analyze aligned vocal and instrumental WAVs first.'});
        try{const a=instrumentalAdvice(m);return advice(a.notes.join(' '),[],{instrumental:a});}
        catch{return envelope('needs-aligned-audio',{message:'Instrumental analysis is invalid. Measure aligned audio again.'});}
    }
    if(['delay to my beat','calculate tempo delay','delay divisions'].includes(q)){
        const t=c.tempo;
        if(!t||t.contextId!==c.id||t.revision!==c.revision||t.confirmed!==true)return envelope('needs-tempo',{message:'Provide a confirmed tempo from your DAW.'});
        try{return advice('Tempo-based delay starting points. No changes applied.',[],{tempo:tempoAdvice(t.bpm)});}
        catch{return envelope('needs-tempo',{message:'Provide a confirmed tempo from 30 to 300 BPM.'});}
    }
    if(['build a vocal chain','build me a vocal chain','create a vocal chain','recommend a vocal chain','suggest a vocal chain'].includes(q)){
        if(!validMetrics(c.metrics,c))return envelope('needs-analysis',{message:'Analyze a current vocal before building a chain.'});
        let instrumental=null;const m=c.instrumental,t=c.tempo;
        if(m&&m.contextId===c.id&&m.revision===c.revision&&m.confirmedAligned===true&&m.stage==='aligned-export'){try{instrumental=instrumentalAdvice(m);}catch{}}
        const tempo=t&&t.contextId===c.id&&t.revision===c.revision&&t.confirmed===true?t:null;
        const preference=["gentle","balanced","assertive"].includes(c.preference)?c.preference:"balanced";
        const chain=recommendChain(c.metrics,{instrumental,tempo,preference});
        return advice(chain.notes.join(' '),[],{chain});
    }
    const ref=referenceRequest(q,c);if(ref)return ref;
    if(['how should i mix my vocals','recommend vocal adjustments','auto mix my vocals','what should i fix','what should i fix in my vocals','how do i improve my vocals'].includes(q)){
        if(!validMetrics(c.metrics,c))return envelope('needs-analysis',{message:'Analyze a current vocal before recommending measured adjustments.'});
        const a=mixAdvice(c.metrics);return advice(a.notes.join(' '),a.actions,{measurement:a});
    }
    if(/^(?:find |recommend |suggest |which |what plugin|what plugins|help me find )/.test(q)){
        const matches=discover(q);return envelope('discovery',{products:matches,message:matches.length?'Related products from the development catalog; installation and release status are not inferred.':'No catalog match. Describe the audio problem.'});
    }
    const intent=voiceIntent(q,c.presets??[]);
    if(intent.status!=='draft')return envelope(intent.status,{message:intent.status==='missing'?'No available preset matches. Import or select one first.':'Use a supported mixing, reference, analysis or discovery request.'});
    if(intent.intent==='audio.analyze')return validMetrics(c.metrics,c)?advice(mixAdvice(c.metrics).notes.join(' '),mixAdvice(c.metrics).actions,{measurement:mixAdvice(c.metrics),metrics:publicMetrics(c.metrics)}):envelope('needs-analysis',{message:'Provide fresh vocal analysis from this context.'});
    if(intent.intent==='mix.adjust'){
        const m=validMetrics(c.metrics,c)?c.metrics:null;
        if(m&&m.peakDb>=-1&&intent.actions.some(a=>['tone.brighter','saturation.more','stereo.wider','reverb.more','delay.more'].includes(a)))return advice('Recent measured peak is near clipping. Restore headroom and reassess before boosting.',[],{blockedActions:intent.actions});
        if(m&&m.correlation<0&&intent.actions.includes('stereo.wider'))return advice('Recent negative correlation suggests a mono-compatibility problem. Check that before widening.',[],{blockedActions:intent.actions});
        if(!cap(c,'mix.preview'))return advice('Suggested adjustments only. Apply through a compatible native adapter.',intent.actions,{measured:!!m});
        return draft(c,'mix.adjust',{actions:intent.actions,measurement:m?mixAdvice(m):null,requiresNativeValidation:true});
    }
    if(intent.intent==='preset.select')return cap(c,'preset.preview')?draft(c,'preset.select',{presetId:intent.presetId}):advice('Open a compatible product to select this preset.',[],{presetId:intent.presetId});
    if(intent.intent.startsWith('history.'))return cap(c,'history.preview')?draft(c,intent.intent,{requiresNativeValidation:true}):advice('History belongs to the current native product session.');
    return envelope('invalid');
}

// A preview ticket is an in-process UI guard, not a remote authentication credential.
// Adapter must validate current destination, state, user approval and actual effect support.
export function createSession(){
    let next=0,pending=null;
    return Object.freeze({
      request(text,c){pending=null;const response=assist(text,c);if(response.status!=='preview')return response;
        const ticket=String(++next);pending={ticket,text,preview:copy(response),issued:c.nowMs};return {...response,ticket};},
      cancel(){pending=null;},
      confirm(ticket,c,approved){const p=pending;pending=null;
        if(!p||approved!==true||ticket!==p.ticket||!validContext(c)||c.nowMs<p.issued||c.nowMs-p.issued>30000)return envelope('rejected',{message:'Expired, cancelled or unapproved preview.'});
        const fresh=assist(p.text,c);
        if(fresh.status!=='preview'||JSON.stringify(fresh)!==JSON.stringify(p.preview))return envelope('rejected',{message:'Context or recommendation changed; preview again.'});
        return envelope('handoff',{context:fresh.context,intent:fresh.intent,details:fresh.details,requiresNativeValidation:true,userApproved:true});
      }
    });
}
