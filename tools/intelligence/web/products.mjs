// Curated development inventory. IDs are assistant identities, not VST IDs.
// SkellWorld catalog revision 87f4e6b34bbadac6da5713aad6e50d2ab04dc25d plus confirmed repositories.
// No assertion about installation, release, licensing, or connection status.
const rows = [
 ['preset','Skell Preset','skell-preset-vst',['vocal chain','preset','vocal mixing','artist','compression','eq','reverb','delay','deess','width']],
 ['rack','Skelliere Rack','skelliere-rack',['modular rack','analog','compression','eq','saturation','dynamics','mixing']],
 ['studio','Skell Studio','skell-studio',['daw','recording','arrangement','mixer','hosting','production']],
 ['match','Skell Sound Match','skell-sound-match',['reference','sound match','vocal matching','preset matching']],
 ['tune','SkellyTune Mini','skelltune-mini',['pitch correction','autotune','tuning','formant']],
 ['key','Skell Key','skell-key-vst',['key','scale','pitch detection']],
 ['deess','Skelly DeEsser','skell-deesser-vst',['deess','sibilance','harsh consonants']],
 ['eq','Skelly EQ','skell-eq-vst',['eq','tone','frequency balance','brightness']],
 ['spacer','Skell Spacer','skell-spacer-vst',['masking','frequency ducking','vocal separation','instrumental','sidechain']],
 ['separator','Skell Separator','skell-separator-vst',['source separation','stems','isolate']],
 ['master','Skelly Master','skell-master-vst',['mastering','limiting','loudness','stereo width']],
 ['delay','Skell Delay','skell-delay-vst',['delay','echo','tempo']],
 ['flang','Skell Flang','skell-flang-vst',['flanger','chorus','modulation']],
 ['adlib','Skell AdlibLab','skell-adliblab-vst',['adlibs','doubler','vocal layers']],
 ['afar','Skell Afar','skell-afar-vst',['space','distance','spatial']],
 ['glitch','Skell Glitch','skell-gate-vst',['glitch','rhythm','gate']]
];
export const products = Object.freeze(rows.map(([key,name,repo,tags])=>Object.freeze({id:'skell:'+key,name,repository:'https://github.com/skellyruno/'+repo,tags:Object.freeze(tags),availability:'development-inventory'})));
