# Research workflow

Follow the [the GT4 engine approach](../engine/gt4r/docs/REVERSE_ENGINEERING.md).
Read the owner's disc in place. Record facts about formats, behavior, measurements and
unresolved questions. Write native code from those descriptions.

For vehicle work, begin with [the loaded programs](ENGINE_CHANGES.md#programs-and-method).
Identify the revision, follow the instructions, callers and data flow, then test
the inferred behavior against [PCSX2 states](specs/physics.md#9-checking-the-original-step).
Record which results use original instructions, native code or independent equations.
The [function comparison](ENGINE_CHANGES.md#what-matches) separates exact code,
relocated direct transfers and candidate matches.

Keep disc images, extracted assets, original code, disassembly, decompiler output, memory
dumps and captures out of Git. Use temporary directories outside the checkout for research
output. Store only source, tests and written findings here. A test needing real data reads
the supplied image and skips without it.

For each claim, identify the disc revision, engine revision and test. Separate a successful
read from constructing an object, displaying it and matching the original over time. Record
a failed comparison alongside the successes. Mark any run that used a stand-in.

The [survey](../tools/survey.cpp) produces aggregate measurements. Keep its diagnostics local.
Run [the tests](TESTING.md) with and without the disc. Use the [Online-to-TT map](specs/program-map.md) for development.
If the engine pin changes, check the Online Test comparison and explain any changed counts.
Reserve a Retail check for a specific bug whose origin matters.
