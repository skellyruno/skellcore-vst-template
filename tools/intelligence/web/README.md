# Web-safe Voice Intelligence intent adapter
`import { voiceIntent } from './voice_intent.mjs'` in Node or an evergreen browser. Pass only the public/authorized product's catalog, with stable opaque IDs, names, availability and optional aliases. Returns a draft intent, never runs a command. UI/service must validate authorization and explicit user confirmation again before any operation. No microphones, native plugin access, audio upload, secrets, device control or websites deployed by this module. Example:
```js
voiceIntent("make my vocals brighter, wider and more aggressive")
// {schema: "skell.intelligence.voice-intent.v1", status: "draft", intent: "mix.adjust", actions: ["tone.brighter","stereo.wider","saturation.more"], requiresConfirmation: true, executed: false}
```
This is an independent web adapter with 20 Node regression assertions; native C++ parity across the full grammar is not yet guaranteed. For future skellr.uno, use product search and preset recommendations as first read-only consumers. Browser speech and audio worklets require separate consent and validation.
