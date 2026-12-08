Precompiled GDScript
===================

This fork adds an opt-in VM-code export mode. It does not change the default
GDScript source and binary-token modes, and does not move game logic to C++.
Normal editing, script analysis and running a source project in the editor
continue to use the source compiler.

Building and exporting
----------------------

Build an editor and export templates from the same source revision using the
version-matched official release configuration described under Focused
validation. Use the corresponding platform script's toolchain and options;
a standalone SCons invocation can select a different host compiler and is not
equivalent to that release setup.

All ordinary engine modules and renderers remain enabled by default. Install
the matching templates or select their files under the export preset's
``Custom Template`` options. Stock upstream templates cannot read this format.

In Project > Export, select the preset and set Script > Export Mode to
``Precompiled GDScript (matching custom templates required)``. The corresponding
``export_presets.cfg`` value is ``script_export_mode=3``. The preset option
``script/compiled_compression`` selects None (0) or Zstandard (1, the default).
Both Debug and Release use the normal export commands and packaging pipeline.

Compilation runs in an isolated native MainLoop, not a SceneTree. Game autoloads,
editor plugins and project static initializers are not executed by that worker.
The worker registers the names of singleton autoloads before it loads a script.
An autoload without the ``*`` prefix starts as a node and has no global name.
For a scene singleton, the editor supplies the path of the root node's
GDScript, if present. The worker uses that script to resolve member types.
The worker checks that its source inputs match those selected by the export
pipeline. Compilation or dependency errors fail the export; there is no fallback
to source or token files.

Debug exports preserve script paths, line numbers and local-variable metadata.
Release exports omit debug-only code such as assertions and breakpoints.
Use a template with the corresponding Debug or Release profile. Source reload
is not supported for an already loaded compiled graph; restart to use a new
generation. Remote breakpoint statements, stepping, stack paths/lines and
local/member inspection have been exercised on Windows x86_64 and Android ARM64
Debug exports. Other targets and debugger operations require their own coverage.

Optional compiler-free templates
--------------------------------

``gdscript_compiler=no`` omits the source/token compiler from runtime templates.
It is not required to load precompiled bundles and is not the default. The
editor rejects this option because it needs the compiler for development.
The runtime VM, compiled-code loader and Debug inspection metadata remain.
Source compilation, dynamic source evaluation and source hot reload are
unavailable in this configuration.

Compatibility and current boundaries
-------------------------------------

* Schema version 5 stores VM instructions and indices as 32-bit words.
  It stores values in the Variant format and native bindings by name.
  The target creates the runtime pointers, stack and operator caches.
  The VM source identity, schema, real-number precision and build profile
  must match. The host and target can have different pointer sizes.
  The loader checks native classes and method signatures on the target.
  Schema 3 used a bundle-wide initializer list. An intermediate development
  build also wrote version 3 for per-script load lists with scene operands.
  Version 4 is reserved for that intermediate layout. Version 5 requires a
  ``loads`` array for each script. Export older projects again with a matching
  editor and templates.
* In the image, the last operand of ``STORE_GLOBAL`` is an index into the
  function's ``global_names`` array. The writer adds each global name at its
  first use in instruction order. The loader checks the instruction layout, the
  index and the name type. It replaces the index with the target slot for
  that singleton autoload. The VM reads the slot when the instruction runs.
  ``STORE_NAMED_GLOBAL`` uses the same array and keeps its name index.
  The reader resolves names on the first request for the owning script.
  An absent name makes that script invalid. Independent scripts still load.
  If the name becomes available later, a dependency can bind the same script
  object on a retry. This preserves references in the bundle. Source keeps
  the script invalid until a reload.
  If a dependency reports a static initializer call error, the loader returns
  the dependent script as invalid. The source loader returns it as valid.
  If two dependencies fail, the last error determines the result for the
  dependent script. A missing preload gives null. An unknown global gives
  an invalid script.
  A custom loader that uses an autoload before startup registers its name
  gets the same error as source. A main loop outside SceneTree does not
  register autoloads. The reader never creates a global slot.
  Both instructions read a global into a destination. A script can change a
  member of an autoload but cannot assign a new value to the global name.
  Engine singletons and native classes use name descriptors. Global GDScript
  classes use script references. Constant values use the constant table.
* The bundle includes the selected runtime script graph. Scene and resource
  references use ordinary logical script paths remapped to that bundle.
  Scripts loaded dynamically must also be included by the export preset.
* External script files associated with scenes and resources are supported.
  Embedded scripts, opaque nested packs, unconverted text resources, and
  plugin-transformed script inputs are rejected with an export error.
* Runtime graphs cannot depend on editor-only native APIs. Editor-only roots
  can be omitted only when no exported resource or runtime script needs them.
* Constants preserve container sharing and types; mutable static state is
  initialized when a logical script is first loaded. The loader links one
  generation of the graph and shares it across requests. Each request
  completes the script's preloads and dependencies before its static initializer.
  A cycle can refer to a script already being bound. A failed nested request
  returns to the caller. A waiting thread can load its own script after the
  other load ends. If the wait returns while the same task still owns the
  bundle, the waiting request returns null. The loader checks the remaining
  dependencies after a dependency fails. A static initializer error still
  returns the compiled script. The graph releases the decoded image after it
  binds the last resource or container descriptor. An unrequested root with a resource
  constant can keep the image until shutdown.
* In function code, a scene-dependent expression reads the member when it runs.
  This includes default arguments. Reflection reports a null default when the
  expression has no fixed value in the image. After the game replaces a
  singleton's script, function code reads the new member. Source can keep
  the old folded value. Class constants and member defaults can still use
  a folded scene value. Enum values and annotations use the scene type
  available to the worker.
* File digests detect corruption, not authenticity. The reader performs
  structural validation but is not a sandbox or a complete verifier for
  hostile bytecode. Only load trusted compiler output. OTA transport,
  signatures, deployment, rollback and live graph replacement are not
  implemented by this feature.

Focused validation
------------------

Release qualification must use the version-matched official
`build containers <https://github.com/godotengine/build-containers/tree/4.7>`_
and `release build scripts <https://github.com/godotengine/godot-build-scripts/tree/4.7>`_,
including their toolchains, dependencies, production options and packaging.
Record the exact tooling commits and container identities for each qualification
run. A supported local build or upstream CI configuration is not a substitute.

Schema version 2 Windows x86_32 Debug/Release exports passed the shared runtime fixture in
None and Zstandard modes using the official MinGW production configuration and
a matching Windows x86_64 editor. The upstream string formatter is unchanged.
Both Debug runs recorded zero source-pipeline entries; Release emitted no load
profiling. Isolated compiler checks and missing-dependency rejection also passed.
See `Windows MinGW validation <tests/bytecode/windows_mingw.rst>`_ for pinned
source/tooling commits, image identities, build options and artifact hashes.
This focused check does not qualify other target configurations or constitute
a complete release. Official-configuration checks for other platforms remain
pending.

Development validation of schema-v2 exports has covered Windows x86_64 and
Linux x86_64 Debug/Release templates, and single-threaded Web wasm32 Debug/Release
templates in Chromium. Each executed the same fixture in both uncompressed and
Zstandard modes, exported by a Windows x86_64 editor. Web execution checked a
64-bit compiler host producing code for a 32-bit runtime; Linux execution also
checked independence from the host OS/toolchain.

Earlier Windows x86_32 MSVC Debug/Release checks passed with a native string
formatter workaround. That unrelated workaround has been removed to preserve
the upstream formatter. Those historical results are superseded by the focused
official-configuration Windows x86_32 check above.

On Android ARM64, a standard Debug template has passed the source-free remote
debugger fixture on a physical device, including stepping and local/member
inspection with zero source-pipeline entries. A standard Release template has
passed the shared runtime fixture with Zstandard compression on the same device.
These are focused development fixtures, not release qualification or a new
full-application validation. The local Android and Web toolchain versions also
differed from the version-matched official build containers.

Platform and architecture coverage is distinct from format portability. Other
architectures, threaded/GDExtension Web variants, compiler-free templates with
this schema, and macOS/iOS still require their own execution coverage. A build
failure in a platform's dependencies does not establish a bytecode failure or a
passing runtime test. Previous reference-build results do not establish coverage
of newly exported bundles.

Continuing on macOS
~~~~~~~~~~~~~~~~~~~

Continue from ``main`` in the Wild fork. Read the root
``AGENTS.md`` and the pinned tooling references in the Windows validation record
before selecting the Apple toolchain. Verify the Mac's architecture, Xcode and
SDK versions against those release scripts before building matching editor and
templates. Do not substitute a reduced engine or treat a local compiler build
as official-configuration validation.

The desktop runtime harness currently supports Windows and Linux only. Add
normal macOS export/package execution support before claiming that its shared
fixture passed on macOS. Validate Debug/Release and None/Zstandard on macOS,
then iOS and its Debug remote-debugger path, recording build-only and actual
execution coverage separately. Do not rerun the Bike suite or historical
benchmarks merely because work moved to another machine.

Test entry points
~~~~~~~~~~~~~~~~~

The C++ tests under ``modules/gdscript/tests`` cover storage, metadata,
instruction layout, writer/reader behavior, shared identities, compatibility
rejection and concurrent logical-path loads. The process tests additionally
exercise the isolated worker and ordinary executable exports::

    python modules/gdscript/tests/bytecode/test_export_compiler.py <editor>
    python modules/gdscript/tests/bytecode/test_export_runtime.py <editor> --debug-template <template> --release-template <template> --log-directory <directory>
    python modules/gdscript/tests/bytecode/test_export_debugger.py <editor> --debug-template <windows-template> --log-directory <new-directory>

The executable-export fixture covers a scene script, autoload, static
initializer, typed constant, closure, inner class, RPC and scripted resource.
It also exercises 64-bit integer values, typed dictionaries, native properties,
runtime math constructors, operator caches and native string formatting. It
also checks a typed base method with synchronous and asynchronous overrides,
including arithmetic and bound arguments after coroutine resumption. It
checks the PCK directory for absent source/token files, verifies the runtime's
architecture, executes both
storage modes, and rejects an excluded script dependency. It runs in a temporary
project copy, leaving the developer's projects unchanged.

For another Windows architecture, pass ``--architecture x86_32`` or
``--architecture arm64`` with matching templates. The host must be able to run
that executable; cross-compiling alone does not validate execution.

For Linux, pass ``--platform linux`` and the target architecture. A Windows
editor can also export to Linux and execute the fixture through WSL: copy the
Linux templates to a Windows-accessible directory, then run::

    python modules/gdscript/tests/bytecode/test_export_runtime.py <windows-editor> --platform linux --architecture x86_64 --wsl-distribution Ubuntu --debug-template <linux-debug-template> --release-template <linux-release-template> --log-directory <new-directory>

The Web harness requires Playwright for Python and a Chromium installation. It
exports through the normal Web preset, serves the temporary output on loopback,
and runs the same fixture in a headless browser. It preserves export and browser
logs, verifies that the PCK contains no source/token scripts, and checks for zero
source-pipeline entries in Debug. With single-threaded ``wasm32`` templates::

    python modules/gdscript/tests/bytecode/test_export_web.py <editor> --debug-template <web-debug.zip> --release-template <web-release.zip> --browser <chromium-executable> --log-directory <new-directory>

Omit ``--browser`` to use Playwright's installed Chromium. For threaded templates,
add ``--threads``; the test server supplies the required isolation headers. The
harness does not use the developer's browser profile or modify the game project.
Selecting a variant is not evidence of support: record only combinations that
have actually built and executed successfully.

The debugger test exports the ``debug_runtime`` fixture, checks that the package
contains no source/token scripts, and starts a loopback debugger peer. It checks
a breakpoint statement, two step-over commands, logical script paths and line
numbers, local/member values, continuation and source-free runtime completion.
The supplied log directory must be new; the exported fixture and all diagnostic
logs are retained there. Only the test's own child processes are terminated.

For Android, copy ``debug_runtime`` into a scratch project and export it through
a normal Android Debug preset with precompiled scripts and a matching ARM64
template. Use a separate application ID and set ``command_line/extra_args`` to
``--remote-debug tcp://127.0.0.1:6036``. Enable the Internet permission. After
installing this test-only APK, forward the device's port with
``adb -s <serial> reverse tcp:6036 tcp:6036`` and start the same host::

    <editor> --headless --path <scratch-project> --script <absolute-path>/debugger_host.gd -- 6036 <result.json>

Launch the fixture after ``COMPILED_DEBUG_LISTENING`` appears. Require a passing
host result, ``COMPILED_DEBUG_RESULT`` with ``compiled=true`` and ``value=43``,
and a successful ``GDSCRIPT_BYTECODE_LOAD`` with ``source_pipeline_entries=0``
in that application's device log. Scope diagnostics to its process; a different
application may log while being suspended. Remove only the test's own port
forwarding and test package afterward. This checks the wire protocol, not the
editor debugger UI or source hot reload.

For a focused Android Release check, copy ``export_runtime`` into a scratch
project, add a project icon, and use a separate application ID with a matching
Release template. Set ``command_line/extra_args`` to ``--xr-mode off -- --verify``
for this non-XR fixture. The explicit XR mode also avoids an existing Android
startup lookup of ``xr/shaders/enabled`` before its default is registered. Require
a source-free APK and ``COMPILED_EXPORT_RESULT`` with ``compiled=true``, the
expected architecture and an empty ``failures`` array. Retain device diagnostics
and remove only the test package afterward.

For Debug profiling, enable Project Settings > Debug > GDScript >
Compiled Load Profile. Each load emits one ``GDSCRIPT_BYTECODE_LOAD`` JSON record
with phase timings, counts and cumulative source-pipeline entries. It is disabled
by default and has no effect in Release builds. These engine fixtures are
correctness checks, not application startup or memory benchmarks.
