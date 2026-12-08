# Wild validation record

This file records the evidence for each capability of Wild: the cause of the
change, the tests, the measurements and the limits. The list of changes for a
user is in the [Wild changelog](WILD_CHANGELOG.md).

Wild is a fork of Godot 4.7.2-stable
(`ed1daf0bf001b61586d9930840f2f1394092c079`).

## Rules for this file

- Write one entry for each completed capability. Put the newest entry first.
- Each entry has these parts: **Cause**, **Change**, **Results**, **Limits**,
  **Commits**.
- **Results** contains only items that a test or a measurement showed.
- **Limits** contains each item that no test or measurement showed.
- A measurement of an application is not an engine benchmark. Keep the two
  apart. Give the device and the configuration of each measurement.
- An official build is a build with the release containers and scripts of the
  Godot project. A development build is not an official release test.
- Write in ASD-STE100 (Simplified Technical English).

## Unreleased

### 2026-12-08 - Global names of autoloads in precompiled exports

**Cause.** The export compiler did not register singleton autoload names or
get the root script of a scene autoload for type checks. The image used the
compiler's global slot number, which could differ in the template. The first
load resolved values and ran static initializers for the whole bundle. A
failure could stop an independent script. A source reload could replace
functions in a compiled script.

**Change.** The export compiler registers singleton autoload names and uses
the root script of each scene autoload for type checks. It records preloads
and script dependencies for each script in schema 5. When the game first
loads a script, the loader resolves names against registered globals, checks
dependencies and runs static initializers. A function reads scene autoload
members at run time.

A nested load uses the same script object. A retry keeps the static values
of completed dependencies. After a wait, the loader checks the owner before
it tries again. A source reload request skips precompiled scripts and gives
a message in a debug build.

**Results.** Checks on Windows before the change and during development:

- With the editor from `71e43999bb`, the original project printed
  `GLOBAL true true` from source. Its pack export failed on `Startup`.
- With the same editor, the extended test project passed its source checks.
  The Debug export without compression failed on `SceneStartup`.
- After the test used the return type of a scene autoload method, the source
  checks still passed. The export compiler could not infer that type.
- With a subject script that did not name an autoload, the isolated worker
  passed the Debug and Release checks. It rejected a changed source hash and
  a reference to a non-singleton autoload. With the new subject script, the
  worker failed on `MustNotRun`.
- The source compiler rejected assignments to both singleton names, `Engine`,
  `Node`, the global script class and `OK`. The fixture changed an autoload
  member and read the new value.
- Local MinGW syntax checks passed for the changed C++ files and the reader
  test. The four Python tests for the source identity passed.

Checks on Windows x86_64 with official builds of the final change (editor
with tests, debug template, release template):

- The original project exported as a precompiled pack. The release template
  ran the pack and printed `GLOBAL true true`.
- The export compiler test passed: Debug and Release images, a changed source
  hash, a scene autoload, and a reference to a non-singleton autoload.
- The export runtime test passed for Debug and Release, each without
  compression and with Zstandard, with no source in the pack. It includes a
  custom resource loader script, deferred static initializers, the load
  order of preloads, cycles through a scene, and a run with the unchanged
  autoload configuration. The loader rejected a missing autoload global and
  a missing selected dependency.
- The debugger test passed on a precompiled export: a breakpoint, two steps,
  logical paths and lines, locals and members, continue, no source compilation.
- The GDScript unit cases passed: 35 cases, 1,452 assertions. They include the
  rejection of older image layouts, two threads where the load of one script
  fails, a failed dependency, a static initializer error, a refused source
  reload and the release of the decoded image.
- The GDScript script suites passed: 6 cases, 58,690 assertions.
- The full engine test set passed 1,418 of 1,420 cases. The same set passed
  1,414 of 1,416 cases on `main` at `71e43999bb`. The two failed cases are
  the same in the two builds (see Limits).

Four independent reviews read the change. The last review found no defect
that prevents the merge. The Limits list the differences that stay.

**Limits.** There was no check of this change on Android, Web, Linux, macOS
or iOS. No real application was tested. The full engine test set has two
failures. Both `[JSON] Serialization` and `[String] Number to string`
also fail on `main` at `71e43999bb` with the same build tools.

For a function default that depends on a scene constant, reflection can
return null. Source can report a folded value if the scene already exists.
A function in the export reads the current member if the game replaces
the singleton's script. Source can keep the value it folded before that
change. Class constants and member defaults can still use a scene autoload
value that the compiler folded. Enum values and annotation arguments also
need compile-time values. The worker can see a scene type before source would
see it. The graph keeps script objects while roots are pending. One
unrequested root with a resource constant keeps the decoded image until
shutdown if the game never requests that root.

After a missing global makes a script invalid, a later dependency can use
the same script object if the engine has since registered the name. Source
keeps that object invalid until a reload. The reader retries the binding so
scripts in the bundle keep their references to the same object.

If a dependency reports a static initializer call error, the loader returns
the dependent script as invalid. The source loader returns it as valid.
If two dependencies fail, the last error determines the result for the
dependent script. A missing preload gives null. An unknown global gives an
invalid script.

**Commits.** `5bb855ada0`

## Wild v0.1.0

### 2026-11-29 — Web: the browser keeps the compiled engine code

**Cause.** Chrome saves the compiled code of a WebAssembly module only if the
compile step gets the response of the browser's own fetch. The loader made a
new response two times. Thus Chrome saved nothing, and each start compiled
approximately 12,000 functions again on the main thread.

**Change.** The loader gives the fetched response to the compile step
unchanged. It counts the progress on a copy. It makes a new response only if
the server sent a content type that the compile step refuses.

**Results.** Application (Bike Race, Galaxy A31, Chrome): the block at start
went from 9.2 s to 3.5 s from the third visit.

**Limits.** One device and one browser. No measurement in other browsers.

**Commits.** `bc5c98bb6e`

### 2026-10-06 — Correct temporary values for typed functions that use `await`

**Cause.** In Bike Race, a refresh of the multiplayer list failed. The
compiler gave the result of a call the type of the declared return value. But
a coroutine first returns a state object. A later integer operation used that
slot with an incorrect type. The failure occurred from source and in
precompiled Android exports.

**Change.** The compiler keeps the result of a call that is awaited in a
`Variant`. Calls that are not awaited are unchanged. The bytecode format is
unchanged. The source identity changes: build the editor and the templates
again and export again.

**Results.**

- A new test fails on the editor before the change and is correct after it.
- Six coroutine test scripts are correct (7 checks).
- Windows x86-32, official MinGW toolchain: the export test without source is
  correct in Debug and Release, with no compression and with Zstandard.
- Application: 39 lobby tests of Bike Race are correct. A Debug package on the
  Galaxy S23 shows the corrected behavior.
- Android ARM64 Debug and Release templates build.

**Limits.** The Android Release template was built but not run on a device.
The multiplayer server connection is a different problem. No other platform
was tested again for this compiler change.

**Commits.** `e07ae998d9`

### 2026-10-06 — Android: removal of resources that are not used

**Cause.** The Android build tools can find the resources that the code does
not use, and remove them.

**Change.** Resource removal is on when a Release export uses code reduction.
The R8 mode and all keep rules for Godot, JNI and plugins are unchanged. Debug
builds and builds without code reduction are unchanged.

**Results.**

- Fourteen configuration checks are correct, with the option on and off.
- Application (Bike Race): the package without signature went from 93,007,963
  to 92,918,465 bytes. The tools removed 91 resource entries. Native
  libraries, compiled scripts and textures are identical.
- The Java code went from 1,112,304 to 1,112,540 bytes. Thus the decrease is
  from the resources, not from the code.
- The package with a test signature is 93,328,704 bytes. The bundle (AAB) is
  67,108,997 bytes.
- On the Galaxy S23, the home screen, the saved progress, touch acceleration
  and the return from the background operate. All four Android plugins of the
  game start.

**Limits.** No new measurement of start time or memory. A failure to save at
suspend (`Busy`) was there before and is a problem of the game. No store
upload. No test of purchases, advertisements, iOS, the Android editor, XR or
.NET.

**Commits.** `03a5d11212`

### 2026-10-06 — Android: new stable build tools

**Cause.** Newer stable Android tools contain corrections for the compiler and
the optimizer.

**Change.** Gradle 8.11.1 → 9.8.0. Android Gradle Plugin 8.6.1 → 9.4.1.
R8 8.6.27 → 9.4.24. The build uses the Kotlin support of the plugin. The Java
bytecode version stays 17. The names of the output files are unchanged. No
change in the VM or in native code.

**Results.**

- The two templates build in the official Android container.
- The four native libraries in the template archives are identical to the
  baseline, byte for byte.
- Fourteen configuration checks are correct.
- The Bike Race project exports a Debug package with signature and a Release
  package without signature.

**Limits.** This shows that templates and exports are compatible. It is not a
device result, a start time result or a memory result. See
[Android build tooling](platform/android/java/README.md).

**Commits.** `a63cae7c1b`

### 2026-10-05 — Android: optional code reduction with R8

**Cause.** A Release export can make its Java and Kotlin code smaller. The
scripts and the native code do not change.

**Change.** The editor has the option `gradle_build/minification` and gives it
to the Android template. The default is off, as upstream. This is a port of
upstream commit `f2fbde174af`.

**Results.**

- The Windows editor builds with the official release toolchain.
- The template archives are identical to the baseline, byte for byte.
- Application (Bike Race, Galaxy S23): the package with a test signature went
  from 100,080,467 to 93,477,494 bytes (6.6 %). The Java code went from
  7,748,524 to 1,146,444 bytes (85.2 %). Native libraries, textures and
  compiled scripts are identical.
- Four Android plugins start. The home screen, touch acceleration and the
  return from the background operate.

**Limits.** A test package, not a store package. No new measurement of start
time or memory. No test of purchases. The raw data are in the Bike Race file
`docs/performance/android_snapshots.json`, snapshot
`aligned-reduced-release-r8-20261005`.

**Commits.** `dcf86027bb`

### 2026-10-04 — Exact extension interface for a custom runtime

**Cause.** A product template can have fewer native classes than the editor.
Bindings made from the editor can then refer to a class that does not exist.
The runtime must report its own interface.

**Change.** The command `--dump-extension-api-to` is in editors and in Debug
templates. Release templates do not contain the generator and refuse the
command. The command stops before the application starts.

**Results.** Tests examine the registered classes, the method identifiers and
the output errors. See [runtime API generation](core/extension/runtime_api.rst).

**Limits.** None recorded.

**Commits.** `7b827235dd`

### 2026-10-04 — VM code for other platforms; debugger; official build

**Cause.** A compiler on Windows must make VM code for other operating systems
and pointer sizes. Debugging on a device must stay possible. The builds must
follow the upstream release procedure.

**Change.** Data with a size that depends on the pointer size became data with
a fixed size. Native functions are stored by name. The compatibility checks
are more strict. New tests examine the runtime, the export and the remote
debugger. The export compiler registers through an interface that the editor
owns.

**Results.**

- Development builds: Windows and Linux x86-64 Debug and Release, Web wasm32
  with one thread Debug and Release, Android ARM64 debugger and one Release
  check. All are correct.
- Official MinGW toolchain, Windows x86-32: Debug and Release are correct,
  with no compression and with Zstandard.
- The Debug checks recorded zero uses of the source compiler.

**Limits.** A development build is not an official release test. No test on
macOS or iOS. See [bytecode coverage](modules/gdscript/bytecode.rst) and the
[Windows validation record](modules/gdscript/tests/bytecode/windows_mingw.rst).

**Commits.** `72991045d2`, `005afaa1f7`, `fd6df2aebd`, `bcede7f4ae`,
`951cd17140`, `1ec5091171`, `06268e6b26`

### 2026-10-04 — Runtime without the compiler; Android packages

**Cause.** A runtime template that only loads VM code does not need the source
compiler. A script bundle that is already compressed does not need a second
compression in the Android package.

**Change.** The build option `gdscript_compiler=no` is available for
templates. Editors keep the compiler. `.gdbc` files are in the Android package
without ZIP compression. Android finds native libraries relative to the
project.

**Results.** None recorded.

**Limits.** A template without the compiler is an option, not the standard
build. It cannot compile source, evaluate new source or reload source scripts.
These commits alone do not show a start time result.

**Commits.** `e9f1d53cfd`, `6211bfdff2`, `ecda445ec0`

### 2026-10-03 — GDScript compiled at export; loaded at run time

**Cause.** An application parses, analyzes and compiles each script when it
starts. The game must stay in GDScript and keep its structure.

**Change.** The editor compiles the scripts at export, in a separate native
process. The export contains VM code and no source. The runtime loads it. The
storage has size limits, the data and the instructions are examined before
use, and the output is the same for the same input. The compression can be
none or Zstandard. A Debug export contains debug data.

**Results.** The normal export procedure makes bundles without source. The
tests and the platform coverage are in
[Precompiled GDScript](modules/gdscript/bytecode.rst).

**Limits.** The editor and the template must be from the same build. This is
VM code, not processor code. It does not promise a load with no cost. Delivery
after installation (OTA), signatures, rollback and replacement of a running
script graph are not done. Only the output of a trusted compiler is supported.

**Commits.** `dffb878cfa`, `544754335f`, `41f262422f`, `cdf699479b`,
`87698e86c7`, `5ce650bffd`, `3d7d225af9`, `8e09e9ef4d`
