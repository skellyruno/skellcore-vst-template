# Native vocal style integration — R133

The shared `backends/vocal/NativeVocalStyleChain.h` replays frozen vocal-style
recipes without JUCE, Python, reference audio or original plugin binaries.
Consumers inject their verified native modulation and room adapters.

The compressor is reused from Sound Match's streaming renderer. The delay and
wet ducker reuse the owned R24 Skell Preset engines. Direct EQ, high-pass,
split-band de-essing, two-times oversampled nonlinear residual and optional
bounded input-conditioned band gains port the actual R132 offline chain.
No fitted owner coefficients, vocals or external dependency bodies are included.

The residual oversampler has **20 samples of real latency**. Consumers must
report and align it. Native wet clocks start after that latency, preserving
the modeled modulation phase. Three return controls have sample-based 20 ms
smoothing. Prepared callbacks allocate no storage and take no locks.

Send filters are designed at the actual host sample rate. Independent SciPy
coefficient comparisons for 4200/5800 Hz high cuts at 32, 44.1, 48, 96 and
192 kHz differed by at most 6.7e-16. Retaining the original 44.1 kHz coefficients
at other DAW rates would detune these sends.

Local MSVC native tests passed all five rates: exact reset/block replay,
finite output, declared latency and zero measured callback C++ allocations.
The generic unit injects simple wet adapters; actual native Flangus/room
integration and preset-package tests belong to the Skell Preset consumer.

Direct-stage comparison on Onoma and new-mic DAMN DAMN across six styles:
maximum sample difference below 3e-8 for five styles and below 5.7e-7 for
Take 2's conditioned model (excluding final file-padding boundary samples).
This verifies the port against R132, not perceptual matching to an artist.
Private full-chain audio receipts remain in the owner's matching workspace.

Host rendering/listening and preset integration must be verified independently.
This branch extends the native Sound Match development line and is not a
production change to other SkellCore consumers.
